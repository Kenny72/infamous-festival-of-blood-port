/* [up] Intel XeSS (super resolution) through Intel's XeSS SDK 3.0.2 (deps/xess-3.0.2), Vulkan.
 *
 * The Upscaler choice "XeSS" (F2 > Graphics, PS3RECOMP_UPSCALER=xess). Intel's signed libxess.dll (beside the exe;
 * rebuild_win.py copies it with Intel's licence and third-party notices, which must go with it) is loaded at run
 * time: without it, off Windows, or on a GPU without what it asks for, the temporal FSR runs instead.
 *
 * XeSS needs extensions and features at instance / device creation (shaderStorageImageWriteWithoutFormat,
 * VK_EXT_mutable_descriptor_type, and int8 / dot product where there), so it is set up only when it is the choice
 * at start: no other session's device changes. Chosen later in F2 it waits for a restart (vk_xess_state 1).
 *
 * Inputs are DLSS's and FSR's (vk_upscale.inc): the composite's gamma-encoded colour at the internal size
 * (XESS_INIT_FLAG_LDR_INPUT_COLOR), the scene depth (not inverted), camera motion vectors in render pixels without
 * jitter (low resolution, current -> previous), the reactive mask as the responsive pixel mask, the jitter in
 * render pixels. Inputs are read in SHADER_READ_ONLY_OPTIMAL, the output is written in GENERAL. */
#define VK_NO_PROTOTYPES
#include "vk_xess.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
extern "C" int vk_postfx_upscaler_setting(void);   /* vk_postfx.c: 4 = XeSS */
extern "C" int vk_postfx_temporal_ok(void);

#if defined(PS3RECOMP_XESS) && defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <xess/xess_vk.h>

#define XESS_LOG(...) do { fprintf(stderr, "[RSX vulkan] [xess] " __VA_ARGS__); } while (0)

#define XESS_FNS(X) X(xessGetVersion) X(xessDestroyContext) X(xessSetLoggingCallback) X(xessIsOptimalDriver) \
    X(xessGetOptimalInputResolution) X(xessVKGetRequiredInstanceExtensions) X(xessVKGetRequiredDeviceExtensions) \
    X(xessVKGetRequiredDeviceFeatures) X(xessVKCreateContext) X(xessVKInit) X(xessVKExecute)

static struct {
    HMODULE dll;
    int tried, off, ok, failed;          /* off: this GPU / driver has not what it asks for */
#define X(f) decltype(&::f) f;
    XESS_FNS(X)
#undef X
    VkDevice dev;
    PFN_vkDeviceWaitIdle wait_idle;
    xess_context_handle_t ctx;
    unsigned rw, rh, dw, dh, flags;
    int inited;
    unsigned n, nerr;
    char version[32];
} X_;

static int xess_path(wchar_t* p, size_t cap)
{
    wchar_t d[1024];
    const DWORD n = GetModuleFileNameW(NULL, d, 1024);
    if (n == 0 || n >= 1024) return 0;
    wchar_t* e = d + n;
    while (e > d && e[-1] != L'\\' && e[-1] != L'/') e--;
    *e = 0;
    swprintf(p, cap, L"%lslibxess.dll", d);
    const DWORD a = GetFileAttributesW(p);
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}
static int xess_file(void)
{
    static int have = -1;
    if (have < 0) { wchar_t p[1100]; have = xess_path(p, 1100); }
    return have;
}

static int xess_load(void)
{
    if (X_.tried) return X_.dll != NULL;
    X_.tried = 1;
    wchar_t p[1100];
    if (!xess_path(p, 1100)) { XESS_LOG("libxess.dll is not beside the exe: FSR instead\n"); return 0; }
    HMODULE m = LoadLibraryW(p);
    if (!m) { XESS_LOG("could not load libxess.dll (error %lu): FSR instead\n", (unsigned long)GetLastError()); return 0; }
    int miss = 0;
#define X(f) if (!(X_.f = (decltype(&::f))(void*)GetProcAddress(m, #f))) { XESS_LOG("libxess.dll has no %s\n", #f); miss = 1; }
    XESS_FNS(X)
#undef X
    if (miss) { FreeLibrary(m); return 0; }
    X_.dll = m;
    xess_version_t v;
    memset(&v, 0, sizeof v);
    if (X_.xessGetVersion(&v) == XESS_RESULT_SUCCESS)
        snprintf(X_.version, sizeof X_.version, "%u.%u.%u", (unsigned)v.major, (unsigned)v.minor, (unsigned)v.patch);
    XESS_LOG("Intel XeSS %s loaded\n", X_.version);
    return 1;
}

extern "C" int vk_xess_wanted(void)
{
    static int w = -1;   /* the choice at start: the device is made once */
    if (w < 0) w = vk_postfx_upscaler_setting() == 4 && xess_load();
    return w && !X_.off;
}

