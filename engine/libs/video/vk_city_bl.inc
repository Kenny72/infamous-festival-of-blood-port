/* vk_city_bl.inc -- (city) one table for all of the city's textures (included by rsx_vulkan_backend.c before pc_city_vk.inc).
 * From inFAMOUS 2's vk_bindless.inc (port v0.7.0, Sami Enazi, MIT), without the draw twins: only the city's pipelines read
 * it here.
 *
 * Why: with a texture set for every material each of them is a bind and an indirect draw of its own (a street: 4800 a frame);
 * with the table a draw reads its textures by number and all that share a pipeline are one indirect draw.
 *
 * Set 2 holds every view and sampler a city material names, by slot: keyed by the view's handle and its image's serial
 * (vk_image.r5ser). A slot is written again only when no material names it and no frame of the last VK_FIF_MAX + 1 used it
 * (UPDATE_AFTER_BIND + UPDATE_UNUSED_WHILE_PENDING + PARTIALLY_BOUND).
 *
 * Needs Vulkan 1.2, the device's features for that and shaderSampledImageArrayDynamicIndexing, and update-after-bind limits of
 * at least 1024 views and 256 samplers. Without them, or with PS3_VK_BINDLESS=0: a texture set for every material. */
#include "vk_bindless_hlsl.h"
#define VK_BL_NT_MAX 16384u
#define VK_BL_NS_MAX 2048u
static struct {
    int dev;                     /* the device has the features (set at device creation) */
    int ready;                   /* 0 untried, 1 ok, -1 failed */
    u32 nt, ns;                  /* the tables' sizes (the device's limits, at most the _MAX) */
    VkDescriptorSetLayout sl;
    VkDescriptorPool pool;
    VkDescriptorSet set;
    /* views: slot -> (view, serial, last frame used); hash (view, serial) -> slot + 1, 0 empty, ~0 deleted */
    VkImageView tv[VK_BL_NT_MAX]; u32 tser[VK_BL_NT_MAX], tused[VK_BL_NT_MAX], tn, thand, tdel;
    u16 tpin[VK_BL_NT_MAX];      /* the learned materials that name the slot: not given away meanwhile */
    u32 th[2u * VK_BL_NT_MAX];
    /* samplers: slot -> sampler; hash sampler -> slot + 1 */
    VkSampler sv[VK_BL_NS_MAX]; u32 sn; int said_full;
    u32 sh[2u * VK_BL_NS_MAX];
    u32 sgen;
    u64 n_tnew, n_tevict, n_snew, n_full;
} s_bl;

static int vk_bl_want(void)
{
    static int on = -1;
    if (on < 0) { const char* e = getenv("PS3_VK_BINDLESS"); on = !(e && *e == '0'); }
    return on;
}
/* (device creation) the update-after-bind limits: the tables' sizes; 0 = too small */
static int vk_bl_limits(const VkPhysicalDeviceDescriptorIndexingProperties* p)
{
    u32 nt = VK_BL_NT_MAX, ns = VK_BL_NS_MAX;
    if (p->maxPerStageDescriptorUpdateAfterBindSampledImages < nt) nt = p->maxPerStageDescriptorUpdateAfterBindSampledImages;
    if (p->maxDescriptorSetUpdateAfterBindSampledImages < nt) nt = p->maxDescriptorSetUpdateAfterBindSampledImages;
    if (p->maxPerStageDescriptorUpdateAfterBindSamplers < ns) ns = p->maxPerStageDescriptorUpdateAfterBindSamplers;
    if (p->maxDescriptorSetUpdateAfterBindSamplers < ns) ns = p->maxDescriptorSetUpdateAfterBindSamplers;
    if (p->maxPerStageUpdateAfterBindResources < nt + ns + 64u) {
        const u32 r = p->maxPerStageUpdateAfterBindResources > 64u ? p->maxPerStageUpdateAfterBindResources - 64u : 0u;
        if (nt + ns > r) { ns = ns < r / 8u ? ns : r / 8u; nt = r > ns ? r - ns : 0u; }
    }
    if (p->maxUpdateAfterBindDescriptorsInAllPools < nt + ns) return 0;
    if (nt < 1024u || ns < 256u) return 0;
    if (nt > VK_BL_NT_MAX) nt = VK_BL_NT_MAX;
    if (ns > VK_BL_NS_MAX) ns = VK_BL_NS_MAX;
    s_bl.nt = nt; s_bl.ns = ns;
    return 1;
}

