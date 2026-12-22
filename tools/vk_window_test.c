/* vk_window_test.c - is windowed Vulkan presentation shown on this PC at all? An SDL3 window, a swapchain made the way
 * the engine makes it (FIFO, opaque, B8G8R8A8_UNORM, TRANSFER_DST), each image cleared to magenta with
 * vkCmdClearColorImage and presented from a second thread, as the engine's recording thread does. Runs -seconds
 * (default 15). If this window is black too, the black game window is the driver / system, not the game.
 *   vk_window_test.exe [seconds] [same-thread|second] [fifo|immediate|mailbox] [extra images]
 * Build: tools\build_vk_window_test.ps1 */
#define _CRT_SECURE_NO_WARNINGS
#include <SDL3/SDL.h>
#include <SDL3/SDL_vulkan.h>
#define VK_NO_PROTOTYPES
#include <vulkan/vulkan.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define F(n) static PFN_##n p##n;
F(vkCreateInstance) F(vkEnumeratePhysicalDevices) F(vkGetPhysicalDeviceQueueFamilyProperties) F(vkCreateDevice)
F(vkGetDeviceQueue) F(vkGetPhysicalDeviceSurfaceSupportKHR) F(vkGetPhysicalDeviceSurfaceCapabilitiesKHR)
F(vkGetPhysicalDeviceSurfaceFormatsKHR) F(vkCreateSwapchainKHR) F(vkGetSwapchainImagesKHR) F(vkAcquireNextImageKHR)
F(vkQueuePresentKHR) F(vkCreateCommandPool) F(vkAllocateCommandBuffers) F(vkBeginCommandBuffer) F(vkEndCommandBuffer)
F(vkCmdPipelineBarrier) F(vkCmdClearColorImage) F(vkQueueSubmit) F(vkCreateSemaphore) F(vkCreateFence)
F(vkWaitForFences) F(vkResetFences) F(vkResetCommandBuffer) F(vkDeviceWaitIdle) F(vkGetPhysicalDeviceProperties)
#undef F
static VkDevice dev; static VkQueue q; static VkSwapchainKHR sc; static VkImage imgs[8];
static VkCommandBuffer cb; static VkSemaphore acq, done[8]; static VkFence fence;
static volatile int running = 1; static unsigned presents, fails;

static void frame(void)
{
    uint32_t idx;
    VkResult r = pvkAcquireNextImageKHR(dev, sc, 1000000000ull, acq, VK_NULL_HANDLE, &idx);
    if (r != VK_SUCCESS && r != VK_SUBOPTIMAL_KHR) { fails++; return; }
    pvkWaitForFences(dev, 1, &fence, VK_TRUE, UINT64_MAX); pvkResetFences(dev, 1, &fence);
    pvkResetCommandBuffer(cb, 0);
    VkCommandBufferBeginInfo bi = { VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };
    pvkBeginCommandBuffer(cb, &bi);
    VkImageMemoryBarrier b = { VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER, NULL, 0, VK_ACCESS_TRANSFER_WRITE_BIT,
        VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_QUEUE_FAMILY_IGNORED, VK_QUEUE_FAMILY_IGNORED,
        imgs[idx], { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 } };
    pvkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, NULL, 0, NULL, 1, &b);
    VkClearColorValue c = { .float32 = { 1.0f, 0.0f, 1.0f, 1.0f } };
    pvkCmdClearColorImage(cb, imgs[idx], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &c, 1, &b.subresourceRange);
    b.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT; b.dstAccessMask = 0;
    b.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL; b.newLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
    pvkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, 0, 0, NULL, 0, NULL, 1, &b);
    pvkEndCommandBuffer(cb);
    VkPipelineStageFlags ws = VK_PIPELINE_STAGE_TRANSFER_BIT;
    VkSubmitInfo si = { VK_STRUCTURE_TYPE_SUBMIT_INFO, NULL, 1, &acq, &ws, 1, &cb, 1, &done[idx] };
    pvkQueueSubmit(q, 1, &si, fence);
    VkPresentInfoKHR pi = { VK_STRUCTURE_TYPE_PRESENT_INFO_KHR, NULL, 1, &done[idx], 1, &sc, &idx, NULL };
    r = pvkQueuePresentKHR(q, &pi);
    if (r == VK_SUCCESS || r == VK_SUBOPTIMAL_KHR) presents++; else fails++;
}
static int render_thread(void* u) { (void)u; while (running) frame(); return 0; }