extern "C" int vk_xess_instance_exts(const char** out, int max, unsigned* api)
{
    uint32_t n = 0, ver = 0;
    const char* const* e = NULL;
    const xess_result_t r = X_.xessVKGetRequiredInstanceExtensions(&n, &e, &ver);
    if (r < 0) { XESS_LOG("not with this Vulkan loader (%d): FSR instead\n", (int)r); X_.off = 1; return 0; }
    if (api) *api = ver;
    int k = 0;
    for (uint32_t i = 0; i < n && k < max; i++) out[k++] = e[i];
    return k;
}

extern "C" int vk_xess_device_exts(VkInstance inst, VkPhysicalDevice phys, const char** out, int max)
{
    uint32_t n = 0;
    const char* const* e = NULL;
    const xess_result_t r = X_.xessVKGetRequiredDeviceExtensions(inst, phys, &n, &e);
    if (r < 0) { XESS_LOG("this graphics card or driver lacks what XeSS asks for (%d): FSR instead\n", (int)r); X_.off = 1; return -1; }
    int k = 0;
    for (uint32_t i = 0; i < n && k < max; i++) out[k++] = e[i];
    return k;
}

extern "C" int vk_xess_device_features(VkInstance inst, VkPhysicalDevice phys, void** chain)
{
    const xess_result_t r = X_.xessVKGetRequiredDeviceFeatures(inst, phys, chain);
    if (r < 0) { XESS_LOG("this graphics card or driver lacks a feature XeSS asks for (%d): FSR instead\n", (int)r); X_.off = 1; return 0; }
    return 1;
}

extern "C" void vk_xess_drop(void) { X_.off = 1; }

static void xess_msg(const char* m, xess_logging_level_t lv)
{
    static volatile LONG n;
    if (m && InterlockedIncrement(&n) <= 40)
        XESS_LOG("intel %s: %s\n", lv >= XESS_LOGGING_LEVEL_ERROR ? "error" : lv == XESS_LOGGING_LEVEL_WARNING ? "warning" : "info", m);
}

extern "C" int vk_xess_init(VkInstance inst, VkPhysicalDevice phys, VkDevice dev, PFN_vkGetDeviceProcAddr gdpa)
{
    if (!X_.dll || X_.off) return 0;
    X_.dev = dev;
    X_.wait_idle = (PFN_vkDeviceWaitIdle)gdpa(dev, "vkDeviceWaitIdle");
    const xess_result_t r = X_.xessVKCreateContext(inst, phys, dev, &X_.ctx);
    if (r < 0 || !X_.ctx) { XESS_LOG("context creation failed (%d): FSR instead\n", (int)r); X_.ctx = NULL; X_.failed = 1; return 0; }
    X_.xessSetLoggingCallback(X_.ctx, XESS_LOGGING_LEVEL_WARNING, xess_msg);
    if (X_.xessIsOptimalDriver(X_.ctx) == XESS_RESULT_WARNING_OLD_DRIVER) XESS_LOG("Intel suggests a newer graphics driver for XeSS\n");
    X_.ok = 1;
    return 1;
}

extern "C" int vk_xess_ready(void) { return X_.ok && !X_.failed; }
extern "C" int vk_xess_active(void) { return vk_xess_ready() && vk_postfx_temporal_ok() && vk_postfx_upscaler_setting() == 4; }
extern "C" int vk_xess_state(void) { return vk_xess_ready() ? 2 : (X_.tried || X_.off || X_.failed) ? 3 : xess_file() ? 1 : 0; }
extern "C" const char* vk_xess_version(void) { return X_.version[0] ? X_.version : NULL; }

/* GENERAL <-> SHADER_READ_ONLY_OPTIMAL for the images XeSS reads */
static void xess_layouts(VkCommandBuffer cmd, PFN_vkCmdPipelineBarrier bar, const vk_dlss_image* const* ims, int n, int to_read)
{
    VkImageMemoryBarrier b[4];
    memset(b, 0, sizeof b);
    for (int i = 0; i < n; i++) {
        b[i].sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
        b[i].srcAccessMask = to_read ? VK_ACCESS_MEMORY_WRITE_BIT : VK_ACCESS_SHADER_READ_BIT;
        b[i].dstAccessMask = to_read ? VK_ACCESS_SHADER_READ_BIT : (VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT);
        b[i].oldLayout = to_read ? VK_IMAGE_LAYOUT_GENERAL : VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        b[i].newLayout = to_read ? VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL : VK_IMAGE_LAYOUT_GENERAL;
        b[i].srcQueueFamilyIndex = b[i].dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        b[i].image = ims[i]->image;
        b[i].subresourceRange.aspectMask = ims[i]->layout_aspect;
        b[i].subresourceRange.levelCount = 1;
        b[i].subresourceRange.layerCount = 1;
    }
    bar(cmd, to_read ? VK_PIPELINE_STAGE_ALL_COMMANDS_BIT : VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
        to_read ? VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT : VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, 0, 0, NULL, 0, NULL, (uint32_t)n, b);
}

