#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#ifndef CINTERFACE
#define CINTERFACE
#endif
#ifndef COBJMACROS
#define COBJMACROS
#endif

#include "core/aron_internal.h"
#include "backend/win32/aron_dwrite_bridge.h"

#include <windows.h>
#include <d3d11.h>
#include <dxgi1_2.h>
#include <wincodec.h>
#include <objbase.h>

#include <math.h>
#include <stdlib.h>
#include <string.h>

static const IID ARON_IID_IDXGIFactory2 = {
    0x50c83a1cu, 0xe072u, 0x4c48u, {0x87u, 0xb0u, 0x36u, 0x30u, 0xfau, 0x36u, 0xa6u, 0xd0u}
};

struct AronImageNode {
    AronImage *img;
    struct AronImageNode *next;
};

struct AronBackend {
    bool is_headless;
    HWND hwnd;
    int width;
    int height;
    uint32_t dpi;
    AronBackdropMode requested_backdrop;
    AronBackdropMode effective_backdrop;

    ID3D11Device *d3d_dev;
    ID3D11DeviceContext *d3d_ctx;
    IDXGIDevice1 *dxgi_dev;
    IDXGISwapChain1 *swap_chain;

    AronDcompCtx *dcomp;

    ID3D11Texture2D *headless_tex;
    ID3D11Texture2D *staging_tex;

    AronD2dCtx *d2d;
    AronDwCtx *dw;
    IWICImagingFactory *wic;
    bool co_init_ok;

    struct AronImageNode *images;
    bool staging_dirty;
};

static wchar_t *aron__bk_utf8_to_wide(const char *utf8) {
    if (!utf8) utf8 = "";
    int len = MultiByteToWideChar(CP_UTF8, 0, utf8, -1, NULL, 0);
    if (len <= 0) return NULL;
    wchar_t *w = (wchar_t *)malloc((size_t)len * sizeof(wchar_t));
    if (!w) return NULL;
    if (MultiByteToWideChar(CP_UTF8, 0, utf8, -1, w, len) <= 0) {
        free(w);
        return NULL;
    }
    return w;
}

static void aron__bk_release_dcomp(AronBackend *b) {
    if (!b) return;
    if (b->dcomp) {
        aron_dcomp_destroy(b->dcomp);
        b->dcomp = NULL;
    }
}

static void aron__bk_release_target_objects(AronBackend *b) {
    if (!b) return;
    if (b->d2d) {
        aron_d2d_release_target(b->d2d);
    }
    if (b->d3d_ctx) {
        ID3D11DeviceContext_ClearState(b->d3d_ctx);
        ID3D11DeviceContext_Flush(b->d3d_ctx);
    }
    if (b->headless_tex) {
        ID3D11Texture2D_Release(b->headless_tex);
        b->headless_tex = NULL;
    }
    if (b->staging_tex) {
        ID3D11Texture2D_Release(b->staging_tex);
        b->staging_tex = NULL;
    }
    aron__bk_release_dcomp(b);
    if (b->swap_chain) {
        IDXGISwapChain1_Release(b->swap_chain);
        b->swap_chain = NULL;
    }
}

static void aron__bk_invalidate_images(AronBackend *b) {
    if (!b) return;
    for (struct AronImageNode *n = b->images; n != NULL; n = n->next) {
        if (n->img && n->img->gpu_handle) {
            aron_d2d_release_bitmap(n->img->gpu_handle);
            n->img->gpu_handle = NULL;
        }
    }
}

static void aron__bk_release_device_objects(AronBackend *b) {
    if (!b) return;
    aron__bk_invalidate_images(b);
    aron__bk_release_target_objects(b);
    if (b->d2d) {
        aron_d2d_destroy(b->d2d);
        b->d2d = NULL;
    }
    if (b->dw) {
        aron_dw_clear_cache(b->dw);
    }
    if (b->dxgi_dev) {
        IDXGIDevice1_Release(b->dxgi_dev);
        b->dxgi_dev = NULL;
    }
    if (b->d3d_ctx) {
        ID3D11DeviceContext_Release(b->d3d_ctx);
        b->d3d_ctx = NULL;
    }
    if (b->d3d_dev) {
        ID3D11Device_Release(b->d3d_dev);
        b->d3d_dev = NULL;
    }
}

