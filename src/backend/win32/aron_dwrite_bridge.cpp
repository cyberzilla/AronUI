#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif

#ifdef CINTERFACE
#undef CINTERFACE
#endif
#ifdef COBJMACROS
#undef COBJMACROS
#endif
#ifdef D2D_USE_C_DEFINITIONS
#undef D2D_USE_C_DEFINITIONS
#endif

#include "backend/win32/aron_dwrite_bridge.h"
#include "core/aron_internal.h"

#include <windows.h>
#include <d2d1_1.h>
#include <dcomp.h>
#include <dwrite.h>
#include <dxgi1_2.h>

#include <math.h>
#include <stdlib.h>
#include <string.h>

enum {
    ARON_DW_CACHE_SLOTS = 128,
    ARON_DW_ICON_CACHE_SLOTS = 32,
    ARON_D2D_MAX_CLIP_STACK = 64
};

struct DwIconEntry {
    int icon_id;
    int q_px;
    float box_sz;
    uint64_t last_use;
    IDWriteTextLayout *layout;
};

struct DwCacheEntry {
    uint64_t hash;
    uint64_t last_use;
    AronFontRole role;
    int align;
    bool wrap;
    float max_w;
    size_t utf8_len;
    char *utf8;
    wchar_t *wide;
    UINT32 wide_len;
    IDWriteTextLayout *layout;
};

struct AronDwCtx {
    IDWriteFactory *factory;
    IDWriteTextFormat *formats[ARON_FONT_COUNT];
    IDWriteTextFormat *icon_fmt;
    DwIconEntry icon_cache[ARON_DW_ICON_CACHE_SLOTS];
    DwCacheEntry cache[ARON_DW_CACHE_SLOTS];
    uint64_t stamp;
};

struct ClipEntry {
    bool is_layer;
};

struct AronD2dCtx {
    ID2D1Factory1 *factory;
    ID2D1Device *device;
    ID2D1DeviceContext *dc;
    ID2D1Bitmap1 *target_bmp;
    ID2D1SolidColorBrush *solid_brush;
    ID2D1StrokeStyle *round_stroke;
    float dpi_scale;
    ClipEntry clips[ARON_D2D_MAX_CLIP_STACK];
    int clip_depth;
    bool in_draw;
};

static inline float d2d_snap_edge(float v, float s) {
    return (s > 0.0f) ? (floorf(v * s + 0.5f) / s) : v;
}

static inline float d2d_snap_center(float v, float s) {
    return (s > 0.0f) ? ((floorf(v * s) + 0.5f) / s) : v;
}

static uint64_t dw_fnv1a(uint64_t seed, const void *data, size_t len) {
    uint64_t h = (seed == 0u) ? 14695981039346656037ULL : seed;
    const unsigned char *p = (const unsigned char *)data;
    for (size_t i = 0u; i < len; ++i) {
        h ^= (uint64_t)p[i];
        h *= 1099511628211ULL;
    }
    return h;
}

static bool dw_has_font_family(IDWriteFontCollection *col, const wchar_t *name) {
    if (!col || !name) return false;
    UINT32 idx = 0;
    BOOL exists = FALSE;
    return SUCCEEDED(col->FindFamilyName(name, &idx, &exists)) && exists != FALSE;
}

static wchar_t *dw_utf8_to_wide_len(const char *utf8, size_t utf8_len, UINT32 *out_wlen) {
    if (out_wlen) *out_wlen = 0;
    if (!utf8 || utf8_len == 0u) {
        wchar_t *empty = (wchar_t *)malloc(sizeof(wchar_t));
        if (empty) empty[0] = L'\0';
        return empty;
    }
    int needed = MultiByteToWideChar(CP_UTF8, 0, utf8, (int)utf8_len, NULL, 0);
    if (needed <= 0) {
        wchar_t *empty = (wchar_t *)malloc(sizeof(wchar_t));
        if (empty) empty[0] = L'\0';
        return empty;
    }
    wchar_t *w = (wchar_t *)malloc((size_t)(needed + 1) * sizeof(wchar_t));
    if (!w) return NULL;
    int written = MultiByteToWideChar(CP_UTF8, 0, utf8, (int)utf8_len, w, needed);
    if (written <= 0) {
        free(w);
        return NULL;
    }
    w[written] = L'\0';
    if (out_wlen) *out_wlen = (UINT32)written;
    return w;
}

static UINT32 dw_utf8_byte_to_utf16_index(const char *s, size_t len, size_t byte_pos) {
    if (!s || len == 0u || byte_pos == 0u) return 0u;
    if (byte_pos > len) byte_pos = len;

    size_t i = 0u;
    UINT32 u16 = 0u;
    while (i < byte_pos) {
        unsigned char c = (unsigned char)s[i];
        size_t adv = 1u;
        uint32_t cp = c;
        if (c < 0x80u) {
            adv = 1u;
            cp = c;
        } else if ((c & 0xE0u) == 0xC0u && i + 1u < len) {
            adv = 2u;
            cp = ((uint32_t)(c & 0x1Fu) << 6) | (uint32_t)(s[i + 1u] & 0x3Fu);
        } else if ((c & 0xF0u) == 0xE0u && i + 2u < len) {
            adv = 3u;
            cp = ((uint32_t)(c & 0x0Fu) << 12) | ((uint32_t)(s[i + 1u] & 0x3Fu) << 6) |
                 (uint32_t)(s[i + 2u] & 0x3Fu);
        } else if ((c & 0xF8u) == 0xF0u && i + 3u < len) {
            adv = 4u;
            cp = ((uint32_t)(c & 0x07u) << 18) | ((uint32_t)(s[i + 1u] & 0x3Fu) << 12) |
                 ((uint32_t)(s[i + 2u] & 0x3Fu) << 6) | (uint32_t)(s[i + 3u] & 0x3Fu);
        }
        if (i + adv > byte_pos) {
            break;
        }
        u16 += (cp >= 0x10000u) ? 2u : 1u;
        i += adv;
    }
    return u16;
}