static xess_vk_image_view_info xess_view(const vk_dlss_image* im)
{
    xess_vk_image_view_info v;
    memset(&v, 0, sizeof v);
    v.imageView = im->view; v.image = im->image;
    v.subresourceRange.aspectMask = im->aspect;
    v.subresourceRange.levelCount = 1; v.subresourceRange.layerCount = 1;
    v.format = im->format; v.width = im->w; v.height = im->h;
    return v;
}

/* XeSS has no sharpening in it (FSR 3 sharpens by itself, vk_ffxup.cpp): next to the others its picture is soft at every
 * quality, 100% too, with right inputs (2026-12-27: the jitter's signs and frame, colour space, exposure, mask, motion and
 * Intel's other network models tried, none sharper). So it gets an RCAS of its own, by the render size: 0.85 at 100%,
 * 0.5 at half (0.85 there brings out a grain on still ground). PS3RECOMP_XESS_SHARPEN=<0..1>: that at every size. */
extern "C" float vk_xess_sharp(void)
{
    static float v = -2.0f;
    if (v < -1.5f) {
        const char* e = getenv("PS3RECOMP_XESS_SHARPEN");
        v = e && *e ? strtof(e, NULL) : -1.0f;
        if (v > 1.0f) v = 1.0f;
    }
    if (v >= 0.0f) return v;
    const float k = X_.dh ? (float)X_.rh / (float)X_.dh : 1.0f;
    return 0.15f + 0.7f * (k < 1.0f ? k : 1.0f);
}

static int xess_setup(const vk_dlss_image* color, const vk_dlss_image* out, unsigned flags)
{
    if (X_.inited && X_.wait_idle) X_.wait_idle(X_.dev);   /* its earlier frames must be done */
    static const struct { xess_quality_settings_t q; const char* name; } qs[] = {
        { XESS_QUALITY_SETTING_ULTRA_QUALITY_PLUS, "Ultra Quality Plus" }, { XESS_QUALITY_SETTING_ULTRA_QUALITY, "Ultra Quality" },
        { XESS_QUALITY_SETTING_QUALITY, "Quality" }, { XESS_QUALITY_SETTING_BALANCED, "Balanced" },
        { XESS_QUALITY_SETTING_PERFORMANCE, "Performance" }, { XESS_QUALITY_SETTING_ULTRA_PERFORMANCE, "Ultra Performance" } };
    const xess_2d_t dst = { out->w, out->h };
    xess_quality_settings_t q = XESS_QUALITY_SETTING_ULTRA_PERFORMANCE;
    const char* name = "Ultra Performance";
    if (color->w == out->w && color->h == out->h) { q = XESS_QUALITY_SETTING_AA; name = "Native Anti-Aliasing"; }
    else for (unsigned i = 0; i < sizeof qs / sizeof qs[0]; i++) {   /* the first preset whose range takes our size (it is ours) */
        xess_2d_t o = { 0, 0 }, lo = { 0, 0 }, hi = { 0, 0 };
        if (X_.xessGetOptimalInputResolution(X_.ctx, &dst, qs[i].q, &o, &lo, &hi) < 0) continue;
        if (color->w >= lo.x && color->h >= lo.y && color->w <= hi.x && color->h <= hi.y) { q = qs[i].q; name = qs[i].name; break; }
    }
    xess_vk_init_params_t ip;
    memset(&ip, 0, sizeof ip);
    ip.outputResolution = dst;
    ip.qualitySetting = q;
    ip.initFlags = flags;
    const xess_result_t r = X_.xessVKInit(X_.ctx, &ip);
    if (r < 0) { XESS_LOG("setup for %ux%u -> %ux%u failed (%d): FSR instead\n", color->w, color->h, out->w, out->h, (int)r); X_.failed = 1; return 0; }
    X_.inited = 1; X_.flags = flags;
    X_.rw = color->w; X_.rh = color->h; X_.dw = out->w; X_.dh = out->h;
    XESS_LOG("%ux%u -> %ux%u, preset %s%s\n", X_.rw, X_.rh, X_.dw, X_.dh, name,
             flags & XESS_INIT_FLAG_RESPONSIVE_PIXEL_MASK ? ", with the responsive pixel mask" : "");
    return 1;
}