static bool aron__bk_bind_swapchain_surface(AronBackend *b) {
    if (!b || !b->swap_chain || !b->d2d) return false;
    IDXGISurface *surf = NULL;
    HRESULT hr = IDXGISwapChain1_GetBuffer(b->swap_chain, 0, &IID_IDXGISurface, (void **)&surf);
    if (FAILED(hr) || !surf) return false;

    bool premul = (b->dcomp != NULL) || (b->effective_backdrop != ARON_BACKDROP_SOLID);
    bool cleartype = !premul;
    bool ok = aron_d2d_set_target_surface(b->d2d, surf, b->dpi, premul, cleartype);
    IDXGISurface_Release(surf);
    return ok;
}

static bool aron__bk_create_window_swapchain(AronBackend *b) {
    if (!b || !b->dxgi_dev || !b->d3d_dev || !b->hwnd) return false;

    IDXGIAdapter *adapter = NULL;
    IDXGIFactory2 *factory2 = NULL;
    HRESULT hr = IDXGIDevice1_GetAdapter(b->dxgi_dev, &adapter);
    if (FAILED(hr) || !adapter) return false;

    hr = IDXGIAdapter_GetParent(adapter, &ARON_IID_IDXGIFactory2, (void **)&factory2);
    IDXGIAdapter_Release(adapter);
    if (FAILED(hr) || !factory2) return false;

    UINT pw = (UINT)(b->width > 0 ? b->width : 1);
    UINT ph = (UINT)(b->height > 0 ? b->height : 1);

    DXGI_SWAP_CHAIN_DESC1 sc;
    memset(&sc, 0, sizeof(sc));
    sc.Width = pw;
    sc.Height = ph;
    sc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    sc.SampleDesc.Count = 1;
    sc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sc.BufferCount = 2;
    sc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
    sc.Scaling = DXGI_SCALING_STRETCH;

    b->effective_backdrop = ARON_BACKDROP_SOLID;
    sc.AlphaMode = DXGI_ALPHA_MODE_PREMULTIPLIED;
    hr = IDXGIFactory2_CreateSwapChainForComposition(
        factory2, (IUnknown *)b->d3d_dev, &sc, NULL, &b->swap_chain);
    if (SUCCEEDED(hr) && b->swap_chain) {
        b->dcomp = aron_dcomp_bind(b->dxgi_dev, b->hwnd, b->swap_chain);
        if (b->dcomp) {
            b->effective_backdrop = b->requested_backdrop;
        } else {
            IDXGISwapChain1_Release(b->swap_chain);
            b->swap_chain = NULL;
        }
    }

    if (!b->swap_chain) {
        sc.AlphaMode = DXGI_ALPHA_MODE_IGNORE;
        hr = IDXGIFactory2_CreateSwapChainForHwnd(
            factory2, (IUnknown *)b->d3d_dev, b->hwnd, &sc, NULL, NULL, &b->swap_chain);
        if (FAILED(hr) || !b->swap_chain) {
            IDXGIFactory2_Release(factory2);
            return false;
        }
        b->effective_backdrop = ARON_BACKDROP_SOLID;
    }

    IDXGIFactory2_Release(factory2);
    return aron__bk_bind_swapchain_surface(b);
}