static size_t dw_utf16_index_to_utf8_byte(const char *s, size_t len, UINT32 target_u16) {
    if (!s || len == 0u || target_u16 == 0u) return 0u;
    size_t i = 0u;
    UINT32 u16 = 0u;
    while (i < len && u16 < target_u16) {
        unsigned char c = (unsigned char)s[i];
        size_t adv = 1u;
        uint32_t cp = c;
        if (c < 0x80u) {
            adv = 1u;
            cp = c;
        } else if ((c & 0xE0u) == 0xC0u && i + 1u < len) {
            adv = 2u;
            cp = ((uint32_t)(c & 0x1Fu) << 6) | (uint32_t)(s[i + 1u] & 0x3Fu);
        } else if ((c & 0xF0u) == 0xE0u && i + 2u < len) {
            adv = 3u;
            cp = ((uint32_t)(c & 0x0Fu) << 12) | ((uint32_t)(s[i + 1u] & 0x3Fu) << 6) |
                 (uint32_t)(s[i + 2u] & 0x3Fu);
        } else if ((c & 0xF8u) == 0xF0u && i + 3u < len) {
            adv = 4u;
            cp = ((uint32_t)(c & 0x07u) << 18) | ((uint32_t)(s[i + 1u] & 0x3Fu) << 12) |
                 ((uint32_t)(s[i + 2u] & 0x3Fu) << 6) | (uint32_t)(s[i + 3u] & 0x3Fu);
        }
        UINT32 units = (cp >= 0x10000u) ? 2u : 1u;
        if (u16 + units > target_u16) {
            i += adv;
            break;
        }
        u16 += units;
        i += adv;
    }
    return i;
}

static void dw_free_entry(DwCacheEntry *e) {
    if (!e) return;
    if (e->layout) {
        e->layout->Release();
        e->layout = NULL;
    }
    free(e->utf8);
    free(e->wide);
    memset(e, 0, sizeof(*e));
}

AronDwCtx *aron_dw_create(void) {
    AronDwCtx *dw = (AronDwCtx *)calloc(1u, sizeof(AronDwCtx));
    if (!dw) return NULL;

    HRESULT hr = DWriteCreateFactory(
        DWRITE_FACTORY_TYPE_SHARED,
        __uuidof(IDWriteFactory),
        (IUnknown **)&dw->factory);
    if (FAILED(hr) || !dw->factory) {
        free(dw);
        return NULL;
    }

    IDWriteFontCollection *sys_fonts = NULL;
    (void)dw->factory->GetSystemFontCollection(&sys_fonts, FALSE);

    const wchar_t *ui_font = dw_has_font_family(sys_fonts, L"Segoe UI Variable")
                                 ? L"Segoe UI Variable"
                                 : L"Segoe UI";
    const wchar_t *mono_font = dw_has_font_family(sys_fonts, L"Cascadia Mono")
                                   ? L"Cascadia Mono"
                                   : L"Consolas";
    const wchar_t *icon_font = NULL;
    if (dw_has_font_family(sys_fonts, L"Segoe Fluent Icons")) {
        icon_font = L"Segoe Fluent Icons";
    } else if (dw_has_font_family(sys_fonts, L"Segoe MDL2 Assets")) {
        icon_font = L"Segoe MDL2 Assets";
    }
    if (sys_fonts) {
        sys_fonts->Release();
    }

    AronTheme preset = aron_theme_preset(false);
    const DWRITE_FONT_WEIGHT weights[ARON_FONT_COUNT] = {
        DWRITE_FONT_WEIGHT_NORMAL,
        DWRITE_FONT_WEIGHT_NORMAL,
        DWRITE_FONT_WEIGHT_SEMI_BOLD,
        DWRITE_FONT_WEIGHT_SEMI_BOLD,
        DWRITE_FONT_WEIGHT_SEMI_BOLD,
        DWRITE_FONT_WEIGHT_NORMAL
    };

    for (int i = 0; i < (int)ARON_FONT_COUNT; ++i) {
        const wchar_t *fam = (i == (int)ARON_FONT_MONO) ? mono_font : ui_font;
        float sz = preset.font_sizes[i] > 0.0f ? preset.font_sizes[i] : 14.0f;
        hr = dw->factory->CreateTextFormat(
            fam, NULL, weights[i], DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
            sz, L"", &dw->formats[i]);
        if (FAILED(hr) || !dw->formats[i]) {
            aron_dw_destroy(dw);
            return NULL;
        }
    }

    if (icon_font != NULL) {
        hr = dw->factory->CreateTextFormat(
            icon_font, NULL, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL,
            DWRITE_FONT_STRETCH_NORMAL, 16.0f, L"", &dw->icon_fmt);
        if (SUCCEEDED(hr) && dw->icon_fmt) {
            dw->icon_fmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
            dw->icon_fmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        }
    }

    return dw;
}

void aron_dw_clear_cache(AronDwCtx *dw) {
    if (!dw) return;
    for (int i = 0; i < ARON_DW_CACHE_SLOTS; ++i) {
        dw_free_entry(&dw->cache[i]);
    }
    for (int i = 0; i < ARON_DW_ICON_CACHE_SLOTS; ++i) {
        if (dw->icon_cache[i].layout) {
            dw->icon_cache[i].layout->Release();
            dw->icon_cache[i].layout = NULL;
        }
        dw->icon_cache[i].icon_id = 0;
        dw->icon_cache[i].q_px = 0;
    }
}

void aron_dw_destroy(AronDwCtx *dw) {
    if (!dw) return;
    aron_dw_clear_cache(dw);
    if (dw->icon_fmt) {
        dw->icon_fmt->Release();
        dw->icon_fmt = NULL;
    }
    for (int i = 0; i < (int)ARON_FONT_COUNT; ++i) {
        if (dw->formats[i]) {
            dw->formats[i]->Release();
            dw->formats[i] = NULL;
        }
    }
    if (dw->factory) {
        dw->factory->Release();
        dw->factory = NULL;
    }
    free(dw);
}