extern "C" int vk_xess_evaluate(VkCommandBuffer cmd, PFN_vkCmdPipelineBarrier bar,
                                const vk_dlss_image* color, const vk_dlss_image* depth, const vk_dlss_image* mv,
                                const vk_dlss_image* mask, const vk_dlss_image* out, float jx, float jy, int reset)
{
    if (!vk_xess_ready() || !color || !depth || !mv || !out) return 0;
    static int nomask = -1;   /* PS3RECOMP_XESS_MASK=0 (test switch) */
    if (nomask < 0) { const char* e = getenv("PS3RECOMP_XESS_MASK"); nomask = e && *e == '0'; }
    if (nomask) mask = NULL;
    /* The mask is part of XeSS's setup, and a new setup must not happen under frames still being recorded: the setup
     * waits for the mask (60 frames, then without), and is only made again for a new size (between frames). */
    static unsigned waited;
    const int same = X_.inited && X_.rw == color->w && X_.rh == color->h && X_.dw == out->w && X_.dh == out->h;
    if (same) {
        if (!(X_.flags & XESS_INIT_FLAG_RESPONSIVE_PIXEL_MASK)) mask = NULL;
        else if (!mask) return 0;   /* this frame by the post chain */
    } else if (!mask && !nomask && waited < 60u) { waited++; return 0; }
    const unsigned flags = XESS_INIT_FLAG_LDR_INPUT_COLOR | (mask ? (unsigned)XESS_INIT_FLAG_RESPONSIVE_PIXEL_MASK : 0u);
    if (!same) {
        if (!xess_setup(color, out, flags)) return 0;
        reset = 1;
    }
    const vk_dlss_image* ins[4] = { color, depth, mv, mask };
    const int nin = mask ? 4 : 3;
    xess_layouts(cmd, bar, ins, nin, 1);
    xess_vk_execute_params_t p;
    memset(&p, 0, sizeof p);
    p.colorTexture = xess_view(color);
    p.velocityTexture = xess_view(mv);
    p.depthTexture = xess_view(depth);
    if (mask) p.responsivePixelMaskTexture = xess_view(mask);
    p.outputTexture = xess_view(out);
    p.jitterOffsetX = jx; p.jitterOffsetY = jy;
    p.exposureScale = 1.0f;
    p.resetHistory = reset ? 1u : 0u;
    p.inputWidth = color->w; p.inputHeight = color->h;
    const xess_result_t r = X_.xessVKExecute(X_.ctx, cmd, &p);
    xess_layouts(cmd, bar, ins, nin, 0);
    if (r < 0) {
        if (X_.nerr++ < 4u) XESS_LOG("frame failed (%d)\n", (int)r);
        if (X_.nerr >= 60u) { XESS_LOG("off after %u failed frames: FSR instead\n", X_.nerr); X_.failed = 1; }
        return 0;
    }
    if (X_.n++ == 0u) XESS_LOG("first frame\n");
    return 1;
}

extern "C" void vk_xess_shutdown(void)
{
    if (X_.ctx) X_.xessDestroyContext(X_.ctx);
    if (X_.dll) FreeLibrary(X_.dll);
    memset(&X_, 0, sizeof X_);
}

#else   /* built without the SDK, or not Windows: the temporal FSR stands in */
extern "C" int vk_xess_wanted(void) { return 0; }
extern "C" int vk_xess_instance_exts(const char** o, int m, unsigned* a) { (void)o; (void)m; (void)a; return 0; }
extern "C" int vk_xess_device_exts(VkInstance i, VkPhysicalDevice p, const char** o, int m) { (void)i; (void)p; (void)o; (void)m; return -1; }
extern "C" int vk_xess_device_features(VkInstance i, VkPhysicalDevice p, void** c) { (void)i; (void)p; (void)c; return 0; }
extern "C" int vk_xess_init(VkInstance i, VkPhysicalDevice p, VkDevice d, PFN_vkGetDeviceProcAddr g) { (void)i; (void)p; (void)d; (void)g; return 0; }
extern "C" void vk_xess_drop(void) {}
extern "C" float vk_xess_sharp(void) { return 0.0f; }
extern "C" int vk_xess_ready(void) { return 0; }
extern "C" int vk_xess_active(void) { return 0; }
extern "C" int vk_xess_state(void) { return 0; }
extern "C" const char* vk_xess_version(void) { return NULL; }
extern "C" int vk_xess_evaluate(VkCommandBuffer c, PFN_vkCmdPipelineBarrier b, const vk_dlss_image* a, const vk_dlss_image* z,
                                const vk_dlss_image* m, const vk_dlss_image* k, const vk_dlss_image* o, float x, float y, int r)
{ (void)c; (void)b; (void)a; (void)z; (void)m; (void)k; (void)o; (void)x; (void)y; (void)r; return 0; }
extern "C" void vk_xess_shutdown(void) {}
#endif