static bool aron__bk_create_headless_surfaces(AronBackend *b) {
    if (!b || !b->d3d_dev || !b->d2d) return false;
    UINT pw = (UINT)(b->width > 0 ? b->width : 1);
    UINT ph = (UINT)(b->height > 0 ? b->height : 1);

    D3D11_TEXTURE2D_DESC td;
    memset(&td, 0, sizeof(td));
    td.Width = pw;
    td.Height = ph;
    td.MipLevels = 1;
    td.ArraySize = 1;
    td.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;

    HRESULT hr = ID3D11Device_CreateTexture2D(b->d3d_dev, &td, NULL, &b->headless_tex);
    if (FAILED(hr) || !b->headless_tex) return false;

    D3D11_TEXTURE2D_DESC sd = td;
    sd.Usage = D3D11_USAGE_STAGING;
    sd.BindFlags = 0;
    sd.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    hr = ID3D11Device_CreateTexture2D(b->d3d_dev, &sd, NULL, &b->staging_tex);
    if (FAILED(hr) || !b->staging_tex) return false;

    IDXGISurface *surf = NULL;
    hr = ID3D11Texture2D_QueryInterface(b->headless_tex, &IID_IDXGISurface, (void **)&surf);
    if (FAILED(hr) || !surf) return false;

    bool ok = aron_d2d_set_target_surface(b->d2d, surf, b->dpi, true, false);
    IDXGISurface_Release(surf);
    b->staging_dirty = true;
    return ok;
}

static bool aron__bk_init_device_and_targets(AronBackend *b) {
    if (!b) return false;
    UINT flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
    D3D_FEATURE_LEVEL fl_out = D3D_FEATURE_LEVEL_11_0;
    const D3D_FEATURE_LEVEL fls[] = {
        D3D_FEATURE_LEVEL_11_1,
        D3D_FEATURE_LEVEL_11_0,
        D3D_FEATURE_LEVEL_10_1,
        D3D_FEATURE_LEVEL_10_0
    };

    HRESULT hr = E_FAIL;
    if (b->is_headless) {
        hr = D3D11CreateDevice(
            NULL, D3D_DRIVER_TYPE_WARP, NULL, flags, fls, 4, D3D11_SDK_VERSION,
            &b->d3d_dev, &fl_out, &b->d3d_ctx);
    } else {
        hr = D3D11CreateDevice(
            NULL, D3D_DRIVER_TYPE_HARDWARE, NULL, flags, fls, 4, D3D11_SDK_VERSION,
            &b->d3d_dev, &fl_out, &b->d3d_ctx);
        if (FAILED(hr)) {
            hr = D3D11CreateDevice(
                NULL, D3D_DRIVER_TYPE_WARP, NULL, flags, fls, 4, D3D11_SDK_VERSION,
                &b->d3d_dev, &fl_out, &b->d3d_ctx);
        }
    }
    if (FAILED(hr) || !b->d3d_dev || !b->d3d_ctx) {
        return false;
    }

    hr = ID3D11Device_QueryInterface(b->d3d_dev, &IID_IDXGIDevice1, (void **)&b->dxgi_dev);
    if (FAILED(hr) || !b->dxgi_dev) {
        return false;
    }
    (void)IDXGIDevice1_SetMaximumFrameLatency(b->dxgi_dev, 1);

    b->d2d = aron_d2d_create(b->dxgi_dev);
    if (!b->d2d) {
        return false;
    }

    if (b->is_headless) {
        return aron__bk_create_headless_surfaces(b);
    }
    return aron__bk_create_window_swapchain(b);
}

static bool aron__bk_ensure_wic(AronBackend *b) {
    if (!b) return false;
    if (b->wic) return true;
    HRESULT co = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    if (co == S_OK || co == S_FALSE) {
        b->co_init_ok = true;
    }
    HRESULT hr = CoCreateInstance(
        &CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER,
        &IID_IWICImagingFactory, (void **)&b->wic);
    return SUCCEEDED(hr) && b->wic != NULL;
}