static DwCacheEntry *dw_get_layout(AronDwCtx *dw, AronFontRole role, const char *utf8,
                                   float max_w, bool wrap, int align) {
    if (!dw || !dw->factory) return NULL;
    int r = (int)role;
    if (r < 0 || r >= (int)ARON_FONT_COUNT) r = (int)ARON_FONT_BODY;
    IDWriteTextFormat *fmt = dw->formats[r];
    if (!fmt) return NULL;

    const char *src = utf8 ? utf8 : "";
    size_t len = strlen(src);
    float eff_max_w = ((wrap || align != 0) && isfinite(max_w) && max_w > 0.0f) ? max_w : 1000000.0f;
    int q_w = (int)floorf(eff_max_w * 4.0f + 0.5f);

    uint64_t h = dw_fnv1a(0u, &r, sizeof(r));
    h = dw_fnv1a(h, &align, sizeof(align));
    h = dw_fnv1a(h, &wrap, sizeof(wrap));
    h = dw_fnv1a(h, &q_w, sizeof(q_w));
    h = dw_fnv1a(h, src, len);

    dw->stamp++;
    int empty_idx = -1;
    int lru_idx = 0;
    uint64_t lru_stamp = UINT64_MAX;

    for (int i = 0; i < ARON_DW_CACHE_SLOTS; ++i) {
        DwCacheEntry *e = &dw->cache[i];
        if (!e->layout) {
            if (empty_idx < 0) empty_idx = i;
            continue;
        }
        if (e->hash == h && e->role == (AronFontRole)r && e->align == align &&
            e->wrap == wrap && e->utf8_len == len && fabsf(e->max_w - eff_max_w) < 0.125f &&
            (len == 0u || (e->utf8 && memcmp(e->utf8, src, len) == 0))) {
            e->last_use = dw->stamp;
            return e;
        }
        if (e->last_use < lru_stamp) {
            lru_stamp = e->last_use;
            lru_idx = i;
        }
    }

    int slot = (empty_idx >= 0) ? empty_idx : lru_idx;
    dw_free_entry(&dw->cache[slot]);

    DwCacheEntry *e = &dw->cache[slot];
    e->hash = h;
    e->last_use = dw->stamp;
    e->role = (AronFontRole)r;
    e->align = align;
    e->wrap = wrap;
    e->max_w = eff_max_w;
    e->utf8_len = len;
    e->utf8 = (char *)malloc(len + 1u);
    if (!e->utf8) {
        dw_free_entry(e);
        return NULL;
    }
    if (len > 0u) memcpy(e->utf8, src, len);
    e->utf8[len] = '\0';

    e->wide = dw_utf8_to_wide_len(src, len, &e->wide_len);
    if (!e->wide) {
        dw_free_entry(e);
        return NULL;
    }

    HRESULT hr = dw->factory->CreateTextLayout(
        e->wide, e->wide_len, fmt, eff_max_w, 1000000.0f, &e->layout);
    if (FAILED(hr) || !e->layout) {
        dw_free_entry(e);
        return NULL;
    }

    e->layout->SetWordWrapping(wrap ? DWRITE_WORD_WRAPPING_WRAP : DWRITE_WORD_WRAPPING_NO_WRAP);
    DWRITE_TEXT_ALIGNMENT da = DWRITE_TEXT_ALIGNMENT_LEADING;
    if (align == 1) da = DWRITE_TEXT_ALIGNMENT_CENTER;
    else if (align == 2) da = DWRITE_TEXT_ALIGNMENT_TRAILING;
    e->layout->SetTextAlignment(da);

    return e;
}

AronVec2 aron_dw_measure_text(AronDwCtx *dw, AronFontRole role, const char *utf8,
                              float max_w, bool wrap) {
    DwCacheEntry *e = dw_get_layout(dw, role, utf8, max_w, wrap, 0);
    if (!e || !e->layout) {
        return {0.0f, 0.0f};
    }
    DWRITE_TEXT_METRICS tm;
    memset(&tm, 0, sizeof(tm));
    if (FAILED(e->layout->GetMetrics(&tm))) {
        return {0.0f, 0.0f};
    }
    float w = tm.widthIncludingTrailingWhitespace;
    if (tm.width > w) w = tm.width;
    return {w, tm.height};
}