/* the set's layout, its pool and the one set */
static int vk_bl_init(void)
{
    if (s_bl.ready) return s_bl.ready > 0;
    s_bl.ready = -1;
    if (!vk_bl_want() || !s_bl.dev || !s_g.set_layout) return 0;
    const VkShaderStageFlags fs = VK_SHADER_STAGE_FRAGMENT_BIT;
    VkDescriptorSetLayoutBinding b[2] = {
        { VK_BL_VIEW_BINDING, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, s_bl.nt, fs, NULL },
        { VK_BL_SMP_BINDING, VK_DESCRIPTOR_TYPE_SAMPLER, s_bl.ns, fs, NULL },
    };
    const VkDescriptorBindingFlags bf = VK_DESCRIPTOR_BINDING_UPDATE_AFTER_BIND_BIT | VK_DESCRIPTOR_BINDING_PARTIALLY_BOUND_BIT |
                                        VK_DESCRIPTOR_BINDING_UPDATE_UNUSED_WHILE_PENDING_BIT;
    const VkDescriptorBindingFlags bfs[2] = { bf, bf };
    VkDescriptorSetLayoutBindingFlagsCreateInfo fci = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_BINDING_FLAGS_CREATE_INFO,
                                                        .bindingCount = 2, .pBindingFlags = bfs };
    VkDescriptorSetLayoutCreateInfo lci = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, .pNext = &fci,
                                            .flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_UPDATE_AFTER_BIND_POOL_BIT,
                                            .bindingCount = 2, .pBindings = b };
    if (pvkCreateDescriptorSetLayout(s_vk.device, &lci, NULL, &s_bl.sl) != VK_SUCCESS) { VK_LOG("[bindless] set layout refused: off\n"); return 0; }
    VkDescriptorPoolSize ps[2] = { { VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, s_bl.nt }, { VK_DESCRIPTOR_TYPE_SAMPLER, s_bl.ns } };
    VkDescriptorPoolCreateInfo pci = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
                                       .flags = VK_DESCRIPTOR_POOL_CREATE_UPDATE_AFTER_BIND_BIT,
                                       .maxSets = 1, .poolSizeCount = 2, .pPoolSizes = ps };
    if (pvkCreateDescriptorPool(s_vk.device, &pci, NULL, &s_bl.pool) != VK_SUCCESS) { VK_LOG("[bindless] pool refused: off\n"); return 0; }
    VkDescriptorSetAllocateInfo dai = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, .descriptorPool = s_bl.pool,
                                        .descriptorSetCount = 1, .pSetLayouts = &s_bl.sl };
    if (pvkAllocateDescriptorSets(s_vk.device, &dai, &s_bl.set) != VK_SUCCESS) { VK_LOG("[bindless] set refused: off\n"); return 0; }
    s_bl.ready = 1;
    VK_LOG("[bindless] one table for the city's textures (PS3_VK_BINDLESS): %u views, %u samplers\n",
           s_bl.nt, s_bl.ns);
    return 1;
}
static int vk_bl_usable(void) { return s_bl.ready > 0; }

/* [autopreset] could this card draw the city the fast way (indirect draws and one table for its textures)? Without the
 * table it works too, but slower than the game's own path. Known with the city off as well. */
static int s_city_card;
int vk_city_card_ok(void) { return s_city_card; }