static void aron__bk_destroy(AronBackend *b) {
    if (!b) return;
    aron__bk_release_device_objects(b);

    while (b->images) {
        struct AronImageNode *n = b->images;
        b->images = n->next;
        if (n->img) {
            free(n->img->pbgra);
            free(n->img);
        }
        free(n);
    }

    if (b->dw) {
        aron_dw_destroy(b->dw);
        b->dw = NULL;
    }
    if (b->wic) {
        IWICImagingFactory_Release(b->wic);
        b->wic = NULL;
    }
    if (b->co_init_ok) {
        CoUninitialize();
        b->co_init_ok = false;
    }
    free(b);
}

static AronBackend *aron__bk_create_common(bool headless, void *native_window, int width,
                                           int height, uint32_t dpi, AronBackdropMode backdrop) {
    AronBackend *b = (AronBackend *)calloc(1u, sizeof(AronBackend));
    if (!b) return NULL;
    b->is_headless = headless;
    b->hwnd = (HWND)native_window;
    b->width = width > 0 ? width : 1;
    b->height = height > 0 ? height : 1;
    b->dpi = dpi >= 96u ? dpi : 96u;
    b->requested_backdrop = backdrop;
    b->effective_backdrop = ARON_BACKDROP_SOLID;

    b->dw = aron_dw_create();
    if (!b->dw || !aron__bk_init_device_and_targets(b)) {
        aron__bk_destroy(b);
        return NULL;
    }
    return b;
}

static AronBackend *aron__bk_create_window_target(void *native_window, int width, int height,
                                                  uint32_t dpi, AronBackdropMode backdrop) {
    if (!native_window) return NULL;
    return aron__bk_create_common(false, native_window, width, height, dpi, backdrop);
}

static AronBackend *aron__bk_create_headless_target(int width, int height, uint32_t dpi) {
    return aron__bk_create_common(true, NULL, width, height, dpi, ARON_BACKDROP_SOLID);
}

static bool aron__bk_resize(AronBackend *b, int width, int height, uint32_t dpi) {
    if (!b) return false;
    int nw = width > 0 ? width : 1;
    int nh = height > 0 ? height : 1;
    uint32_t ndpi = dpi >= 96u ? dpi : 96u;
    if (nw == b->width && nh == b->height && ndpi == b->dpi) {
        return true;
    }
    b->width = nw;
    b->height = nh;
    b->dpi = ndpi;

    if (b->is_headless) {
        aron_d2d_release_target(b->d2d);
        if (b->headless_tex) { ID3D11Texture2D_Release(b->headless_tex); b->headless_tex = NULL; }
        if (b->staging_tex) { ID3D11Texture2D_Release(b->staging_tex); b->staging_tex = NULL; }
        return aron__bk_create_headless_surfaces(b);
    }

    if (!b->swap_chain) return false;
    aron_d2d_release_target(b->d2d);
    HRESULT hr = IDXGISwapChain1_ResizeBuffers(b->swap_chain, 0, (UINT)nw, (UINT)nh, DXGI_FORMAT_UNKNOWN, 0);
    if (hr == (HRESULT)DXGI_ERROR_DEVICE_REMOVED || hr == (HRESULT)DXGI_ERROR_DEVICE_RESET) {
        return false;
    }
    return SUCCEEDED(hr) && aron__bk_bind_swapchain_surface(b);
}

static bool aron__bk_reset_device(AronBackend *b) {
    if (!b) return false;
    aron__bk_release_device_objects(b);
    return aron__bk_init_device_and_targets(b);
}

static bool aron__bk_set_backdrop(AronBackend *b, AronBackdropMode backdrop) {
    if (!b) return false;
    if (b->is_headless) {
        b->requested_backdrop = ARON_BACKDROP_SOLID;
        b->effective_backdrop = ARON_BACKDROP_SOLID;
        return true;
    }
    if (b->requested_backdrop == backdrop && b->effective_backdrop == backdrop) return true;
    b->requested_backdrop = backdrop;
    if (b->dcomp != NULL && b->swap_chain != NULL) {
        b->effective_backdrop = backdrop;
        return true;
    }
    aron__bk_release_target_objects(b);
    return aron__bk_create_window_swapchain(b);
}

