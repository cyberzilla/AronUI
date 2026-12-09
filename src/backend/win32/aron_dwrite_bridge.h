#ifndef ARONUI_BACKEND_WIN32_DWRITE_BRIDGE_H
#define ARONUI_BACKEND_WIN32_DWRITE_BRIDGE_H

#include "aronui/aron_theme.h"
#include "aronui/aron_types.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct AronDwCtx AronDwCtx;
typedef struct AronD2dCtx AronD2dCtx;
typedef struct AronCmd AronCmd;

AronDwCtx *aron_dw_create(void);
void aron_dw_destroy(AronDwCtx *dw);
void aron_dw_clear_cache(AronDwCtx *dw);

AronVec2 aron_dw_measure_text(AronDwCtx *dw, AronFontRole role, const char *utf8,
                              float max_w, bool wrap);
void aron_dw_draw_text(AronDwCtx *dw, void *d2d1_dc_void, AronFontRole role,
                       const char *utf8, AronRect bounds, AronColor color,
                       int align, bool wrap);
bool aron_dw_draw_icon(AronDwCtx *dw, void *d2d1_dc_void, int icon_id,
                       AronRect bounds, AronColor color);
size_t aron_dw_hit_test_point(AronDwCtx *dw, AronFontRole role, const char *utf8,
                              float max_w, bool wrap, float px, float py);
AronRect aron_dw_hit_test_pos(AronDwCtx *dw, AronFontRole role, const char *utf8,
                              float max_w, bool wrap, size_t utf8_byte_pos);

/* Internal Direct2D 1.1 bridge (confined to aron_dwrite_bridge.cpp) */
AronD2dCtx *aron_d2d_create(void *dxgi_device_void);
void aron_d2d_destroy(AronD2dCtx *d2d);
bool aron_d2d_set_target_surface(AronD2dCtx *d2d, void *dxgi_surface_void,
                                 uint32_t dpi, bool premultiplied, bool cleartype);
void aron_d2d_release_target(AronD2dCtx *d2d);
bool aron_d2d_begin_draw(AronD2dCtx *d2d, AronColor clear_color, bool transparent_clear);
bool aron_d2d_submit_cmds(AronD2dCtx *d2d, AronDwCtx *dw, const AronCmd *cmds, size_t count);
bool aron_d2d_end_draw(AronD2dCtx *d2d, bool *out_device_lost);

void *aron_d2d_create_bitmap(AronD2dCtx *d2d, const uint8_t *pbgra, int w, int h);
void aron_d2d_release_bitmap(void *d2d_bmp_void);

/* Internal DirectComposition bridge (dcomp.h uses C++ COM syntax in SDK 10.0.26100.0) */
typedef struct AronDcompCtx AronDcompCtx;
AronDcompCtx *aron_dcomp_bind(void *dxgi_device_void, void *hwnd_void, void *swap_chain_void);
void aron_dcomp_destroy(AronDcompCtx *dc);

#ifdef __cplusplus
}
#endif

#endif /* ARONUI_BACKEND_WIN32_DWRITE_BRIDGE_H */
