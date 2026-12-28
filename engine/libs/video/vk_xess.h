/* [up] Intel XeSS upscaling on Vulkan (vk_xess.cpp): the C side. Without the XeSS SDK in deps/
 * (CMake: PS3RECOMP_XESS) or off Windows the functions are stubs (vk_xess_wanted() is 0). */
#ifndef PS3RECOMP_VK_XESS_H
#define PS3RECOMP_VK_XESS_H
#include "vk_dlss.h"   /* vk_dlss_image */
#ifdef __cplusplus
extern "C" {
#endif

int  vk_xess_wanted(void);   /* XeSS chosen at start and libxess.dll beside the exe (before vkCreateInstance) */
int  vk_xess_instance_exts(const char** out, int max, unsigned* api);   /* before vkCreateInstance; *api = the least version */
int  vk_xess_device_exts(VkInstance inst, VkPhysicalDevice phys, const char** out, int max);   /* -1 = not on this GPU */
int  vk_xess_device_features(VkInstance inst, VkPhysicalDevice phys, void** chain);   /* writes to / adds to the chain; 1 = ok */
int  vk_xess_init(VkInstance inst, VkPhysicalDevice phys, VkDevice dev, PFN_vkGetDeviceProcAddr gdpa);   /* 1 = ready */
void vk_xess_drop(void);     /* the device would not take it: not available this session */
int  vk_xess_ready(void);    /* set up and not failed */
int  vk_xess_active(void);   /* ready and chosen now */
int  vk_xess_state(void);    /* 0 not in this build, 1 needs a restart (not chosen at start), 2 ready, 3 not on this GPU / failed */
const char* vk_xess_version(void);   /* the library's own version ("2.0.2" in SDK 3.0.2) once loaded, else NULL */
/* One frame, as vk_dlss_evaluate: 1 when XeSS wrote out. */
int  vk_xess_evaluate(VkCommandBuffer cmd, PFN_vkCmdPipelineBarrier bar,
                      const vk_dlss_image* color, const vk_dlss_image* depth, const vk_dlss_image* mv,
                      const vk_dlss_image* mask, const vk_dlss_image* out, float jx, float jy, int reset);
float vk_xess_sharp(void);   /* the sharpening its picture gets before the Sharpen setting's */
void vk_xess_shutdown(void);

#ifdef __cplusplus
}
#endif
#endif