static bool aron__bk_begin_frame(AronBackend *b, AronColor clear_color) {
    if (!b || !b->d2d) return false;
    if (!b->is_headless && !aron__bk_bind_swapchain_surface(b)) {
        return false;
    }
    bool transparent = (b->effective_backdrop != ARON_BACKDROP_SOLID) && (clear_color.a == 0u);
    if (b->effective_backdrop == ARON_BACKDROP_SOLID && !b->is_headless) {
        clear_color.a = 255u;
    }
    return aron_d2d_begin_draw(b->d2d, clear_color, transparent);
}

static bool aron__bk_submit_cmds(AronBackend *b, const AronCmd *cmds, size_t count) {
    if (!b || !b->d2d) return false;
    return aron_d2d_submit_cmds(b->d2d, b->dw, cmds, count);
}

static bool aron__bk_end_frame(AronBackend *b) {
    if (!b || !b->d2d) return false;
    bool device_lost = false;
    bool ok = aron_d2d_end_draw(b->d2d, &device_lost);
    if (device_lost) {
        return aron__bk_reset_device(b);
    }
    if (!ok) return false;

    if (b->is_headless) {
        b->staging_dirty = true;
        return true;
    }

    /* DXGI flip model requires unbinding buffer 0 before Present to avoid stale/alternating buffer reads */
    aron_d2d_release_target(b->d2d);
    if (!b->swap_chain) return false;
    HRESULT hr = IDXGISwapChain1_Present(b->swap_chain, 1, 0);
    if (hr == (HRESULT)DXGI_ERROR_DEVICE_REMOVED || hr == (HRESULT)DXGI_ERROR_DEVICE_RESET) {
        return aron__bk_reset_device(b);
    }
    return SUCCEEDED(hr);
}

static AronVec2 aron__bk_measure_text(AronBackend *b, AronFontRole role, const char *utf8,
                                      float max_w, bool wrap) {
    if (!b || !b->dw) return (AronVec2){0.0f, 0.0f};
    return aron_dw_measure_text(b->dw, role, utf8, max_w, wrap);
}

static size_t aron__bk_hit_test_text_point(AronBackend *b, AronFontRole role, const char *utf8,
                                           float max_w, bool wrap, float px, float py) {
    if (!b || !b->dw) return 0u;
    return aron_dw_hit_test_point(b->dw, role, utf8, max_w, wrap, px, py);
}

static AronRect aron__bk_hit_test_text_pos(AronBackend *b, AronFontRole role, const char *utf8,
                                           float max_w, bool wrap, size_t utf8_byte_pos) {
    if (!b || !b->dw) return (AronRect){0.0f, 0.0f, 1.0f, 14.0f};
    return aron_dw_hit_test_pos(b->dw, role, utf8, max_w, wrap, utf8_byte_pos);
}