static inline u32 vk_bl_hash(u64 a, u32 b, u32 mask)
{
    u64 h = (a ^ ((u64)b << 32 | b)) * 0x9E3779B97F4A7C15ull;
    return (u32)(h >> 40) & mask;
}
/* a view's slot (new: written into set 2); ~0u: the table is full of slots still in use */
static u32 vk_bl_view_slot(VkImageView v, u32 ser, VkWriteDescriptorSet* w, VkDescriptorImageInfo* ii, u32* nw)
{
    const u32 mask = 2u * VK_BL_NT_MAX - 1u, now = g_vk_frame_serial;
    u32 i = vk_bl_hash((u64)(uintptr_t)v, ser, mask), del = ~0u;
    for (u32 probe = 0; probe <= mask; probe++, i = (i + 1u) & mask) {
        const u32 e = s_bl.th[i];
        if (!e) break;
        if (e == ~0u) { if (del == ~0u) del = i; continue; }
        if (s_bl.tv[e - 1u] == v && s_bl.tser[e - 1u] == ser) { s_bl.tused[e - 1u] = now; return e - 1u; }
    }
    if (del == ~0u) del = i;
    u32 slot;
    if (s_bl.tn < s_bl.nt) slot = s_bl.tn++;
    else {   /* the clock: a slot no frame of the last VK_FIF_MAX + 1 used */
        slot = ~0u;
        for (u32 k = 0; k < 512u; k++) {
            const u32 c = s_bl.thand; s_bl.thand = (s_bl.thand + 1u) % s_bl.nt;
            if (!s_bl.tpin[c] && s_bl.tused[c] + VK_FIF_MAX + 1u < now) { slot = c; break; }
        }
        if (slot == ~0u) { s_bl.n_full++; return ~0u; }
        /* its old key out of the hash */
        u32 j = vk_bl_hash((u64)(uintptr_t)s_bl.tv[slot], s_bl.tser[slot], mask);
        for (u32 probe = 0; probe <= mask && s_bl.th[j]; probe++, j = (j + 1u) & mask)
            if (s_bl.th[j] == slot + 1u) { s_bl.th[j] = ~0u; s_bl.tdel++; break; }
        s_bl.n_tevict++; s_bl.sgen++;
        if (s_bl.tdel > VK_BL_NT_MAX / 2u) {   /* too many deleted marks: the hash again from the slots */
            memset(s_bl.th, 0, sizeof s_bl.th); s_bl.tdel = 0;
            for (u32 t = 0; t < s_bl.tn; t++) {
                if (t == slot) continue;
                u32 q = vk_bl_hash((u64)(uintptr_t)s_bl.tv[t], s_bl.tser[t], mask);
                while (s_bl.th[q]) q = (q + 1u) & mask;
                s_bl.th[q] = t + 1u;
            }
            del = vk_bl_hash((u64)(uintptr_t)v, ser, mask);
            while (s_bl.th[del]) del = (del + 1u) & mask;
        }
    }
    s_bl.tv[slot] = v; s_bl.tser[slot] = ser; s_bl.tused[slot] = now;
    if (s_bl.th[del] == ~0u) s_bl.tdel--;
    s_bl.th[del] = slot + 1u;
    ii[*nw] = (VkDescriptorImageInfo){ VK_NULL_HANDLE, v, VK_IMAGE_LAYOUT_GENERAL };
    w[*nw] = (VkWriteDescriptorSet){ .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = s_bl.set,
                                     .dstBinding = VK_BL_VIEW_BINDING, .dstArrayElement = slot, .descriptorCount = 1,
                                     .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, .pImageInfo = &ii[*nw] };
    (*nw)++;
    s_bl.n_tnew++;
    return slot;
}
/* a sampler's slot (samplers live until shutdown: never given back); ~0u: full */
static u32 vk_bl_smp_slot(VkSampler smp, VkWriteDescriptorSet* w, VkDescriptorImageInfo* ii, u32* nw)
{
    const u32 mask = 2u * VK_BL_NS_MAX - 1u;
    u32 i = vk_bl_hash((u64)(uintptr_t)smp, 0u, mask);
    for (u32 probe = 0; probe <= mask; probe++, i = (i + 1u) & mask) {
        const u32 e = s_bl.sh[i];
        if (!e) break;
        if (s_bl.sv[e - 1u] == smp) return e - 1u;
    }
    if (s_bl.sn >= s_bl.ns || s_bl.sh[i]) {
        if (s_bl.sn >= s_bl.ns && !s_bl.said_full) { s_bl.said_full = 1; VK_LOG("[bindless] all %u places for samplers are taken: draws with a new one go one by one from here on\n", s_bl.ns); }
        s_bl.n_full++; return ~0u;
    }
    const u32 slot = s_bl.sn++;
    s_bl.sv[slot] = smp; s_bl.sh[i] = slot + 1u;
    ii[*nw] = (VkDescriptorImageInfo){ smp, VK_NULL_HANDLE, VK_IMAGE_LAYOUT_UNDEFINED };
    w[*nw] = (VkWriteDescriptorSet){ .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = s_bl.set,
                                     .dstBinding = VK_BL_SMP_BINDING, .dstArrayElement = slot, .descriptorCount = 1,
                                     .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLER, .pImageInfo = &ii[*nw] };
    (*nw)++;
    s_bl.n_snew++;
    return slot;
}

/* device creation: can this device do it? Fills the features to ask for. (Asked with the city off too: s_city_card) */
static const char* vk_bl_device(VkPhysicalDevice phys, const VkPhysicalDeviceProperties* dp, int dyn_index, VkPhysicalDeviceDescriptorIndexingFeatures* f)
{
    if (!vk_bl_want()) return "off (PS3_VK_BINDLESS=0)";
    if (s_vk.inst_api < VK_API_VERSION_1_2 || dp->apiVersion < VK_API_VERSION_1_2) return "off (needs Vulkan 1.2)";
    if (!dyn_index) return "off (no dynamic indexing of sampled images)";
    PFN_vkGetPhysicalDeviceFeatures2 gf2 = (PFN_vkGetPhysicalDeviceFeatures2)pvkGetInstanceProcAddr(s_vk.instance, "vkGetPhysicalDeviceFeatures2");
    PFN_vkGetPhysicalDeviceProperties2 gp2 = (PFN_vkGetPhysicalDeviceProperties2)pvkGetInstanceProcAddr(s_vk.instance, "vkGetPhysicalDeviceProperties2");
    if (!gf2 || !gp2) return "off (no vkGetPhysicalDeviceFeatures2)";
    VkPhysicalDeviceDescriptorIndexingFeatures q = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DESCRIPTOR_INDEXING_FEATURES };
    VkPhysicalDeviceFeatures2 f2 = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, .pNext = &q };
    VkPhysicalDeviceDescriptorIndexingProperties ip = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DESCRIPTOR_INDEXING_PROPERTIES };
    VkPhysicalDeviceProperties2 p2 = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2, .pNext = &ip };
    gf2(phys, &f2); gp2(phys, &p2);
    if (!q.descriptorBindingPartiallyBound || !q.descriptorBindingSampledImageUpdateAfterBind || !q.descriptorBindingUpdateUnusedWhilePending)
        return "off (no partially bound / update-after-bind bindings)";
    if (!vk_bl_limits(&ip)) return "off (update-after-bind limits too small)";
    f->descriptorBindingPartiallyBound = f->descriptorBindingSampledImageUpdateAfterBind = f->descriptorBindingUpdateUnusedWhilePending = VK_TRUE;
    return NULL;
}
