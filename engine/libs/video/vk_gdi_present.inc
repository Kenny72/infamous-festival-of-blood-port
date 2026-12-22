/* (fob, 2026-12-19) PS3RECOMP_VK_PRESENT_GDI=1: the window's frames shown through GDI instead of a Vulkan swapchain.
 *
 * Why: on some Windows systems no windowed Vulkan swapchain is ever shown -- found on a Radeon RX 580 with Adrenalin
 * 26.11.2, where a bare SDL3 window cleared to magenta (tools\vk_window_test.c) stays black in every present mode and
 * image count, from any thread, with the implicit layers off, while vkQueuePresentKHR succeeds. D3D and GDI windows
 * show normally there. With this on the backend is unchanged except for the five swapchain entry points, which go to
 * a stand-in: "swapchain images" are ordinary device-local images (the blit, the overlay and the screenshots use
 * them as before), acquire hands them out in turn, and present copies the image to a host buffer on the GPU and
 * draws the previous frame's buffer into the window with SetDIBitsToDevice / StretchDIBits (one frame behind, so
 * the present never waits for the frame it was given). Cost: ~3.7 MB of readback and one GDI blit per 720p frame.
 * Pacing: a FIFO swapchain held each present to the display's refresh, and the game's frame pace follows from that
 * (~33 fps in the opening; uncapped it ran at 110+ and the logos at 550). DwmFlush after the blit held frames ~75 ms
 * (13 fps), so instead the engine's own frame cap (PS3RECOMP_FPS_CAP, vk_frame_limit) is set to the monitor's
 * refresh rate when the player has not set one: the same ceiling FIFO gave. PS3RECOMP_VK_PRESENT_GDI_VSYNC=0: none.
 * No Vulkan swapchain is created for the window, so the driver's broken path is never used. */
#ifdef _WIN32
#define VK_GDI_MAX 4
typedef struct vk_gdi_sc {
    u32 n, w, h, swap_rb;                   /* swap_rb: an RGBA format, GDI wants BGRA */
    VkImage img[VK_GDI_MAX]; VkDeviceMemory mem[VK_GDI_MAX];
    VkBuffer buf[VK_GDI_MAX]; VkDeviceMemory bmem[VK_GDI_MAX]; void* map[VK_GDI_MAX]; int coherent;
    VkCommandPool pool; VkCommandBuffer cb[VK_GDI_MAX]; VkFence fence[VK_GDI_MAX]; int pending[VK_GDI_MAX];
    u32 next; int last;
    HWND hwnd;
} vk_gdi_sc;
static int s_gdi_on;
static unsigned long long s_gdi_shown, s_gdi_blit_ns;

static void vk_gdi_free(vk_gdi_sc* s)
{
    if (!s) return;
    for (u32 i = 0; i < s->n; i++) {
        if (s->pending[i]) pvkWaitForFences(s_vk.device, 1, &s->fence[i], VK_TRUE, UINT64_MAX);
        if (s->fence[i]) pvkDestroyFence(s_vk.device, s->fence[i], NULL);
        if (s->map[i]) pvkUnmapMemory(s_vk.device, s->bmem[i]);
        if (s->buf[i]) pvkDestroyBuffer(s_vk.device, s->buf[i], NULL);
        if (s->bmem[i]) pvkFreeMemory(s_vk.device, s->bmem[i], NULL);
        if (s->img[i]) pvkDestroyImage(s_vk.device, s->img[i], NULL);
        if (s->mem[i]) pvkFreeMemory(s_vk.device, s->mem[i], NULL);
    }
    if (s->pool) pvkDestroyCommandPool(s_vk.device, s->pool, NULL);
    free(s);
}