static AronImage *aron__bk_decode_wic_bitmap(AronBackend *b, IWICBitmapDecoder *dec) {
    if (!b || !dec || !b->wic) return NULL;
    IWICBitmapFrameDecode *frame = NULL;
    IWICFormatConverter *conv = NULL;
    UINT w = 0, h = 0;

    if (FAILED(IWICBitmapDecoder_GetFrame(dec, 0, &frame)) || !frame) {
        return NULL;
    }
    if (FAILED(IWICBitmapFrameDecode_GetSize(frame, &w, &h)) || w == 0u || h == 0u ||
        w > 16384u || h > 16384u) {
        IWICBitmapFrameDecode_Release(frame);
        return NULL;
    }
    if (FAILED(IWICImagingFactory_CreateFormatConverter(b->wic, &conv)) || !conv) {
        IWICBitmapFrameDecode_Release(frame);
        return NULL;
    }
    HRESULT hr = IWICFormatConverter_Initialize(
        conv, (IWICBitmapSource *)frame, &GUID_WICPixelFormat32bppPBGRA,
        WICBitmapDitherTypeNone, NULL, 0.0, WICBitmapPaletteTypeCustom);
    IWICBitmapFrameDecode_Release(frame);
    if (FAILED(hr)) {
        IWICFormatConverter_Release(conv);
        return NULL;
    }

    size_t stride = (size_t)w * 4u;
    size_t total = stride * (size_t)h;
    uint8_t *buf = (uint8_t *)malloc(total);
    if (!buf) {
        IWICFormatConverter_Release(conv);
        return NULL;
    }
    hr = IWICFormatConverter_CopyPixels(conv, NULL, (UINT)stride, (UINT)total, buf);
    IWICFormatConverter_Release(conv);
    if (FAILED(hr)) {
        free(buf);
        return NULL;
    }

    AronImage *img = (AronImage *)calloc(1u, sizeof(AronImage));
    struct AronImageNode *node = (struct AronImageNode *)calloc(1u, sizeof(struct AronImageNode));
    if (!img || !node) {
        free(buf);
        free(img);
        free(node);
        return NULL;
    }
    img->width = (int)w;
    img->height = (int)h;
    img->pbgra = buf;
    img->gpu_handle = aron_d2d_create_bitmap(b->d2d, buf, (int)w, (int)h);

    node->img = img;
    node->next = b->images;
    b->images = node;
    return img;
}

static AronImage *aron__bk_load_image_file(AronBackend *b, const char *path_utf8,
                                           int *out_w, int *out_h) {
    if (out_w) *out_w = 0;
    if (out_h) *out_h = 0;
    if (!b || !path_utf8 || !aron__bk_ensure_wic(b)) return NULL;

    wchar_t *wp = aron__bk_utf8_to_wide(path_utf8);
    if (!wp) return NULL;
    IWICBitmapDecoder *dec = NULL;
    HRESULT hr = IWICImagingFactory_CreateDecoderFromFilename(
        b->wic, wp, NULL, GENERIC_READ, WICDecodeMetadataCacheOnLoad, &dec);
    free(wp);
    if (FAILED(hr) || !dec) return NULL;

    AronImage *img = aron__bk_decode_wic_bitmap(b, dec);
    IWICBitmapDecoder_Release(dec);
    if (img) {
        if (out_w) *out_w = img->width;
        if (out_h) *out_h = img->height;
    }
    return img;
}

static AronImage *aron__bk_load_image_mem(AronBackend *b, const void *bytes, size_t len,
                                          int *out_w, int *out_h) {
    if (out_w) *out_w = 0;
    if (out_h) *out_h = 0;
    if (!b || !bytes || len == 0u || len > 0x7FFFFFFFu || !aron__bk_ensure_wic(b)) return NULL;

    IWICStream *stream = NULL;
    if (FAILED(IWICImagingFactory_CreateStream(b->wic, &stream)) || !stream) return NULL;
    if (FAILED(IWICStream_InitializeFromMemory(stream, (WICInProcPointer)bytes, (DWORD)len))) {
        IWICStream_Release(stream);
        return NULL;
    }
    IWICBitmapDecoder *dec = NULL;
    HRESULT hr = IWICImagingFactory_CreateDecoderFromStream(
        b->wic, (IStream *)stream, NULL, WICDecodeMetadataCacheOnLoad, &dec);
    IWICStream_Release(stream);
    if (FAILED(hr) || !dec) return NULL;

    AronImage *img = aron__bk_decode_wic_bitmap(b, dec);
    IWICBitmapDecoder_Release(dec);
    if (img) {
        if (out_w) *out_w = img->width;
        if (out_h) *out_h = img->height;
    }
    return img;
}