void aron_dw_draw_text(AronDwCtx *dw, void *d2d1_dc_void, AronFontRole role,
                       const char *utf8, AronRect bounds, AronColor color,
                       int align, bool wrap) {
    if (!dw || !d2d1_dc_void || bounds.w <= 0.0f || bounds.h <= 0.0f) return;
    ID2D1DeviceContext *dc = (ID2D1DeviceContext *)d2d1_dc_void;

    DwCacheEntry *e = dw_get_layout(dw, role, utf8, bounds.w, wrap, align);
    if (!e || !e->layout) return;

    D2D1_COLOR_F cf = {
        (FLOAT)color.r / 255.0f,
        (FLOAT)color.g / 255.0f,
        (FLOAT)color.b / 255.0f,
        (FLOAT)color.a / 255.0f
    };
    ID2D1SolidColorBrush *br = NULL;
    if (FAILED(dc->CreateSolidColorBrush(&cf, NULL, &br)) || !br) {
        return;
    }

    D2D1_RECT_F clip_rc = {bounds.x - 1.5f, bounds.y - 0.5f, bounds.x + bounds.w + 1.5f, bounds.y + bounds.h + 1.0f};
    dc->PushAxisAlignedClip(&clip_rc, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    D2D1_POINT_2F origin = {bounds.x, bounds.y};
    dc->DrawTextLayout(origin, e->layout, br, D2D1_DRAW_TEXT_OPTIONS_ENABLE_COLOR_FONT);
    dc->PopAxisAlignedClip();
    br->Release();
}

static wchar_t dw_map_icon_codepoint(int icon_id) {
    switch (icon_id) {
    case ARON_ICON_HOME:     return 0xE80Fu;
    case ARON_ICON_SLIDERS:  return 0xE9E9u;
    case ARON_ICON_LAYERS:   return 0xE81Eu;
    case ARON_ICON_SUN:      return 0xE706u;
    case ARON_ICON_MOON:     return 0xE708u;
    case ARON_ICON_PALETTE:  return 0xE790u;
    case ARON_ICON_COPY:     return 0xE8C8u;
    case ARON_ICON_FOLDER:   return 0xE8B7u;
    case ARON_ICON_SPARKLES: return 0xE734u;
    case ARON_ICON_INFO:     return 0xE946u;
    case ARON_ICON_CHECK:    return 0xE73Eu;
    case ARON_ICON_WARN:     return 0xE7BAu;
    case ARON_ICON_ERROR:    return 0xEA39u;
    case ARON_ICON_CLOSE:    return 0xE8BBu;
    case ARON__ICON_CHEV_DOWN: return 0xE70Du;
    case ARON__ICON_CHEV_UP:   return 0xE70Eu;
    case ARON__ICON_CAP_MIN:   return 0xE921u;
    case ARON__ICON_CAP_MAX:   return 0xE922u;
    case ARON__ICON_CAP_REST:  return 0xE923u;
    default:                 return 0;
    }
}

bool aron_dw_draw_icon(AronDwCtx *dw, void *d2d1_dc_void, int icon_id,
                       AronRect bounds, AronColor color) {
    if (!dw || !dw->factory || !dw->icon_fmt || !d2d1_dc_void ||
        bounds.w <= 0.0f || bounds.h <= 0.0f || color.a == 0u) {
        return false;
    }
    wchar_t glyph = dw_map_icon_codepoint(icon_id);
    if (glyph == 0) {
        return false;
    }

    float min_dim = (bounds.w < bounds.h) ? bounds.w : bounds.h;
    float px = min_dim;
    if (icon_id == ARON__ICON_CAP_MIN || icon_id == ARON__ICON_CAP_MAX ||
        icon_id == ARON__ICON_CAP_REST) {
        px = 10.0f;
    } else if (icon_id == ARON_ICON_CLOSE) {
        px = (min_dim >= 20.0f) ? 10.0f : (min_dim * 0.68f);
    } else if (icon_id == ARON__ICON_CHEV_DOWN || icon_id == ARON__ICON_CHEV_UP) {
        px = (min_dim >= 12.0f) ? 10.0f : min_dim * 0.7f;
    } else if (px < 8.0f) {
        px = 8.0f;
    }

    int q_px = (int)floorf(px * 4.0f + 0.5f);
    dw->stamp++;

    DwIconEntry *hit = NULL;
    int empty_idx = -1;
    int lru_idx = 0;
    uint64_t lru_stamp = UINT64_MAX;

    for (int i = 0; i < ARON_DW_ICON_CACHE_SLOTS; ++i) {
        DwIconEntry *e = &dw->icon_cache[i];
        if (!e->layout) {
            if (empty_idx < 0) empty_idx = i;
            continue;
        }
        if (e->icon_id == icon_id && e->q_px == q_px) {
            e->last_use = dw->stamp;
            hit = e;
            break;
        }
        if (e->last_use < lru_stamp) {
            lru_stamp = e->last_use;
            lru_idx = i;
        }
    }

    if (!hit) {
        int slot = (empty_idx >= 0) ? empty_idx : lru_idx;
        hit = &dw->icon_cache[slot];
        if (hit->layout) {
            hit->layout->Release();
            hit->layout = NULL;
        }
        float box_sz = ceilf(px) + 16.0f;
        if (box_sz < 28.0f) box_sz = 28.0f;
        wchar_t str[2] = {glyph, L'\0'};
        IDWriteTextLayout *layout = NULL;
        HRESULT hr = dw->factory->CreateTextLayout(str, 1, dw->icon_fmt, box_sz, box_sz, &layout);
        if (FAILED(hr) || !layout) {
            return false;
        }
        DWRITE_TEXT_RANGE tr = {0, 1};
        layout->SetFontSize((FLOAT)q_px * 0.25f, tr);
        hit->icon_id = icon_id;
        hit->q_px = q_px;
        hit->box_sz = box_sz;
        hit->last_use = dw->stamp;
        hit->layout = layout;
    }

    ID2D1DeviceContext *dc = (ID2D1DeviceContext *)d2d1_dc_void;
    D2D1_COLOR_F cf = {
        (FLOAT)color.r / 255.0f,
        (FLOAT)color.g / 255.0f,
        (FLOAT)color.b / 255.0f,
        (FLOAT)color.a / 255.0f
    };
    ID2D1SolidColorBrush *br = NULL;
    if (FAILED(dc->CreateSolidColorBrush(&cf, NULL, &br)) || !br) {
        return false;
    }

    float cx = bounds.x + bounds.w * 0.5f;
    float cy = bounds.y + bounds.h * 0.5f;
    D2D1_POINT_2F origin = {cx - hit->box_sz * 0.5f, cy - hit->box_sz * 0.5f};
    dc->DrawTextLayout(origin, hit->layout, br, D2D1_DRAW_TEXT_OPTIONS_ENABLE_COLOR_FONT);
    br->Release();
    return true;
}

size_t aron_dw_hit_test_point(AronDwCtx *dw, AronFontRole role, const char *utf8,
                              float max_w, bool wrap, float px, float py) {
    DwCacheEntry *e = dw_get_layout(dw, role, utf8, max_w, wrap, 0);
    if (!e || !e->layout || e->utf8_len == 0u) return 0u;

    BOOL is_trailing = FALSE;
    BOOL is_inside = FALSE;
    DWRITE_HIT_TEST_METRICS htm;
    memset(&htm, 0, sizeof(htm));
    if (FAILED(e->layout->HitTestPoint(px, py, &is_trailing, &is_inside, &htm))) {
        return 0u;
    }
    UINT32 u16_pos = htm.textPosition;
    if (is_trailing && u16_pos < e->wide_len) {
        wchar_t wc = e->wide[u16_pos];
        if (wc >= 0xD800u && wc <= 0xDBFFu && u16_pos + 1u < e->wide_len) {
            u16_pos += 2u;
        } else {
            u16_pos += 1u;
        }
    }
    return dw_utf16_index_to_utf8_byte(e->utf8, e->utf8_len, u16_pos);
}

AronRect aron_dw_hit_test_pos(AronDwCtx *dw, AronFontRole role, const char *utf8,
                              float max_w, bool wrap, size_t utf8_byte_pos) {
    DwCacheEntry *e = dw_get_layout(dw, role, utf8, max_w, wrap, 0);
    if (!e || !e->layout) {
        return {0.0f, 0.0f, 1.0f, 14.0f};
    }
    UINT32 u16_pos = dw_utf8_byte_to_utf16_index(e->utf8, e->utf8_len, utf8_byte_pos);
    FLOAT cx = 0.0f, cy = 0.0f;
    DWRITE_HIT_TEST_METRICS htm;
    memset(&htm, 0, sizeof(htm));
    if (FAILED(e->layout->HitTestTextPosition(u16_pos, FALSE, &cx, &cy, &htm))) {
        return {0.0f, 0.0f, 1.0f, 14.0f};
    }
    float h = htm.height > 0.0f ? htm.height : 14.0f;
    return {cx, cy, 1.0f, h};
}

/* ---- Direct2D 1.1 Internal Bridge ---- */

static D2D1_COLOR_F d2d_color(AronColor c) {
    return {(FLOAT)c.r / 255.0f, (FLOAT)c.g / 255.0f, (FLOAT)c.b / 255.0f, (FLOAT)c.a / 255.0f};
}

static ID2D1PathGeometry *d2d_build_var_round_rect(ID2D1Factory1 *factory, AronRect b,
                                                   const float r[4]) {
    if (!factory || b.w <= 0.0f || b.h <= 0.0f) return NULL;
    float max_r = (b.w < b.h ? b.w : b.h) * 0.5f;
    float tl = r[0] > max_r ? max_r : (r[0] < 0.0f ? 0.0f : r[0]);
    float tr = r[1] > max_r ? max_r : (r[1] < 0.0f ? 0.0f : r[1]);
    float br = r[2] > max_r ? max_r : (r[2] < 0.0f ? 0.0f : r[2]);
    float bl = r[3] > max_r ? max_r : (r[3] < 0.0f ? 0.0f : r[3]);

    ID2D1PathGeometry *pg = NULL;
    if (FAILED(factory->CreatePathGeometry(&pg)) || !pg) return NULL;

    ID2D1GeometrySink *sink = NULL;
    if (FAILED(pg->Open(&sink)) || !sink) {
        pg->Release();
        return NULL;
    }

    float x0 = b.x, y0 = b.y, x1 = b.x + b.w, y1 = b.y + b.h;
    sink->BeginFigure({x0 + tl, y0}, D2D1_FIGURE_BEGIN_FILLED);
    sink->AddLine({x1 - tr, y0});
    if (tr > 0.0f) {
        sink->AddArc({{x1, y0 + tr}, {tr, tr}, 0.0f, D2D1_SWEEP_DIRECTION_CLOCKWISE, D2D1_ARC_SIZE_SMALL});
    }
    sink->AddLine({x1, y1 - br});
    if (br > 0.0f) {
        sink->AddArc({{x1 - br, y1}, {br, br}, 0.0f, D2D1_SWEEP_DIRECTION_CLOCKWISE, D2D1_ARC_SIZE_SMALL});
    }
    sink->AddLine({x0 + bl, y1});
    if (bl > 0.0f) {
        sink->AddArc({{x0, y1 - bl}, {bl, bl}, 0.0f, D2D1_SWEEP_DIRECTION_CLOCKWISE, D2D1_ARC_SIZE_SMALL});
    }
    sink->AddLine({x0, y0 + tl});
    if (tl > 0.0f) {
        sink->AddArc({{x0 + tl, y0}, {tl, tl}, 0.0f, D2D1_SWEEP_DIRECTION_CLOCKWISE, D2D1_ARC_SIZE_SMALL});
    }
    sink->EndFigure(D2D1_FIGURE_END_CLOSED);
    (void)sink->Close();
    sink->Release();
    return pg;
}

AronD2dCtx *aron_d2d_create(void *dxgi_device_void) {
    if (!dxgi_device_void) return NULL;
    IDXGIDevice *dxgi_dev = (IDXGIDevice *)dxgi_device_void;

    AronD2dCtx *ctx = (AronD2dCtx *)calloc(1u, sizeof(AronD2dCtx));
    if (!ctx) return NULL;

    D2D1_FACTORY_OPTIONS fopts;
    fopts.debugLevel = D2D1_DEBUG_LEVEL_NONE;
    HRESULT hr = D2D1CreateFactory(
        D2D1_FACTORY_TYPE_SINGLE_THREADED,
        __uuidof(ID2D1Factory1),
        &fopts,
        (void **)&ctx->factory);
    if (FAILED(hr) || !ctx->factory) {
        aron_d2d_destroy(ctx);
        return NULL;
    }

    hr = ctx->factory->CreateDevice(dxgi_dev, &ctx->device);
    if (FAILED(hr) || !ctx->device) {
        aron_d2d_destroy(ctx);
        return NULL;
    }

    hr = ctx->device->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &ctx->dc);
    if (FAILED(hr) || !ctx->dc) {
        aron_d2d_destroy(ctx);
        return NULL;
    }

    D2D1_COLOR_F white = {1.0f, 1.0f, 1.0f, 1.0f};
    (void)ctx->dc->CreateSolidColorBrush(&white, NULL, &ctx->solid_brush);
    D2D1_STROKE_STYLE_PROPERTIES sp = D2D1::StrokeStyleProperties(
        D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_LINE_JOIN_ROUND);
    (void)ctx->factory->CreateStrokeStyle(&sp, NULL, 0, &ctx->round_stroke);
    return ctx;
}