static VkResult VKAPI_CALL vk_gdi_CreateSwapchainKHR(VkDevice d, const VkSwapchainCreateInfoKHR* ci,
                                                     const VkAllocationCallbacks* a, VkSwapchainKHR* out)
{
    (void)a;
    vk_gdi_sc* s = (vk_gdi_sc*)calloc(1, sizeof *s);
    if (!s) return VK_ERROR_OUT_OF_HOST_MEMORY;
    s->n = ci->minImageCount < 2u ? 2u : ci->minImageCount > VK_GDI_MAX ? VK_GDI_MAX : ci->minImageCount;
    s->w = ci->imageExtent.width; s->h = ci->imageExtent.height; s->last = -1;
    s->swap_rb = ci->imageFormat == VK_FORMAT_R8G8B8A8_UNORM || ci->imageFormat == VK_FORMAT_R8G8B8A8_SRGB;
    s->hwnd = (HWND)SDL_GetPointerProperty(SDL_GetWindowProperties(s_vk.window), SDL_PROP_WINDOW_WIN32_HWND_POINTER, NULL);
    const VkDeviceSize bytes = (VkDeviceSize)s->w * s->h * 4u;
    VkCommandPoolCreateInfo cpi = { .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
                                    .flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT,
                                    .queueFamilyIndex = s_vk.queue_family };
    if (pvkCreateCommandPool(d, &cpi, NULL, &s->pool) != VK_SUCCESS) goto fail;
    VkCommandBufferAllocateInfo cai = { .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, .commandPool = s->pool,
                                        .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY, .commandBufferCount = s->n };
    if (pvkAllocateCommandBuffers(d, &cai, s->cb) != VK_SUCCESS) goto fail;
    for (u32 i = 0; i < s->n; i++) {
        VkImageCreateInfo ii = { .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO, .imageType = VK_IMAGE_TYPE_2D,
            .format = ci->imageFormat, .extent = { s->w, s->h, 1 }, .mipLevels = 1, .arrayLayers = 1,
            .samples = VK_SAMPLE_COUNT_1_BIT, .tiling = VK_IMAGE_TILING_OPTIMAL,
            .usage = ci->imageUsage | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT,
            .sharingMode = VK_SHARING_MODE_EXCLUSIVE, .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED };
        if (pvkCreateImage(d, &ii, NULL, &s->img[i]) != VK_SUCCESS) goto fail;
        VkMemoryRequirements rq; u32 type;
        pvkGetImageMemoryRequirements(d, s->img[i], &rq);
        if (vk_find_memory_type(rq.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, &type) &&
            vk_find_memory_type(rq.memoryTypeBits, 0, &type)) goto fail;
        VkMemoryAllocateInfo mai = { .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .allocationSize = rq.size,
                                     .memoryTypeIndex = type };
        if (pvkAllocateMemory(d, &mai, NULL, &s->mem[i]) != VK_SUCCESS) goto fail;
        if (pvkBindImageMemory(d, s->img[i], s->mem[i], 0) != VK_SUCCESS) goto fail;
        VkBufferCreateInfo bci = { .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = bytes,
                                   .usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT, .sharingMode = VK_SHARING_MODE_EXCLUSIVE };
        if (pvkCreateBuffer(d, &bci, NULL, &s->buf[i]) != VK_SUCCESS) goto fail;
        pvkGetBufferMemoryRequirements(d, s->buf[i], &rq);
        const VkMemoryPropertyFlags vis = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT, coh = VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                                    cached = VK_MEMORY_PROPERTY_HOST_CACHED_BIT;
        s->coherent = 1;
        if (vk_find_memory_type(rq.memoryTypeBits, vis | coh | cached, &type) &&
            vk_find_memory_type(rq.memoryTypeBits, vis | coh, &type)) {
            if (vk_find_memory_type(rq.memoryTypeBits, vis, &type)) goto fail;
            s->coherent = 0;
        }
        mai.allocationSize = rq.size; mai.memoryTypeIndex = type;
        if (pvkAllocateMemory(d, &mai, NULL, &s->bmem[i]) != VK_SUCCESS) goto fail;
        if (pvkBindBufferMemory(d, s->buf[i], s->bmem[i], 0) != VK_SUCCESS) goto fail;
        if (pvkMapMemory(d, s->bmem[i], 0, VK_WHOLE_SIZE, 0, &s->map[i]) != VK_SUCCESS) goto fail;
        VkFenceCreateInfo fci = { .sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO };
        if (pvkCreateFence(d, &fci, NULL, &s->fence[i]) != VK_SUCCESS) goto fail;
    }
    VK_LOG("[gdi] window shown through GDI: %u images %ux%u, format %d, window %p (PS3RECOMP_VK_PRESENT_GDI)\n",
           s->n, s->w, s->h, (int)ci->imageFormat, (void*)s->hwnd);
    *out = (VkSwapchainKHR)s;
    return VK_SUCCESS;
fail:
    VK_LOG("[gdi] stand-in swapchain could not be made\n");
    vk_gdi_free(s);
    return VK_ERROR_INITIALIZATION_FAILED;
}