static void aron__bk_destroy_image(AronBackend *b, AronImage *img) {
    if (!b || !img) return;
    struct AronImageNode **pp = &b->images;
    while (*pp) {
        if ((*pp)->img == img) {
            struct AronImageNode *victim = *pp;
            *pp = victim->next;
            free(victim);
            break;
        }
        pp = &(*pp)->next;
    }
    if (img->gpu_handle) {
        aron_d2d_release_bitmap(img->gpu_handle);
        img->gpu_handle = NULL;
    }
    free(img->pbgra);
    free(img);
}

static bool aron__bk_sync_staging(AronBackend *b) {
    if (!b || !b->is_headless || !b->d3d_ctx || !b->headless_tex || !b->staging_tex) {
        return false;
    }
    if (b->staging_dirty) {
        ID3D11DeviceContext_CopyResource(
            b->d3d_ctx, (ID3D11Resource *)b->staging_tex, (ID3D11Resource *)b->headless_tex);
        b->staging_dirty = false;
    }
    return true;
}

static AronColor aron__unpremul_bgra(uint8_t b, uint8_t g, uint8_t r, uint8_t a) {
    if (a == 0u) return aron_rgba(0u, 0u, 0u, 0u);
    if (a == 255u) return aron_rgba(r, g, b, 255u);
    uint32_t ur = ((uint32_t)r * 255u + (uint32_t)(a / 2u)) / (uint32_t)a;
    uint32_t ug = ((uint32_t)g * 255u + (uint32_t)(a / 2u)) / (uint32_t)a;
    uint32_t ub = ((uint32_t)b * 255u + (uint32_t)(a / 2u)) / (uint32_t)a;
    return aron_rgba((uint8_t)(ur > 255u ? 255u : ur),
                     (uint8_t)(ug > 255u ? 255u : ug),
                     (uint8_t)(ub > 255u ? 255u : ub), a);
}

static AronColor aron__bk_sample_pixel(AronBackend *b, int px, int py) {
    if (!aron__bk_sync_staging(b) || px < 0 || py < 0 || px >= b->width || py >= b->height) {
        return aron_rgba(0u, 0u, 0u, 0u);
    }
    D3D11_MAPPED_SUBRESOURCE mapped;
    memset(&mapped, 0, sizeof(mapped));
    HRESULT hr = ID3D11DeviceContext_Map(
        b->d3d_ctx, (ID3D11Resource *)b->staging_tex, 0, D3D11_MAP_READ, 0, &mapped);
    if (FAILED(hr) || !mapped.pData) {
        return aron_rgba(0u, 0u, 0u, 0u);
    }
    const uint8_t *row = (const uint8_t *)mapped.pData + (size_t)py * (size_t)mapped.RowPitch;
    const uint8_t *p = row + (size_t)px * 4u;
    AronColor out = aron__unpremul_bgra(p[0], p[1], p[2], p[3]);
    ID3D11DeviceContext_Unmap(b->d3d_ctx, (ID3D11Resource *)b->staging_tex, 0);
    return out;
}