void aron_d2d_release_target(AronD2dCtx *d2d) {
    if (!d2d) return;
    if (d2d->dc) {
        d2d->dc->SetTarget(NULL);
    }
    if (d2d->target_bmp) {
        d2d->target_bmp->Release();
        d2d->target_bmp = NULL;
    }
}

void aron_d2d_destroy(AronD2dCtx *d2d) {
    if (!d2d) return;
    aron_d2d_release_target(d2d);
    if (d2d->solid_brush) {
        d2d->solid_brush->Release();
        d2d->solid_brush = NULL;
    }
    if (d2d->round_stroke) {
        d2d->round_stroke->Release();
        d2d->round_stroke = NULL;
    }
    if (d2d->dc) {
        d2d->dc->Release();
        d2d->dc = NULL;
    }
    if (d2d->device) {
        d2d->device->Release();
        d2d->device = NULL;
    }
    if (d2d->factory) {
        d2d->factory->Release();
        d2d->factory = NULL;
    }
    free(d2d);
}

bool aron_d2d_set_target_surface(AronD2dCtx *d2d, void *dxgi_surface_void,
                                 uint32_t dpi, bool premultiplied, bool cleartype) {
    if (!d2d || !d2d->dc || !dxgi_surface_void) return false;
    aron_d2d_release_target(d2d);

    IDXGISurface *surf = (IDXGISurface *)dxgi_surface_void;
    D2D1_BITMAP_PROPERTIES1 bp;
    memset(&bp, 0, sizeof(bp));
    bp.pixelFormat.format = DXGI_FORMAT_B8G8R8A8_UNORM;
    bp.pixelFormat.alphaMode = premultiplied ? D2D1_ALPHA_MODE_PREMULTIPLIED : D2D1_ALPHA_MODE_IGNORE;
    bp.dpiX = (FLOAT)(dpi ? dpi : 96u);
    bp.dpiY = (FLOAT)(dpi ? dpi : 96u);
    bp.bitmapOptions = D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW;

    HRESULT hr = d2d->dc->CreateBitmapFromDxgiSurface(surf, &bp, &d2d->target_bmp);
    if (FAILED(hr) || !d2d->target_bmp) {
        return false;
    }
    d2d->dpi_scale = bp.dpiX / 96.0f;
    d2d->dc->SetTarget(d2d->target_bmp);
    d2d->dc->SetDpi(bp.dpiX, bp.dpiY);
    d2d->dc->SetUnitMode(D2D1_UNIT_MODE_DIPS);
    d2d->dc->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    d2d->dc->SetTextAntialiasMode(
        (cleartype && !premultiplied) ? D2D1_TEXT_ANTIALIAS_MODE_CLEARTYPE : D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
    return true;
}

bool aron_d2d_begin_draw(AronD2dCtx *d2d, AronColor clear_color, bool transparent_clear) {
    if (!d2d || !d2d->dc || !d2d->target_bmp) return false;
    d2d->clip_depth = 0;
    d2d->dc->BeginDraw();
    d2d->in_draw = true;
    D2D1_COLOR_F cf = transparent_clear ? D2D1_COLOR_F{0.0f, 0.0f, 0.0f, 0.0f} : d2d_color(clear_color);
    d2d->dc->Clear(&cf);
    return true;
}

static void d2d_draw_rect_cmd(AronD2dCtx *d2d, const AronCmdRect *rc) {
    if (!rc || rc->bounds.w <= 0.0f || rc->bounds.h <= 0.0f) return;
    ID2D1DeviceContext *dc = d2d->dc;
    if (!d2d->solid_brush) return;

    float s = d2d->dpi_scale > 0.0f ? d2d->dpi_scale : 1.0f;
    AronRect sb = {
        d2d_snap_edge(rc->bounds.x, s),
        d2d_snap_edge(rc->bounds.y, s),
        d2d_snap_edge(rc->bounds.x + rc->bounds.w, s) - d2d_snap_edge(rc->bounds.x, s),
        d2d_snap_edge(rc->bounds.y + rc->bounds.h, s) - d2d_snap_edge(rc->bounds.y, s)
    };
    if (sb.w <= 0.0f || sb.h <= 0.0f) return;

    float r[4] = {rc->radii[0], rc->radii[1], rc->radii[2], rc->radii[3]};
    bool any_var = (r[0] > 0.0f || r[1] > 0.0f || r[2] > 0.0f || r[3] > 0.0f);
    if (!any_var) {
        float uni = rc->radius > 0.0f ? rc->radius : 0.0f;
        r[0] = r[1] = r[2] = r[3] = uni;
    }
    float max_r = (sb.w < sb.h ? sb.w : sb.h) * 0.5f;
    for (int i = 0; i < 4; ++i) {
        if (r[i] > max_r) r[i] = max_r;
        if (r[i] < 0.0f) r[i] = 0.0f;
    }
    bool uniform = (fabsf(r[0] - r[1]) < 0.01f && fabsf(r[0] - r[2]) < 0.01f && fabsf(r[0] - r[3]) < 0.01f);
    bool is_circle = uniform &&
                     fabsf(rc->bounds.w - rc->bounds.h) < 0.25f &&
                     rc->bounds.w > 1.0f &&
                     r[0] > 0.5f &&
                     (r[0] >= sb.w * 0.48f || rc->radius >= rc->bounds.w * 0.48f);

    /* Proportional soft ambient elevation shadow */
    if (rc->shadow_size > 0.5f && rc->shadow_color.a > 0u) {
        const int rings = 3;
        float base_a = (FLOAT)rc->shadow_color.a / 255.0f;
        for (int i = rings; i >= 1; --i) {
            float t = (float)i / (float)rings;
            float exp_px = rc->shadow_size * t * 0.65f;
            float y_off = 0.8f + exp_px * 0.45f;
            float alpha = base_a * (1.0f - t * 0.72f) * 0.20f;
            D2D1_COLOR_F sc = {
                (FLOAT)rc->shadow_color.r / 255.0f,
                (FLOAT)rc->shadow_color.g / 255.0f,
                (FLOAT)rc->shadow_color.b / 255.0f,
                alpha
            };
            d2d->solid_brush->SetColor(&sc);
            D2D1_ROUNDED_RECT sr = {
                {sb.x - exp_px * 0.45f, sb.y - exp_px * 0.15f + y_off,
                 sb.x + sb.w + exp_px * 0.45f, sb.y + sb.h + exp_px * 0.55f + y_off},
                r[0] + exp_px * 0.35f, r[0] + exp_px * 0.35f
            };
            dc->FillRoundedRectangle(&sr, d2d->solid_brush);
        }
    }

    ID2D1Brush *fill_brush = NULL;
    ID2D1LinearGradientBrush *grad_brush = NULL;
    if (rc->has_gradient && (rc->color.a > 0u || rc->color2.a > 0u)) {
        D2D1_GRADIENT_STOP stops[2] = {
            {0.0f, d2d_color(rc->color)},
            {1.0f, d2d_color(rc->color2)}
        };
        ID2D1GradientStopCollection *stop_col = NULL;
        if (SUCCEEDED(dc->CreateGradientStopCollection(stops, 2, D2D1_GAMMA_2_2, D2D1_EXTEND_MODE_CLAMP, &stop_col)) && stop_col) {
            D2D1_LINEAR_GRADIENT_BRUSH_PROPERTIES lbp = {
                {sb.x, sb.y},
                {sb.x, sb.y + sb.h}
            };
            if (SUCCEEDED(dc->CreateLinearGradientBrush(&lbp, NULL, stop_col, &grad_brush)) && grad_brush) {
                fill_brush = grad_brush;
            }
            stop_col->Release();
        }
    } else if (rc->color.a > 0u) {
        d2d->solid_brush->SetColor(d2d_color(rc->color));
        fill_brush = d2d->solid_brush;
    }

    if (is_circle) {
        float cx = rc->bounds.x + rc->bounds.w * 0.5f;
        float cy = rc->bounds.y + rc->bounds.h * 0.5f;
        float rad = (rc->bounds.w + rc->bounds.h) * 0.25f;
        if (fill_brush) {
            D2D1_ELLIPSE el = D2D1::Ellipse({cx, cy}, rad, rad);
            dc->FillEllipse(&el, fill_brush);
        }
        if (rc->border_width > 0.0f && rc->border_color.a > 0u) {
            float half = rc->border_width * 0.5f;
            float bw_px = rc->border_width * s;
            float inset = (bw_px <= 1.5f) ? (0.5f / s) : half;
            float er = (rad > inset) ? (rad - inset) : 0.0f;
            D2D1_ELLIPSE bel = D2D1::Ellipse({cx, cy}, er, er);
            d2d->solid_brush->SetColor(d2d_color(rc->border_color));
            dc->DrawEllipse(&bel, d2d->solid_brush, rc->border_width, NULL);
        }
    } else if (uniform) {
        D2D1_ROUNDED_RECT rr = {
            {sb.x, sb.y, sb.x + sb.w, sb.y + sb.h},
            r[0], r[0]
        };
        if (fill_brush) {
            if (r[0] < 0.05f) {
                dc->FillRectangle(&rr.rect, fill_brush);
            } else {
                dc->FillRoundedRectangle(&rr, fill_brush);
            }
        }
        if (rc->border_width > 0.0f && rc->border_color.a > 0u) {
            float half = rc->border_width * 0.5f;
            float bw_px = rc->border_width * s;
            float inset = (bw_px <= 1.5f) ? (0.5f / s) : half;
            D2D1_ROUNDED_RECT brr = {
                {sb.x + inset, sb.y + inset,
                 sb.x + sb.w - inset, sb.y + sb.h - inset},
                r[0] > inset ? r[0] - inset : 0.0f,
                r[0] > inset ? r[0] - inset : 0.0f
            };
            d2d->solid_brush->SetColor(d2d_color(rc->border_color));
            if (r[0] < 0.05f) {
                dc->DrawRectangle(&brr.rect, d2d->solid_brush, rc->border_width, NULL);
            } else {
                dc->DrawRoundedRectangle(&brr, d2d->solid_brush, rc->border_width, NULL);
            }
        }
    } else {
        ID2D1PathGeometry *pg = d2d_build_var_round_rect(d2d->factory, sb, r);
        if (pg) {
            if (fill_brush) {
                dc->FillGeometry(pg, fill_brush, NULL);
            }
            if (rc->border_width > 0.0f && rc->border_color.a > 0u) {
                d2d->solid_brush->SetColor(d2d_color(rc->border_color));
                dc->DrawGeometry(pg, d2d->solid_brush, rc->border_width, NULL);
            }
            pg->Release();
        }
    }

    if (grad_brush) {
        grad_brush->Release();
    }
}

bool aron_d2d_submit_cmds(AronD2dCtx *d2d, AronDwCtx *dw, const AronCmd *cmds, size_t count) {
    if (!d2d || !d2d->dc || !d2d->in_draw) return false;
    if (count > 0u && !cmds) return false;

    for (size_t i = 0u; i < count; ++i) {
        const AronCmd *cmd = &cmds[i];
        switch (cmd->type) {
        case ARON_CMD_RECT:
            d2d_draw_rect_cmd(d2d, &cmd->data.rect);
            break;
        case ARON_CMD_LINE:
            if (d2d->solid_brush && cmd->data.line.color.a > 0u && cmd->data.line.thickness > 0.0f) {
                float s = d2d->dpi_scale > 0.0f ? d2d->dpi_scale : 1.0f;
                float x1 = cmd->data.line.x1, y1 = cmd->data.line.y1;
                float x2 = cmd->data.line.x2, y2 = cmd->data.line.y2;
                if (fabsf(y1 - y2) < 0.01f) {
                    y1 = y2 = d2d_snap_center(y1, s);
                } else if (fabsf(x1 - x2) < 0.01f) {
                    x1 = x2 = d2d_snap_center(x1, s);
                }
                d2d->solid_brush->SetColor(d2d_color(cmd->data.line.color));
                D2D1_POINT_2F p0 = {x1, y1};
                D2D1_POINT_2F p1 = {x2, y2};
                d2d->dc->DrawLine(p0, p1, d2d->solid_brush, cmd->data.line.thickness, d2d->round_stroke);
            }
            break;
        case ARON_CMD_TEXT:
            if (dw) {
                aron_dw_draw_text(dw, d2d->dc, cmd->data.text.role, cmd->data.text.utf8,
                                  cmd->data.text.bounds, cmd->data.text.color,
                                  cmd->data.text.align, cmd->data.text.wrap);
            }
            break;
        case ARON_CMD_ICON:
            if (dw && aron_dw_draw_icon(dw, d2d->dc, cmd->data.icon.icon_id,
                                        cmd->data.icon.bounds, cmd->data.icon.color)) {
                break;
            }
            if (d2d->solid_brush && cmd->data.icon.color.a > 0u) {
                AronRect ib = cmd->data.icon.bounds;
                float cx = ib.x + ib.w * 0.5f;
                float cy = ib.y + ib.h * 0.5f;
                float r = ((ib.w < ib.h ? ib.w : ib.h) * 0.28f);
                if (r < 2.5f) r = 2.5f;
                d2d->solid_brush->SetColor(d2d_color(cmd->data.icon.color));
                if (cmd->data.icon.icon_id == ARON__ICON_CAP_MIN) {
                    d2d->dc->DrawLine({cx - 5.0f, cy}, {cx + 5.0f, cy}, d2d->solid_brush, 1.0f, NULL);
                } else if (cmd->data.icon.icon_id == ARON__ICON_CAP_MAX) {
                    D2D1_RECT_F mr = {cx - 4.5f, cy - 4.5f, cx + 4.5f, cy + 4.5f};
                    d2d->dc->DrawRectangle(&mr, d2d->solid_brush, 1.0f, NULL);
                } else if (cmd->data.icon.icon_id == ARON_ICON_CLOSE) {
                    d2d->dc->DrawLine({cx - 4.2f, cy - 4.2f}, {cx + 4.2f, cy + 4.2f}, d2d->solid_brush, 1.2f, NULL);
                    d2d->dc->DrawLine({cx - 4.2f, cy + 4.2f}, {cx + 4.2f, cy - 4.2f}, d2d->solid_brush, 1.2f, NULL);
                } else {
                    D2D1_ROUNDED_RECT rr = {{cx - r, cy - r, cx + r, cy + r}, r * 0.5f, r * 0.5f};
                    d2d->dc->DrawRoundedRectangle(&rr, d2d->solid_brush, 1.2f, NULL);
                }
            }
            break;
        case ARON_CMD_CLIP_PUSH:
            if (d2d->clip_depth < ARON_D2D_MAX_CLIP_STACK) {
                AronRect cb = cmd->data.clip.bounds;
                D2D1_RECT_F cr = {cb.x, cb.y, cb.x + cb.w, cb.y + cb.h};
                if (cmd->data.clip.radius > 0.5f && cb.w > 0.0f && cb.h > 0.0f) {
                    float r = cmd->data.clip.radius;
                    float rad[4] = {r, r, r, r};
                    ID2D1PathGeometry *pg = d2d_build_var_round_rect(d2d->factory, cb, rad);
                    if (pg) {
                        D2D1_LAYER_PARAMETERS1 lp = D2D1::LayerParameters1(
                            cr, pg, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE,
                            D2D1::IdentityMatrix(), 1.0f, NULL, D2D1_LAYER_OPTIONS1_NONE);
                        d2d->dc->PushLayer(&lp, NULL);
                        pg->Release();
                        d2d->clips[d2d->clip_depth++].is_layer = true;
                        break;
                    }
                }
                d2d->dc->PushAxisAlignedClip(&cr, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
                d2d->clips[d2d->clip_depth++].is_layer = false;
            }
            break;
        case ARON_CMD_CLIP_POP:
            if (d2d->clip_depth > 0) {
                d2d->clip_depth--;
                if (d2d->clips[d2d->clip_depth].is_layer) {
                    d2d->dc->PopLayer();
                } else {
                    d2d->dc->PopAxisAlignedClip();
                }
            }
            break;
        case ARON_CMD_IMAGE: {
            AronImage *img = cmd->data.image.img;
            AronRect ib = cmd->data.image.bounds;
            if (img && ib.w > 0.0f && ib.h > 0.0f) {
                if (!img->gpu_handle && img->pbgra && img->width > 0 && img->height > 0) {
                    img->gpu_handle = aron_d2d_create_bitmap(d2d, img->pbgra, img->width, img->height);
                }
                if (img->gpu_handle) {
                    ID2D1Bitmap *bmp = (ID2D1Bitmap *)img->gpu_handle;
                    bool pushed_clip = false;
                    D2D1_RECT_F dst = {ib.x, ib.y, ib.x + ib.w, ib.y + ib.h};
                    if (cmd->data.image.radius > 0.5f) {
                        float r = cmd->data.image.radius;
                        float rad[4] = {r, r, r, r};
                        ID2D1PathGeometry *pg = d2d_build_var_round_rect(d2d->factory, ib, rad);
                        if (pg) {
                            D2D1_LAYER_PARAMETERS1 lp = D2D1::LayerParameters1(
                                dst, pg, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE,
                                D2D1::IdentityMatrix(), 1.0f, NULL, D2D1_LAYER_OPTIONS1_NONE);
                            d2d->dc->PushLayer(&lp, NULL);
                            pg->Release();
                            pushed_clip = true;
                        }
                    }
                    d2d->dc->DrawBitmap(bmp, &dst, 1.0f, D2D1_INTERPOLATION_MODE_HIGH_QUALITY_CUBIC, NULL, NULL);
                    if (pushed_clip) {
                        d2d->dc->PopLayer();
                    }
                }
            }
            break;
        }
        case ARON_CMD_BLUR_REGION_RESERVED:
        case ARON_CMD_CUSTOM_PASS_RESERVED:
        default:
            break;
        }
    }
    return true;
}

bool aron_d2d_end_draw(AronD2dCtx *d2d, bool *out_device_lost) {
    if (out_device_lost) *out_device_lost = false;
    if (!d2d || !d2d->dc || !d2d->in_draw) return false;
    while (d2d->clip_depth > 0) {
        d2d->clip_depth--;
        if (d2d->clips[d2d->clip_depth].is_layer) {
            d2d->dc->PopLayer();
        } else {
            d2d->dc->PopAxisAlignedClip();
        }
    }
    d2d->in_draw = false;
    HRESULT hr = d2d->dc->EndDraw();
    if (hr == (HRESULT)D2DERR_RECREATE_TARGET) {
        if (out_device_lost) *out_device_lost = true;
        return false;
    }
    return SUCCEEDED(hr);
}

void *aron_d2d_create_bitmap(AronD2dCtx *d2d, const uint8_t *pbgra, int w, int h) {
    if (!d2d || !d2d->dc || !pbgra || w <= 0 || h <= 0) return NULL;
    D2D1_SIZE_U sz = {(UINT32)w, (UINT32)h};
    D2D1_BITMAP_PROPERTIES1 bp;
    memset(&bp, 0, sizeof(bp));
    bp.pixelFormat.format = DXGI_FORMAT_B8G8R8A8_UNORM;
    bp.pixelFormat.alphaMode = D2D1_ALPHA_MODE_PREMULTIPLIED;
    bp.dpiX = 96.0f;
    bp.dpiY = 96.0f;
    ID2D1Bitmap1 *bmp = NULL;
    HRESULT hr = d2d->dc->CreateBitmap(sz, pbgra, (UINT32)(w * 4), &bp, &bmp);
    if (FAILED(hr) || !bmp) return NULL;
    return (void *)bmp;
}

void aron_d2d_release_bitmap(void *d2d_bmp_void) {
    if (d2d_bmp_void) {
        ((ID2D1Bitmap1 *)d2d_bmp_void)->Release();
    }
}

struct AronDcompCtx {
    IDCompositionDevice *dev;
    IDCompositionTarget *target;
    IDCompositionVisual *visual;
};

AronDcompCtx *aron_dcomp_bind(void *dxgi_device_void, void *hwnd_void, void *swap_chain_void) {
    if (!dxgi_device_void || !hwnd_void || !swap_chain_void) return NULL;
    AronDcompCtx *dc = (AronDcompCtx *)calloc(1u, sizeof(AronDcompCtx));
    if (!dc) return NULL;

    HRESULT hr = DCompositionCreateDevice(
        (IDXGIDevice *)dxgi_device_void,
        __uuidof(IDCompositionDevice),
        (void **)&dc->dev);
    if (SUCCEEDED(hr) && dc->dev) {
        hr = dc->dev->CreateTargetForHwnd((HWND)hwnd_void, TRUE, &dc->target);
    }
    if (SUCCEEDED(hr) && dc->target) {
        hr = dc->dev->CreateVisual(&dc->visual);
    }
    if (SUCCEEDED(hr) && dc->visual) {
        hr = dc->visual->SetContent((IUnknown *)swap_chain_void);
    }
    if (SUCCEEDED(hr)) {
        hr = dc->target->SetRoot(dc->visual);
    }
    if (SUCCEEDED(hr)) {
        hr = dc->dev->Commit();
    }
    if (FAILED(hr)) {
        aron_dcomp_destroy(dc);
        return NULL;
    }
    return dc;
}

void aron_dcomp_destroy(AronDcompCtx *dc) {
    if (!dc) return;
    if (dc->visual) {
        dc->visual->SetContent(NULL);
        dc->visual->Release();
    }
    if (dc->target) {
        dc->target->SetRoot(NULL);
        dc->target->Release();
    }
    if (dc->dev) {
        dc->dev->Commit();
        dc->dev->Release();
    }
    free(dc);
}