static void VKAPI_CALL vk_gdi_DestroySwapchainKHR(VkDevice d, VkSwapchainKHR sc, const VkAllocationCallbacks* a)
{
    (void)d; (void)a;
    vk_gdi_free((vk_gdi_sc*)sc);
}

static VkResult VKAPI_CALL vk_gdi_GetSwapchainImagesKHR(VkDevice d, VkSwapchainKHR sc, uint32_t* n, VkImage* imgs)
{
    (void)d;
    const vk_gdi_sc* s = (const vk_gdi_sc*)sc;
    if (!imgs) { *n = s->n; return VK_SUCCESS; }
    const u32 k = *n < s->n ? *n : s->n;
    memcpy(imgs, s->img, k * sizeof *imgs);
    *n = k;
    return k < s->n ? VK_INCOMPLETE : VK_SUCCESS;
}

/* Hands out the images in turn. The caller's submit waits on `sem`, so it is signalled by an empty submit on the same
 * queue, from the same thread that makes the frame's own submit right after (as the real acquire's would be). */
static VkResult VKAPI_CALL vk_gdi_AcquireNextImageKHR(VkDevice d, VkSwapchainKHR sc, uint64_t timeout, VkSemaphore sem,
                                                      VkFence fence, uint32_t* idx)
{
    (void)timeout;
    vk_gdi_sc* s = (vk_gdi_sc*)sc;
    const u32 i = s->next;
    s->next = (s->next + 1u) % s->n;
    if (s->pending[i]) {                     /* its copy must be done before the frame draws over it */
        pvkWaitForFences(d, 1, &s->fence[i], VK_TRUE, UINT64_MAX);
        pvkResetFences(d, 1, &s->fence[i]);
        s->pending[i] = 0;
        if (s->last == (int)i) s->last = -1;
    }
    if (sem || fence) {
        VkSubmitInfo si = { .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .signalSemaphoreCount = sem ? 1u : 0u,
                            .pSignalSemaphores = &sem };
        if (pvkQueueSubmit(s_vk.queue, 1, &si, fence) != VK_SUCCESS) return VK_ERROR_DEVICE_LOST;
    }
    *idx = i;
    return VK_SUCCESS;
}

