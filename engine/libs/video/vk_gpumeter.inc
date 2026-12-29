/* ---- [autopreset] how long the graphics card works on a frame ----
 *
 * Included by rsx_vulkan_backend.c, before vk_ms_split.
 *
 * PS3RECOMP_VK_GPU_PROF is no use here: it turns off the async present and the mid-frame submits (vk_ms_split,
 * vk_present_async_ok), so it measures another frame than the one the player gets. This one writes two timestamps per
 * command buffer (the frame's chunks and its last buffer) and adds up the pairs: the time the card spends between two
 * chunks waiting for the CPU is not counted, so a CPU-limited PC does not look like a slow graphics card.
 *
 * Off (the normal state): one test of a global per command buffer. On only while vk_overlay_autopreset.inc asks
 * (vk_gm_want); a frame that has started is measured to its end either way.
 *
 * RSX thread: vk_gm_begin, vk_gm_end, vk_gm_collect, vk_gm_frame. The last buffer's end stamp is written where the
 * buffer ends, in vk_present_finish (the recording thread): it gets its pool and number in the present record. */

#define VK_GM_PAIRS (VK_MS_MAX + 8u)         /* chunks + the last buffer + buffers after a mid-frame flush */

static volatile int s_gm_want;
static struct { VkQueryPool pool; u32 n; int open; } s_gm[VK_FIF_MAX];
static int    s_gm_ok = -1;                  /* -1 not tried, 0 this card has no usable timestamps, 1 ready */
static double s_gm_ns;                       /* nanoseconds per tick */
static u64    s_gm_mask;                     /* the bits a timestamp of this queue has */
static double s_gm_acc;                      /* ms of the frame being collected */
static float  s_gm_last = -1.0f;             /* the last whole frame's ms */

void vk_gm_want(int on) { __atomic_store_n(&s_gm_want, on, __ATOMIC_RELAXED); }

static int vk_gm_init(void)
{
    if (s_gm_ok >= 0) return s_gm_ok;
    s_gm_ok = 0;
    VkPhysicalDeviceProperties p;
    pvkGetPhysicalDeviceProperties(s_vk.phys, &p);
    VkQueueFamilyProperties q[16];
    u32 nq = 16;
    pvkGetPhysicalDeviceQueueFamilyProperties(s_vk.phys, &nq, q);
    const u32 bits = s_vk.queue_family < nq ? q[s_vk.queue_family].timestampValidBits : 0;
    if (!bits || p.limits.timestampPeriod <= 0.0f) {
        fprintf(stderr, "[autopreset] this graphics card has no timestamps: the frame times decide alone\n");
        return 0;
    }
    s_gm_ns = p.limits.timestampPeriod;
    s_gm_mask = bits >= 64 ? ~0ull : (1ull << bits) - 1ull;
    VkQueryPoolCreateInfo qi = { .sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO,
                                 .queryType = VK_QUERY_TYPE_TIMESTAMP, .queryCount = 2u * VK_GM_PAIRS };
    for (u32 k = 0; k < VK_FIF_MAX; k++)
        if (pvkCreateQueryPool(s_vk.device, &qi, NULL, &s_gm[k].pool) != VK_SUCCESS) return 0;
    return s_gm_ok = 1;
}

/* A command buffer of the open frame begins (vk_begin, vk_ms_split). No render pass is open there. */
static void vk_gm_begin(VkCommandBuffer cb)
{
    const u32 s = s_fif_cur;
    s_gm[s].open = 0;
    if (__builtin_expect(!s_gm_want, 1) && !s_gm[s].n) return;
    if (!vk_gm_init() || s_gm[s].n >= VK_GM_PAIRS) return;
    if (!s_gm[s].n) pvkCmdResetQueryPool(cb, s_gm[s].pool, 0, 2u * VK_GM_PAIRS);
    /* bottom of pipe: after the chunk before it has ended, so the two never overlap */
    pvkCmdWriteTimestamp(cb, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, s_gm[s].pool, 2u * s_gm[s].n);
    s_gm[s].open = 1;
}

/* It ends on this thread (a chunk, a flush). */
static void vk_gm_end(VkCommandBuffer cb)
{
    const u32 s = s_fif_cur;
    if (__builtin_expect(!s_gm[s].open, 1)) return;
    pvkCmdWriteTimestamp(cb, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, s_gm[s].pool, 2u * s_gm[s].n + 1u);
    s_gm[s].n++;
    s_gm[s].open = 0;
}

/* It ends in vk_present_finish: the pool and the query to write there (VK_NULL_HANDLE: none). */
static VkQueryPool vk_gm_end_later(u32* query)
{
    const u32 s = s_fif_cur;
    *query = 0;
    if (__builtin_expect(!s_gm[s].open, 1)) return VK_NULL_HANDLE;
    *query = 2u * s_gm[s].n + 1u;
    s_gm[s].n++;
    s_gm[s].open = 0;
    return s_gm[s].pool;
}

/* The current slot's work is complete (vk_batch_completed). No WAIT flag: a pair that is not there (a buffer that was
 * never submitted) must not hang the game; its frame counts as not measured. */
static void vk_gm_collect(void)
{
    const u32 s = s_fif_cur, n = s_gm[s].n;
    if (__builtin_expect(!n, 1)) return;
    s_gm[s].n = 0;
    u64 t[2u * VK_GM_PAIRS];
    if (pvkGetQueryPoolResults(s_vk.device, s_gm[s].pool, 0, 2u * n, sizeof(u64) * 2u * n, t, sizeof(u64),
                               VK_QUERY_RESULT_64_BIT) != VK_SUCCESS) { s_gm_acc = -1e9; return; }
    for (u32 i = 0; i < n; i++)
        s_gm_acc += (double)((t[2u * i + 1u] - t[2u * i]) & s_gm_mask) * s_gm_ns / 1e6;
}

/* Once per present (rsx_vulkan_backend_present). The value is one or two frames old (frames in flight): no matter for a
 * median over seconds. */
static void vk_gm_frame(void)
{
    if (__builtin_expect(!s_gm_want, 1)) { s_gm_last = -1.0f; s_gm_acc = 0.0; return; }
    s_gm_last = s_gm_acc > 0.0 ? (float)s_gm_acc : -1.0f;
    s_gm_acc = 0.0;
}
float vk_gm_last_ms(void) { return s_gm_last; }   /* -1 = not known */