int main(int argc, char** argv)
{
    const int seconds = argc > 1 ? atoi(argv[1]) : 15;
    const int same = argc > 2 && !strcmp(argv[2], "same-thread");
    const char* pm = argc > 3 ? argv[3] : "fifo";
    const VkPresentModeKHR mode = !strcmp(pm, "immediate") ? VK_PRESENT_MODE_IMMEDIATE_KHR
                                : !strcmp(pm, "mailbox") ? VK_PRESENT_MODE_MAILBOX_KHR : VK_PRESENT_MODE_FIFO_KHR;
    const uint32_t extra = argc > 4 ? (uint32_t)atoi(argv[4]) : 1u;
    if (!SDL_Init(SDL_INIT_VIDEO)) { fprintf(stderr, "SDL_Init: %s\n", SDL_GetError()); return 1; }
    SDL_Window* w = SDL_CreateWindow("vk_window_test (magenta = OK)", 1280, 720, SDL_WINDOW_VULKAN);
    if (!w) { fprintf(stderr, "SDL_CreateWindow: %s\n", SDL_GetError()); return 1; }
    PFN_vkGetInstanceProcAddr gip = (PFN_vkGetInstanceProcAddr)SDL_Vulkan_GetVkGetInstanceProcAddr();
    pvkCreateInstance = (PFN_vkCreateInstance)gip(NULL, "vkCreateInstance");
    Uint32 ne; const char* const* ex = SDL_Vulkan_GetInstanceExtensions(&ne);
    VkApplicationInfo ai = { VK_STRUCTURE_TYPE_APPLICATION_INFO, NULL, "vk_window_test", 1, NULL, 0, VK_API_VERSION_1_2 };
    VkInstanceCreateInfo ici = { VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, NULL, 0, &ai, 0, NULL, ne, ex };
    VkInstance inst; if (pvkCreateInstance(&ici, NULL, &inst)) { fprintf(stderr, "vkCreateInstance failed\n"); return 1; }
#define L(n) p##n = (PFN_##n)gip(inst, #n);
    L(vkEnumeratePhysicalDevices) L(vkGetPhysicalDeviceQueueFamilyProperties) L(vkCreateDevice) L(vkGetDeviceQueue)
    L(vkGetPhysicalDeviceSurfaceSupportKHR) L(vkGetPhysicalDeviceSurfaceCapabilitiesKHR) L(vkGetPhysicalDeviceSurfaceFormatsKHR)
    L(vkCreateSwapchainKHR) L(vkGetSwapchainImagesKHR) L(vkAcquireNextImageKHR) L(vkQueuePresentKHR) L(vkCreateCommandPool)
    L(vkAllocateCommandBuffers) L(vkBeginCommandBuffer) L(vkEndCommandBuffer) L(vkCmdPipelineBarrier) L(vkCmdClearColorImage)
    L(vkQueueSubmit) L(vkCreateSemaphore) L(vkCreateFence) L(vkWaitForFences) L(vkResetFences) L(vkResetCommandBuffer)
    L(vkDeviceWaitIdle) L(vkGetPhysicalDeviceProperties)
#undef L
    VkSurfaceKHR surf;
    if (!SDL_Vulkan_CreateSurface(w, inst, NULL, &surf)) { fprintf(stderr, "surface: %s\n", SDL_GetError()); return 1; }
    uint32_t np = 1; VkPhysicalDevice pd; pvkEnumeratePhysicalDevices(inst, &np, &pd);
    VkPhysicalDeviceProperties pp; pvkGetPhysicalDeviceProperties(pd, &pp);
    uint32_t nq = 0; pvkGetPhysicalDeviceQueueFamilyProperties(pd, &nq, NULL);
    VkQueueFamilyProperties qf[16]; if (nq > 16) nq = 16; pvkGetPhysicalDeviceQueueFamilyProperties(pd, &nq, qf);
    uint32_t fam = 0; for (; fam < nq; fam++) { VkBool32 ok = 0; pvkGetPhysicalDeviceSurfaceSupportKHR(pd, fam, surf, &ok);
                                               if (ok && (qf[fam].queueFlags & VK_QUEUE_GRAPHICS_BIT)) break; }
    float pr = 1.0f; const char* dex[] = { VK_KHR_SWAPCHAIN_EXTENSION_NAME };
    VkDeviceQueueCreateInfo qci = { VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO, NULL, 0, fam, 1, &pr };
    VkDeviceCreateInfo dci = { VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, NULL, 0, 1, &qci, 0, NULL, 1, dex, NULL };
    if (pvkCreateDevice(pd, &dci, NULL, &dev)) { fprintf(stderr, "vkCreateDevice failed\n"); return 1; }
    pvkGetDeviceQueue(dev, fam, 0, &q);
    VkSurfaceCapabilitiesKHR caps; pvkGetPhysicalDeviceSurfaceCapabilitiesKHR(pd, surf, &caps);
    VkSwapchainCreateInfoKHR sci = { VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR, NULL, 0, surf, caps.minImageCount + extra,
        VK_FORMAT_B8G8R8A8_UNORM, VK_COLOR_SPACE_SRGB_NONLINEAR_KHR, caps.currentExtent, 1,
        VK_IMAGE_USAGE_TRANSFER_DST_BIT, VK_SHARING_MODE_EXCLUSIVE, 0, NULL, caps.currentTransform,
        VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR, mode, VK_TRUE, VK_NULL_HANDLE };
    if (pvkCreateSwapchainKHR(dev, &sci, NULL, &sc)) { fprintf(stderr, "vkCreateSwapchainKHR failed\n"); return 1; }
    uint32_t ni = 8; pvkGetSwapchainImagesKHR(dev, sc, &ni, imgs);
    VkCommandPoolCreateInfo cpi = { VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, NULL, VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT, fam };
    VkCommandPool pool; pvkCreateCommandPool(dev, &cpi, NULL, &pool);
    VkCommandBufferAllocateInfo cai = { VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, NULL, pool, VK_COMMAND_BUFFER_LEVEL_PRIMARY, 1 };
    pvkAllocateCommandBuffers(dev, &cai, &cb);
    VkSemaphoreCreateInfo sei = { VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO };
    pvkCreateSemaphore(dev, &sei, NULL, &acq);
    for (uint32_t i = 0; i < ni; i++) pvkCreateSemaphore(dev, &sei, NULL, &done[i]);
    VkFenceCreateInfo fci = { VK_STRUCTURE_TYPE_FENCE_CREATE_INFO, NULL, VK_FENCE_CREATE_SIGNALED_BIT };
    pvkCreateFence(dev, &fci, NULL, &fence);
    printf("GPU %s, %ux%u, %u images, %s, presenting from the %s thread\n", pp.deviceName, caps.currentExtent.width,
           caps.currentExtent.height, ni, pm, same ? "window's" : "second");
    fflush(stdout);
    SDL_Thread* t = same ? NULL : SDL_CreateThread(render_thread, "render", NULL);
    const Uint64 end = SDL_GetTicks() + (Uint64)seconds * 1000u;
    while (SDL_GetTicks() < end) {
        SDL_Event e; while (SDL_PollEvent(&e)) if (e.type == SDL_EVENT_QUIT) goto out;
        if (same) frame(); else SDL_Delay(5);
    }
out:
    running = 0; if (t) SDL_WaitThread(t, NULL);
    pvkDeviceWaitIdle(dev);
    printf("presents %u, failures %u\n", presents, fails);
    return 0;
}