static void vk_gdi_blit(vk_gdi_sc* s, u32 i)
{
    if (!s->hwnd || !IsWindow(s->hwnd) || IsIconic(s->hwnd)) return;
    const unsigned long long t0 = ps3_ft_now();
    if (!s->coherent) {
        VkMappedMemoryRange r = { .sType = VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE, .memory = s->bmem[i], .size = VK_WHOLE_SIZE };
        pvkInvalidateMappedMemoryRanges(s_vk.device, 1, &r);
    }
    uint8_t* px = (uint8_t*)s->map[i];
    if (s->swap_rb)
        for (size_t k = 0, n = (size_t)s->w * s->h; k < n; k++) { const uint8_t t = px[4 * k]; px[4 * k] = px[4 * k + 2]; px[4 * k + 2] = t; }
    BITMAPINFO bi; memset(&bi, 0, sizeof bi);
    bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = (LONG)s->w; bi.bmiHeader.biHeight = -(LONG)s->h;
    bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32; bi.bmiHeader.biCompression = BI_RGB;
    RECT rc; GetClientRect(s->hwnd, &rc);
    const int cw = rc.right - rc.left, ch = rc.bottom - rc.top;
    HDC dc = GetDC(s->hwnd);
    if (!dc) return;
    if (cw == (int)s->w && ch == (int)s->h)
        SetDIBitsToDevice(dc, 0, 0, s->w, s->h, 0, 0, 0, s->h, px, &bi, DIB_RGB_COLORS);
    else if (cw > 0 && ch > 0) {
        SetStretchBltMode(dc, HALFTONE); SetBrushOrgEx(dc, 0, 0, NULL);
        StretchDIBits(dc, 0, 0, cw, ch, 0, 0, (int)s->w, (int)s->h, px, &bi, DIB_RGB_COLORS, SRCCOPY);
    }
    ReleaseDC(s->hwnd, dc);
    s_gdi_shown++; s_gdi_blit_ns += ps3_ft_now() - t0;
    if ((s_gdi_shown & 1023u) == 0u)
        VK_LOG("[gdi] %llu frames shown, %.2f ms a blit\n", s_gdi_shown, (double)s_gdi_blit_ns / (double)s_gdi_shown / 1e6);
}

/* Copies the frame to its host buffer (after the caller's wait semaphores), then shows the PREVIOUS frame's buffer:
 * its copy has had a whole frame to finish, so this rarely waits. */
static VkResult VKAPI_CALL vk_gdi_QueuePresentKHR(VkQueue q, const VkPresentInfoKHR* pi)
{
    vk_gdi_sc* s = (vk_gdi_sc*)pi->pSwapchains[0];
    const u32 i = pi->pImageIndices[0];
    VkCommandBuffer cb = s->cb[i];
    pvkResetCommandBuffer(cb, 0);
    VkCommandBufferBeginInfo bi = { .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
                                    .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT };
    pvkBeginCommandBuffer(cb, &bi);
    VkImageMemoryBarrier b = { .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
        .srcAccessMask = VK_ACCESS_MEMORY_WRITE_BIT, .dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT,
        .oldLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, .newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .image = s->img[i], .subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 } };
    pvkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, NULL, 0, NULL, 1, &b);
    VkBufferImageCopy region = { .imageSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 }, .imageExtent = { s->w, s->h, 1 } };
    pvkCmdCopyImageToBuffer(cb, s->img[i], VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, s->buf[i], 1, &region);
    VkBufferMemoryBarrier hb = { .sType = VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER,
        .srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT, .dstAccessMask = VK_ACCESS_HOST_READ_BIT,
        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .buffer = s->buf[i], .size = VK_WHOLE_SIZE };
    b.srcAccessMask = VK_ACCESS_TRANSFER_READ_BIT; b.dstAccessMask = 0;
    b.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL; b.newLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
    pvkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_HOST_BIT | VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,
                          0, 0, NULL, 1, &hb, 1, &b);
    pvkEndCommandBuffer(cb);
    VkPipelineStageFlags ws[4] = { VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
                                   VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT };
    VkSubmitInfo si = { .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
                        .waitSemaphoreCount = pi->waitSemaphoreCount > 4u ? 4u : pi->waitSemaphoreCount,
                        .pWaitSemaphores = pi->pWaitSemaphores, .pWaitDstStageMask = ws,
                        .commandBufferCount = 1, .pCommandBuffers = &cb };
    if (pvkQueueSubmit(q, 1, &si, s->fence[i]) != VK_SUCCESS) return VK_ERROR_DEVICE_LOST;
    s->pending[i] = 1;
    const int show = s->last;
    s->last = (int)i;
    if (show >= 0 && s->pending[show]) {
        pvkWaitForFences(s_vk.device, 1, &s->fence[show], VK_TRUE, UINT64_MAX);
        pvkResetFences(s_vk.device, 1, &s->fence[show]);
        s->pending[show] = 0;
        vk_gdi_blit(s, (u32)show);
    }
    /* The window's size changed (resized, maximized, fullscreen): "suboptimal", so the backend makes the images again
     * at the window's size (vk_swapchain_lost), as a real swapchain does -- else the menu, the HUD and the picture
     * stay 720p and are stretched. Once the size held for 3 presents (no new images every frame of a drag). */
    VkResult res = VK_SUCCESS;
    if (s->hwnd && IsWindow(s->hwnd) && !IsIconic(s->hwnd)) {
        static int same; static LONG lw, lh;
        RECT rc; GetClientRect(s->hwnd, &rc);
        const LONG cw = rc.right - rc.left, ch = rc.bottom - rc.top;
        if (cw > 0 && ch > 0 && (cw != (LONG)s->w || ch != (LONG)s->h)) {
            same = (cw == lw && ch == lh) ? same + 1 : 0;
            lw = cw; lh = ch;
            if (same >= 2) { res = VK_SUBOPTIMAL_KHR; same = 0; }
        } else same = 0;
    }
    if (pi->pResults) for (u32 k = 0; k < pi->swapchainCount; k++) pi->pResults[k] = res;
    return res;
}