static bool aron__bk_save_png(AronBackend *b, const char *path_utf8) {
    if (!path_utf8 || !aron__bk_sync_staging(b) || !aron__bk_ensure_wic(b)) {
        return false;
    }

    D3D11_MAPPED_SUBRESOURCE mapped;
    memset(&mapped, 0, sizeof(mapped));
    HRESULT hr = ID3D11DeviceContext_Map(
        b->d3d_ctx, (ID3D11Resource *)b->staging_tex, 0, D3D11_MAP_READ, 0, &mapped);
    if (FAILED(hr) || !mapped.pData) return false;

    size_t row_bytes = (size_t)b->width * 4u;
    uint8_t *bgra = (uint8_t *)malloc(row_bytes * (size_t)b->height);
    if (!bgra) {
        ID3D11DeviceContext_Unmap(b->d3d_ctx, (ID3D11Resource *)b->staging_tex, 0);
        return false;
    }

    for (int y = 0; y < b->height; ++y) {
        const uint8_t *src = (const uint8_t *)mapped.pData + (size_t)y * (size_t)mapped.RowPitch;
        uint8_t *dst = bgra + (size_t)y * row_bytes;
        for (int x = 0; x < b->width; ++x) {
            AronColor c = aron__unpremul_bgra(src[0], src[1], src[2], src[3]);
            dst[0] = c.b;
            dst[1] = c.g;
            dst[2] = c.r;
            dst[3] = c.a;
            src += 4;
            dst += 4;
        }
    }
    ID3D11DeviceContext_Unmap(b->d3d_ctx, (ID3D11Resource *)b->staging_tex, 0);

    wchar_t *wp = aron__bk_utf8_to_wide(path_utf8);
    if (!wp) {
        free(bgra);
        return false;
    }

    bool ok = false;
    IWICStream *stream = NULL;
    IWICBitmapEncoder *enc = NULL;
    IWICBitmapFrameEncode *frame = NULL;
    WICPixelFormatGUID pf = GUID_WICPixelFormat32bppBGRA;

    if (SUCCEEDED(IWICImagingFactory_CreateStream(b->wic, &stream)) && stream &&
        SUCCEEDED(IWICStream_InitializeFromFilename(stream, wp, GENERIC_WRITE)) &&
        SUCCEEDED(IWICImagingFactory_CreateEncoder(b->wic, &GUID_ContainerFormatPng, NULL, &enc)) && enc &&
        SUCCEEDED(IWICBitmapEncoder_Initialize(enc, (IStream *)stream, WICBitmapEncoderNoCache)) &&
        SUCCEEDED(IWICBitmapEncoder_CreateNewFrame(enc, &frame, NULL)) && frame &&
        SUCCEEDED(IWICBitmapFrameEncode_Initialize(frame, NULL)) &&
        SUCCEEDED(IWICBitmapFrameEncode_SetSize(frame, (UINT)b->width, (UINT)b->height)) &&
        SUCCEEDED(IWICBitmapFrameEncode_SetPixelFormat(frame, &pf)) &&
        SUCCEEDED(IWICBitmapFrameEncode_WritePixels(frame, (UINT)b->height, (UINT)row_bytes,
                                                    (UINT)(row_bytes * (size_t)b->height), bgra)) &&
        SUCCEEDED(IWICBitmapFrameEncode_Commit(frame)) &&
        SUCCEEDED(IWICBitmapEncoder_Commit(enc))) {
        ok = true;
    }

    if (frame) IWICBitmapFrameEncode_Release(frame);
    if (enc) IWICBitmapEncoder_Release(enc);
    if (stream) IWICStream_Release(stream);
    free(wp);
    free(bgra);
    return ok;
}

static const AronBackendOps ARON_BACKEND_WIN32_OPS = {
    .create_window_target = aron__bk_create_window_target,
    .create_headless_target = aron__bk_create_headless_target,
    .destroy = aron__bk_destroy,
    .resize = aron__bk_resize,
    .set_backdrop = aron__bk_set_backdrop,
    .reset_device = aron__bk_reset_device,
    .begin_frame = aron__bk_begin_frame,
    .submit_cmds = aron__bk_submit_cmds,
    .end_frame = aron__bk_end_frame,
    .measure_text = aron__bk_measure_text,
    .hit_test_text_point = aron__bk_hit_test_text_point,
    .hit_test_text_pos = aron__bk_hit_test_text_pos,
    .load_image_file = aron__bk_load_image_file,
    .load_image_mem = aron__bk_load_image_mem,
    .destroy_image = aron__bk_destroy_image,
    .save_png = aron__bk_save_png,
    .sample_pixel = aron__bk_sample_pixel
};

const AronBackendOps *aron_backend_win32_ops(void) {
    return &ARON_BACKEND_WIN32_OPS;
}