/* After the window-system device functions are loaded: PS3RECOMP_VK_PRESENT_GDI=1 swaps in the stand-in. */
static void vk_gdi_install(void)
{
    const char* e = getenv("PS3RECOMP_VK_PRESENT_GDI");
    if (!e) return;
    if (!strcmp(e, "auto")) {   /* "auto": GDI on an AMD card only (where the black window was seen), a swapchain elsewhere */
        VkPhysicalDeviceProperties pp; pvkGetPhysicalDeviceProperties(s_vk.phys, &pp);
        if (pp.vendorID != 0x1002u) { VK_LOG("[gdi] PS3RECOMP_VK_PRESENT_GDI=auto: a Vulkan swapchain (not an AMD card)\n"); return; }
        VK_LOG("[gdi] PS3RECOMP_VK_PRESENT_GDI=auto: GDI (an AMD card)\n");
    } else if (e[0] != '1') return;
    s_gdi_on = 1;
    const char* v = getenv("PS3RECOMP_VK_PRESENT_GDI_VSYNC");
    const char* cap = getenv("PS3RECOMP_FPS_CAP");
    int hz = 0;
    if (!(v && v[0] == '0') && !(cap && *cap)) {   /* read by vk_frame_limit at the first present */
        DEVMODEA dm; memset(&dm, 0, sizeof dm); dm.dmSize = sizeof dm;
        hz = EnumDisplaySettingsA(NULL, ENUM_CURRENT_SETTINGS, &dm) && dm.dmDisplayFrequency > 1 ? (int)dm.dmDisplayFrequency : 60;
        char b[16]; snprintf(b, sizeof b, "%d", hz);
        _putenv_s("PS3RECOMP_FPS_CAP", b);
    }
    pvkCreateSwapchainKHR = vk_gdi_CreateSwapchainKHR;
    pvkDestroySwapchainKHR = vk_gdi_DestroySwapchainKHR;
    pvkGetSwapchainImagesKHR = vk_gdi_GetSwapchainImagesKHR;
    pvkAcquireNextImageKHR = vk_gdi_AcquireNextImageKHR;
    pvkQueuePresentKHR = vk_gdi_QueuePresentKHR;
    if (hz) VK_LOG("[gdi] PS3RECOMP_VK_PRESENT_GDI=1: frames go to the window through GDI, not a Vulkan swapchain; "
                   "frame cap %d fps, the display's refresh (as the FIFO swapchain held it)\n", hz);
    else    VK_LOG("[gdi] PS3RECOMP_VK_PRESENT_GDI=1: frames go to the window through GDI, not a Vulkan swapchain; "
                   "frame cap %s\n", (cap && *cap) ? cap : "off");
}
#else
static void vk_gdi_install(void) {}
#endif
