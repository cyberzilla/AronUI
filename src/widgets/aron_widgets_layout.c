#include "core/aron_internal.h"
#include "aronui/aron_widgets.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

typedef struct AronCaptionPaint {
    int kind; /* 0=min, 1=max/restore, 2=close */
    bool maximized;
    AronColor fg;
} AronCaptionPaint;

typedef struct AronBorderLinePaint {
    int edge; /* 0=bottom, 1=right */
    AronColor color;
} AronBorderLinePaint;

typedef struct AronPbarPaint {
    float val;
    bool indeterminate;
    AronColor fill;
} AronPbarPaint;

typedef struct AronTabStripPaint {
    AronColor line_color;
    AronColor indicator;
    float ind_x;
    float ind_w;
    bool has_ind;
} AronTabStripPaint;

typedef struct AronStatusBannerPaint {
    AronColor bar_color;
} AronStatusBannerPaint;

typedef struct AronGlyphBadgePaint {
    int kind; /* 0=info, 1=ok, 2=warn, 3=err */
    AronColor fg;
} AronGlyphBadgePaint;

typedef struct AronCardAccentPaint {
    AronColor color;
} AronCardAccentPaint;

typedef struct AronNavItemPaint {
    bool hovered;
    float sel_t;
    AronColor sep_color;
    AronColor bar_color;
} AronNavItemPaint;

typedef struct AronIconPaint {
    int icon_id;
    AronColor color;
} AronIconPaint;

void aron__push_vector_icon(AronCmdList *cmds, int icon_id, AronRect b, AronColor col) {
    if (cmds == NULL || icon_id == (int)ARON_ICON_NONE || col.a == 0u) {
        return;
    }
    float sz = (b.w < b.h) ? b.w : b.h;
    if (sz <= 2.0f) return;
    float cx = b.x + b.w * 0.5f;
    float cy = b.y + b.h * 0.5f;
    float u = sz / 16.0f; /* normalized 16x16 coordinate grid */
    float sw = 1.35f * (u > 0.7f ? 1.0f : u);

    AronCmdRect rc;
    switch ((AronIcon)icon_id) {
    case ARON_ICON_HOME: {
        /* Crisp house roof + walls */
        aron_cmd_push_line(cmds, cx - 5.5f * u, cy - 0.5f * u, cx, cy - 5.5f * u, sw, col);
        aron_cmd_push_line(cmds, cx, cy - 5.5f * u, cx + 5.5f * u, cy - 0.5f * u, sw, col);
        aron_cmd_push_line(cmds, cx - 4.0f * u, cy - 1.5f * u, cx - 4.0f * u, cy + 5.0f * u, sw, col);
        aron_cmd_push_line(cmds, cx + 4.0f * u, cy - 1.5f * u, cx + 4.0f * u, cy + 5.0f * u, sw, col);
        aron_cmd_push_line(cmds, cx - 4.0f * u, cy + 5.0f * u, cx + 4.0f * u, cy + 5.0f * u, sw, col);
        break;
    }
    case ARON_ICON_SLIDERS: {
        /* 3 equal horizontal tracks with crisp slider thumbs */
        float ys[3] = {-4.0f, 0.0f, 4.0f};
        float ks[3] = {-1.8f, 2.2f, -0.5f};
        for (int i = 0; i < 3; ++i) {
            float y = cy + ys[i] * u;
            aron_cmd_push_line(cmds, cx - 5.5f * u, y, cx + 5.5f * u, y, 1.15f, col);
            memset(&rc, 0, sizeof(rc));
            rc.bounds = (AronRect){cx + (ks[i] - 1.5f) * u, y - 1.5f * u, 3.0f * u, 3.0f * u};
            rc.radius = 1.5f * u;
            rc.color = col;
            aron_cmd_push_rect(cmds, &rc);
        }
        break;
    }
    case ARON_ICON_LAYERS: {
        /* Stacked diamond/cards */
        aron_cmd_push_line(cmds, cx, cy - 5.0f * u, cx + 5.5f * u, cy - 2.0f * u, sw, col);
        aron_cmd_push_line(cmds, cx + 5.5f * u, cy - 2.0f * u, cx, cy + 1.0f * u, sw, col);
        aron_cmd_push_line(cmds, cx, cy + 1.0f * u, cx - 5.5f * u, cy - 2.0f * u, sw, col);
        aron_cmd_push_line(cmds, cx - 5.5f * u, cy - 2.0f * u, cx, cy - 5.0f * u, sw, col);
        aron_cmd_push_line(cmds, cx - 5.5f * u, cy + 1.5f * u, cx, cy + 4.5f * u, sw, col);
        aron_cmd_push_line(cmds, cx, cy + 4.5f * u, cx + 5.5f * u, cy + 1.5f * u, sw, col);
        break;
    }
    case ARON_ICON_SUN: {
        memset(&rc, 0, sizeof(rc));
        rc.bounds = (AronRect){cx - 2.8f * u, cy - 2.8f * u, 5.6f * u, 5.6f * u};
        rc.radius = 2.8f * u;
        rc.border_color = col;
        rc.border_width = 1.25f;
        aron_cmd_push_rect(cmds, &rc);
        aron_cmd_push_line(cmds, cx, cy - 6.0f * u, cx, cy - 4.4f * u, 1.25f, col);
        aron_cmd_push_line(cmds, cx, cy + 4.4f * u, cx, cy + 6.0f * u, 1.25f, col);
        aron_cmd_push_line(cmds, cx - 6.0f * u, cy, cx - 4.4f * u, cy, 1.25f, col);
        aron_cmd_push_line(cmds, cx + 4.4f * u, cy, cx + 6.0f * u, cy, 1.25f, col);
        break;
    }
    case ARON_ICON_MOON: {
        /* Crescent arc */
        aron_cmd_push_line(cmds, cx + 0.5f * u, cy - 5.0f * u, cx - 3.5f * u, cy - 3.0f * u, sw, col);
        aron_cmd_push_line(cmds, cx - 3.5f * u, cy - 3.0f * u, cx - 4.5f * u, cy + 1.0f * u, sw, col);
        aron_cmd_push_line(cmds, cx - 4.5f * u, cy + 1.0f * u, cx - 2.0f * u, cy + 4.5f * u, sw, col);
        aron_cmd_push_line(cmds, cx - 2.0f * u, cy + 4.5f * u, cx + 2.5f * u, cy + 4.8f * u, sw, col);
        aron_cmd_push_line(cmds, cx + 2.5f * u, cy + 4.8f * u, cx + 5.0f * u, cy + 2.5f * u, sw, col);
        aron_cmd_push_line(cmds, cx + 0.5f * u, cy - 5.0f * u, cx - 0.5f * u, cy - 1.0f * u, sw, col);
        aron_cmd_push_line(cmds, cx - 0.5f * u, cy - 1.0f * u, cx + 1.8f * u, cy + 2.2f * u, sw, col);
        aron_cmd_push_line(cmds, cx + 1.8f * u, cy + 2.2f * u, cx + 5.0f * u, cy + 2.5f * u, sw, col);
        break;
    }
    case ARON_ICON_PALETTE: {
        memset(&rc, 0, sizeof(rc));
        rc.bounds = (AronRect){cx - 5.0f * u, cy - 5.0f * u, 10.0f * u, 10.0f * u};
        rc.radius = 5.0f * u;
        rc.border_color = col;
        rc.border_width = 1.25f;
        aron_cmd_push_rect(cmds, &rc);
        float dx[3] = {-2.0f, 1.5f, 0.0f};
        float dy[3] = {-1.2f, -1.5f, 2.0f};
        for (int i = 0; i < 3; ++i) {
            memset(&rc, 0, sizeof(rc));
            rc.bounds = (AronRect){cx + dx[i] * u - 1.0f, cy + dy[i] * u - 1.0f, 2.0f, 2.0f};
            rc.radius = 1.0f;
            rc.color = col;
            aron_cmd_push_rect(cmds, &rc);
        }
        break;
    }
    case ARON_ICON_COPY: {
        memset(&rc, 0, sizeof(rc));
        rc.bounds = (AronRect){cx - 2.0f * u, cy - 2.0f * u, 6.5f * u, 7.5f * u};
        rc.radius = 1.2f;
        rc.border_color = col;
        rc.border_width = 1.2f;
        aron_cmd_push_rect(cmds, &rc);
        aron_cmd_push_line(cmds, cx - 4.5f * u, cy + 3.0f * u, cx - 4.5f * u, cy - 4.5f * u, 1.2f, col);
        aron_cmd_push_line(cmds, cx - 4.5f * u, cy - 4.5f * u, cx + 2.0f * u, cy - 4.5f * u, 1.2f, col);
        break;
    }
    case ARON_ICON_FOLDER: {
        memset(&rc, 0, sizeof(rc));
        rc.bounds = (AronRect){cx - 5.5f * u, cy - 2.5f * u, 11.0f * u, 7.5f * u};
        rc.radius = 1.5f;
        rc.border_color = col;
        rc.border_width = 1.2f;
        aron_cmd_push_rect(cmds, &rc);
        aron_cmd_push_line(cmds, cx - 5.0f * u, cy - 2.5f * u, cx - 4.0f * u, cy - 4.5f * u, 1.2f, col);
        aron_cmd_push_line(cmds, cx - 4.0f * u, cy - 4.5f * u, cx - 0.5f * u, cy - 4.5f * u, 1.2f, col);
        aron_cmd_push_line(cmds, cx - 0.5f * u, cy - 4.5f * u, cx + 0.5f * u, cy - 2.5f * u, 1.2f, col);
        break;
    }
    case ARON_ICON_SPARKLES: {
        aron_cmd_push_line(cmds, cx, cy - 5.5f * u, cx, cy + 5.5f * u, sw, col);
        aron_cmd_push_line(cmds, cx - 5.5f * u, cy, cx + 5.5f * u, cy, sw, col);
        aron_cmd_push_line(cmds, cx - 2.8f * u, cy - 2.8f * u, cx + 2.8f * u, cy + 2.8f * u, 1.1f, col);
        aron_cmd_push_line(cmds, cx - 2.8f * u, cy + 2.8f * u, cx + 2.8f * u, cy - 2.8f * u, 1.1f, col);
        break;
    }
    case ARON_ICON_INFO:
        aron_cmd_push_line(cmds, cx, cy - 3.6f * u, cx, cy - 2.9f * u, 1.9f, col);
        aron_cmd_push_line(cmds, cx, cy - 0.5f * u, cx, cy + 3.8f * u, 1.6f, col);
        break;
    case ARON_ICON_CHECK:
        aron_cmd_push_line(cmds, cx - 3.6f * u, cy + 0.2f * u, cx - 1.0f * u, cy + 2.8f * u, 1.6f, col);
        aron_cmd_push_line(cmds, cx - 1.0f * u, cy + 2.8f * u, cx + 3.8f * u, cy - 2.6f * u, 1.6f, col);
        break;
    case ARON_ICON_WARN:
        aron_cmd_push_line(cmds, cx, cy - 3.6f * u, cx, cy + 0.8f * u, 1.6f, col);
        aron_cmd_push_line(cmds, cx, cy + 3.1f * u, cx, cy + 3.7f * u, 1.9f, col);
        break;
    case ARON_ICON_ERROR:
    case ARON_ICON_CLOSE:
        aron_cmd_push_line(cmds, cx - 3.5f * u, cy - 3.5f * u, cx + 3.5f * u, cy + 3.5f * u, sw, col);
        aron_cmd_push_line(cmds, cx - 3.5f * u, cy + 3.5f * u, cx + 3.5f * u, cy - 3.5f * u, sw, col);
        break;
    default:
        break;
    }
}

static void aron__paint_icon_node(AronCtx *ui, const AronLayoutNode *node,
                                  AronCmdList *cmds, void *data) {
    (void)ui;
    const AronIconPaint *p = (const AronIconPaint *)data;
    if (node == NULL || cmds == NULL || p == NULL) {
        return;
    }
    aron__push_vector_icon(cmds, p->icon_id, node->bounds, p->color);
}

static void aron__tone_colors(const AronTheme *th, AronTone tone,
                              AronColor *out_bg, AronColor *out_fg, AronColor *out_border) {
    if (th == NULL) {
        return;
    }
    switch (tone) {
    case ARON_TONE_OK:
        *out_bg = th->ok_bg;
        *out_fg = th->ok_fg;
        *out_border = th->ok_border;
        break;
    case ARON_TONE_WARN:
        *out_bg = th->warn_bg;
        *out_fg = th->warn_fg;
        *out_border = th->warn_border;
        break;
    case ARON_TONE_ERR:
        *out_bg = th->err_bg;
        *out_fg = th->err_fg;
        *out_border = th->err_border;
        break;
    case ARON_TONE_ACCENT: {
        AronColor tint = aron_color_lerp(th->layer_card, th->accent, th->dark ? 0.22f : 0.11f);
        tint.a = 235u;
        *out_bg = tint;
        *out_fg = th->accent;
        *out_border = aron_color_lerp(th->border_card, th->accent, 0.38f);
        break;
    }
    case ARON_TONE_NEUTRAL:
    default:
        *out_bg = th->neu_bg;
        *out_fg = th->neu_fg;
        *out_border = th->neu_border;
        break;
    }
}

static void aron__paint_edge_line(AronCtx *ui, const AronLayoutNode *node,
                                  AronCmdList *cmds, void *data) {
    (void)ui;
    const AronBorderLinePaint *p = (const AronBorderLinePaint *)data;
    if (node == NULL || cmds == NULL || p == NULL || p->color.a == 0u) {
        return;
    }
    AronRect b = node->bounds;
    if (p->edge == 0) {
        float y = b.y + b.h - 0.5f;
        aron_cmd_push_line(cmds, b.x, y, b.x + b.w, y, 1.0f, p->color);
    } else {
        float x = b.x + b.w - 0.5f;
        aron_cmd_push_line(cmds, x, b.y, x, b.y + b.h, 1.0f, p->color);
    }
}

static void aron__paint_caption_glyph(AronCtx *ui, const AronLayoutNode *node,
                                      AronCmdList *cmds, void *data) {
    (void)ui;
    const AronCaptionPaint *p = (const AronCaptionPaint *)data;
    if (node == NULL || cmds == NULL || p == NULL) {
        return;
    }
    AronRect b = node->bounds;
    float cx = b.x + b.w * 0.5f;
    float cy = b.y + b.h * 0.5f;

    if (p->kind == 0) {
        /* Crisp 1px Minimize hairline */
        aron_cmd_push_line(cmds, cx - 5.0f, cy, cx + 5.0f, cy, 1.0f, p->fg);
    } else if (p->kind == 1) {
        if (!p->maximized) {
            /* Sharp mitered 9x9 Maximize rectangle outline */
            AronCmdRect mr;
            memset(&mr, 0, sizeof(mr));
            mr.bounds = (AronRect){cx - 4.5f, cy - 4.5f, 9.0f, 9.0f};
            mr.radius = 0.0f;
            mr.border_color = p->fg;
            mr.border_width = 1.0f;
            aron_cmd_push_rect(cmds, &mr);
        } else {
            /* Sharp Restore icon: back top/right offset frame + front mitered box */
            float bx0 = cx - 2.0f, by0 = cy - 4.5f, bx1 = cx + 4.5f, by1 = cy + 2.0f;
            aron_cmd_push_line(cmds, bx0, by0, bx1, by0, 1.0f, p->fg);
            aron_cmd_push_line(cmds, bx1, by0, bx1, by1, 1.0f, p->fg);

            AronCmdRect fr;
            memset(&fr, 0, sizeof(fr));
            fr.bounds = (AronRect){cx - 4.5f, cy - 2.0f, 7.0f, 7.0f};
            fr.radius = 0.0f;
            fr.border_color = p->fg;
            fr.border_width = 1.0f;
            aron_cmd_push_rect(cmds, &fr);
        }
    } else {
        /* Symmetrical razor-sharp 8.5x8.5 Close X strokes */
        float r = 4.25f;
        aron_cmd_push_line(cmds, cx - r, cy - r, cx + r, cy + r, 1.15f, p->fg);
        aron_cmd_push_line(cmds, cx - r, cy + r, cx + r, cy - r, 1.15f, p->fg);
    }
}

static void aron__paint_status_banner(AronCtx *ui, const AronLayoutNode *node,
                                      AronCmdList *cmds, void *data) {
    (void)ui;
    const AronStatusBannerPaint *p = (const AronStatusBannerPaint *)data;
    if (node == NULL || cmds == NULL || p == NULL || node->bounds.h < 14.0f) {
        return;
    }
    AronRect b = node->bounds;
    AronCmdRect bar;
    memset(&bar, 0, sizeof(bar));
    bar.bounds = (AronRect){b.x + 5.0f, b.y + 6.0f, 3.5f, b.h - 12.0f};
    bar.radius = 1.75f;
    bar.color = p->bar_color;
    aron_cmd_push_rect(cmds, &bar);
}

static void aron__paint_status_glyph(AronCtx *ui, const AronLayoutNode *node,
                                     AronCmdList *cmds, void *data) {
    (void)ui;
    const AronGlyphBadgePaint *p = (const AronGlyphBadgePaint *)data;
    if (node == NULL || cmds == NULL || p == NULL) {
        return;
    }
    AronIcon icon = ARON_ICON_INFO;
    if (p->kind == 1) icon = ARON_ICON_CHECK;
    else if (p->kind == 2) icon = ARON_ICON_WARN;
    else if (p->kind == 3) icon = ARON_ICON_CLOSE;
    aron__push_vector_icon(cmds, (int)icon, node->bounds, p->fg);
}

static void aron__paint_progress(AronCtx *ui, const AronLayoutNode *node,
                                 AronCmdList *cmds, void *data) {
    (void)ui;
    const AronPbarPaint *p = (const AronPbarPaint *)data;
    if (node == NULL || cmds == NULL || p == NULL || node->bounds.w <= 0.0f) {
        return;
    }
    AronRect b = node->bounds;
    AronCmdRect rc;
    memset(&rc, 0, sizeof(rc));
    rc.color = p->fill;
    rc.radius = b.h * 0.5f;

    aron_cmd_push_clip(cmds, b, b.h * 0.5f);
    if (p->indeterminate) {
        float seg_w = b.w * 0.32f;
        if (seg_w < 24.0f) seg_w = 24.0f;
        if (seg_w > b.w) seg_w = b.w;
        float span = b.w + seg_w;
        float x = b.x - seg_w + p->val * span;
        rc.bounds = (AronRect){x, b.y, seg_w, b.h};
        aron_cmd_push_rect(cmds, &rc);
    } else {
        float t = p->val;
        if (t < 0.0f) t = 0.0f;
        if (t > 1.0f) t = 1.0f;
        if (t > 0.001f) {
            float fw = b.w * t;
            if (fw < b.h && fw > 0.0f) fw = b.h;
            if (fw > b.w) fw = b.w;
            rc.bounds = (AronRect){b.x, b.y, fw, b.h};
            aron_cmd_push_rect(cmds, &rc);
        }
    }
    aron_cmd_pop_clip(cmds);
}

static void aron__paint_tab_strip(AronCtx *ui, const AronLayoutNode *node,
                                  AronCmdList *cmds, void *data) {
    (void)ui;
    const AronTabStripPaint *p = (const AronTabStripPaint *)data;
    if (node == NULL || cmds == NULL || p == NULL) {
        return;
    }
    AronRect b = node->bounds;
    if (p->line_color.a > 0u) {
        float y = b.y + b.h - 0.5f;
        aron_cmd_push_line(cmds, b.x, y, b.x + b.w, y, 1.0f, p->line_color);
    }
    if (p->has_ind && p->ind_w > 2.0f) {
        AronCmdRect rc;
        memset(&rc, 0, sizeof(rc));
        rc.bounds = (AronRect){b.x + p->ind_x, b.y + b.h - 2.5f, p->ind_w, 2.5f};
        rc.radius = 1.25f;
        rc.color = p->indicator;
        aron_cmd_push_rect(cmds, &rc);
    }
}

static void aron__paint_card_accent(AronCtx *ui, const AronLayoutNode *node,
                                    AronCmdList *cmds, void *data) {
    (void)ui;
    const AronCardAccentPaint *p = (const AronCardAccentPaint *)data;
    if (node == NULL || cmds == NULL || p == NULL || node->bounds.w < 24.0f) {
        return;
    }
    AronRect b = node->bounds;
    AronCmdRect rc;
    memset(&rc, 0, sizeof(rc));
    rc.bounds = (AronRect){b.x + 10.0f, b.y + 4.0f, b.w - 20.0f, 2.5f};
    rc.radius = 1.25f;
    rc.color = p->color;
    aron_cmd_push_rect(cmds, &rc);
}

static void aron__paint_nav_item(AronCtx *ui, const AronLayoutNode *node,
                                 AronCmdList *cmds, void *data) {
    (void)ui;
    const AronNavItemPaint *p = (const AronNavItemPaint *)data;
    if (node == NULL || cmds == NULL || p == NULL) {
        return;
    }
    AronRect b = node->bounds;
    if (p->sel_t > 0.04f) {
        float ih = 16.0f * p->sel_t;
        if (ih < 4.0f) ih = 4.0f;
        AronColor col = p->bar_color;
        col.a = (uint8_t)((float)col.a * (p->sel_t > 1.0f ? 1.0f : p->sel_t));
        AronCmdRect bar;
        memset(&bar, 0, sizeof(bar));
        bar.bounds = (AronRect){b.x + 3.0f, b.y + (b.h - ih) * 0.5f, 3.0f, ih};
        bar.radius = 1.5f;
        bar.color = col;
        aron_cmd_push_rect(cmds, &bar);
    }
}

static float aron__titlebar_height_for(AronTitleBarKind kind) {
    switch (kind) {
    case ARON_TITLEBAR_COMPACT: return 32.0f;
    case ARON_TITLEBAR_DIALOG:  return 36.0f;
    case ARON_TITLEBAR_TOOLBOX: return 28.0f;
    case ARON_TITLEBAR_STANDARD:
    default:                    return 40.0f;
    }
}

void aron_titlebar_begin_cfg(AronCtx *ui, const char *title, const AronTitleBarCfg *opt_cfg) {
    if (ui == NULL || ui->active_tree == NULL) {
        return;
    }
    const AronTheme *th = aron_get_theme(ui);
    AronTitleBarCfg cfg;
    memset(&cfg, 0, sizeof(cfg));
    if (opt_cfg != NULL) {
        cfg = *opt_cfg;
    }
    if (cfg.kind == ARON_TITLEBAR_DIALOG || cfg.kind == ARON_TITLEBAR_TOOLBOX) {
        cfg.hide_minimize = true;
        cfg.hide_maximize = true;
        if (opt_cfg == NULL) cfg.hide_icon = true;
    }

    ui->titlebar_kind = (int)cfg.kind;
    float tb_h = aron__titlebar_height_for(cfg.kind);

    AronId outer_id = aron_ctx_make_id(ui, "__titlebar");
    AronBoxCfg outer_cfg;
    memset(&outer_cfg, 0, sizeof(outer_cfg));
    outer_cfg.id = "__titlebar";
    outer_cfg.dir = ARON_DIR_ROW;
    outer_cfg.width = ARON_GROW(1.0f);
    outer_cfg.height = ARON_FIXED(tb_h);
    outer_cfg.align = ARON_ALIGN_CENTER;
    outer_cfg.padding = (AronInsets){0.0f, 0.0f, 0.0f, (cfg.kind == ARON_TITLEBAR_TOOLBOX) ? 8.0f : 12.0f};
    outer_cfg.gap = 8.0f;
    outer_cfg.bg = th->titlebar;

    AronLayoutNode *outer = aron_layout_begin_node(ui->active_tree, outer_id, &outer_cfg);
    if (outer != NULL && ui->theme_style == ARON_STYLE_FLUENT) {
        AronBorderLinePaint *edge = (AronBorderLinePaint *)aron_arena_alloc(
            &ui->frame_arena, sizeof(AronBorderLinePaint), _Alignof(AronBorderLinePaint));
        if (edge != NULL) {
            edge->edge = 0;
            edge->color = th->divider;
            outer->paint_fn = aron__paint_edge_line;
            outer->paint_data = edge;
        }
    }

    /* Brand cluster */
    aron_layout_begin_node(ui->active_tree, aron_ctx_make_id(ui, "__tb_brand"), &(AronBoxCfg){
        .dir = ARON_DIR_ROW,
        .width = ARON_FIT(),
        .height = ARON_FIT(),
        .align = ARON_ALIGN_CENTER,
        .gap = 8.0f
    });

    if (!cfg.hide_icon && cfg.kind != ARON_TITLEBAR_TOOLBOX) {
        float mark_sz = (cfg.kind == ARON_TITLEBAR_COMPACT) ? 18.0f : 22.0f;
        AronColor mark_bg = (ui->theme_style == ARON_STYLE_FLUENT)
            ? th->accent
            : aron_rgba(255u, 255u, 255u, 42u);
        AronColor mark_border = (ui->theme_style == ARON_STYLE_FLUENT)
            ? th->accent
            : aron_rgba(255u, 255u, 255u, 85u);
        AronColor mark_fg = aron_rgb(255u, 255u, 255u);

        aron_layout_begin_node(ui->active_tree, aron_ctx_make_id(ui, "__tb_mark"), &(AronBoxCfg){
            .dir = ARON_DIR_ROW,
            .width = ARON_FIXED(mark_sz),
            .height = ARON_FIXED(mark_sz),
            .justify = ARON_JUSTIFY_CENTER,
            .align = ARON_ALIGN_CENTER,
            .radius = 4.0f,
            .bg = mark_bg,
            .border = mark_border,
            .border_width = 1.0f
        });
        aron_layout_add_text_node(ui->active_tree, aron_ctx_make_id(ui, "__tb_mark_t"),
                                  ARON_FONT_CAPTION, "A", mark_fg, ARON_TEXT_ALIGN_CENTER, false, NULL);
        aron_layout_end_node(ui->active_tree);
    }

    AronFontRole t_role = (cfg.kind == ARON_TITLEBAR_TOOLBOX) ? ARON_FONT_CAPTION : ARON_FONT_BODY_BOLD;
    if (title != NULL && title[0] != '\0') {
        aron_layout_add_text_node(ui->active_tree, aron_ctx_make_id(ui, "__tb_title"),
                                  t_role, title, th->titlebar_fg,
                                  ARON_TEXT_ALIGN_LEFT, false, NULL);
    }
    if (cfg.subtitle != NULL && cfg.subtitle[0] != '\0' && cfg.kind != ARON_TITLEBAR_TOOLBOX) {
        AronColor sub_bg = (ui->theme_style == ARON_STYLE_FLUENT)
            ? th->neu_bg : aron_rgba(0u, 0u, 0u, 32u);
        AronColor sub_fg = (ui->theme_style == ARON_STYLE_FLUENT)
            ? th->text_secondary : aron_rgba(255u, 255u, 255u, 230u);
        aron_layout_begin_node(ui->active_tree, aron_ctx_make_id(ui, "__tb_sub_pill"), &(AronBoxCfg){
            .dir = ARON_DIR_ROW,
            .width = ARON_FIT(),
            .height = ARON_FIT(),
            .padding = ARON_PAD_XY(7.0f, 2.0f),
            .radius = 4.0f,
            .bg = sub_bg
        });
        aron_layout_add_text_node(ui->active_tree, aron_ctx_make_id(ui, "__tb_sub"),
                                  ARON_FONT_CAPTION, cfg.subtitle, sub_fg,
                                  ARON_TEXT_ALIGN_LEFT, false, NULL);
        aron_layout_end_node(ui->active_tree);
    }
    aron_layout_end_node(ui->active_tree); /* __tb_brand */

    /* Interactive custom child slot */
    aron_layout_begin_node(ui->active_tree, aron_ctx_make_id(ui, "__tb_custom"), &(AronBoxCfg){
        .dir = ARON_DIR_ROW,
        .width = ARON_GROW(1.0f),
        .height = ARON_FIXED(tb_h),
        .align = ARON_ALIGN_CENTER,
        .gap = 6.0f,
        .padding = ARON_PAD_XY(6.0f, 0.0f)
    });
    ui->in_titlebar = true;
}

void aron_titlebar_begin(AronCtx *ui, const char *title, const char *subtitle) {
    AronTitleBarCfg cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.kind = ARON_TITLEBAR_STANDARD;
    cfg.subtitle = subtitle;
    aron_titlebar_begin_cfg(ui, title, &cfg);
}

static AronRect aron__caption_btn(AronCtx *ui, const char *name, int kind,
                                  float btn_w, float btn_h,
                                  AronRect fallback_rect, bool *out_clicked) {
    const AronTheme *th = aron_get_theme(ui);
    AronId id = aron_ctx_make_id(ui, name);
    AronWidgetState *st = aron_state_get(&ui->state_store, id, ui->frame_index, NULL);
    AronRect prev = (st != NULL) ? st->prev_bounds : (AronRect){0};

    bool hovered = (st != NULL) && aron_ctx_hovered(ui, id, prev, false);
    bool pressed = hovered && ui->mouse_down[0];
    bool clicked = (st != NULL) && aron_ctx_clicked(ui, id, prev, false);
    if (out_clicked != NULL) {
        *out_clicked = clicked;
    }

    float ht = hovered ? 1.0f : 0.0f;
    if (st != NULL) {
        bool anim = false;
        st->hover_t = aron_anim_step(st->hover_t, ht, 20.0f, ui->dt_sec, &anim);
        ht = st->hover_t;
        if (anim) {
            aron_ctx_mark_animating(ui);
        }
    }

    AronColor target_bg = (kind == 2)
        ? (pressed ? aron_rgb(175u, 36u, 24u) : aron_rgb(196u, 43u, 28u))
        : th->titlebar_hover;
    AronColor fill = aron_color_lerp(aron_rgba(target_bg.r, target_bg.g, target_bg.b, 0u),
                                     target_bg, ht);
    AronColor fg = (kind == 2 && ht > 0.2f)
        ? aron_color_lerp(th->titlebar_fg, aron_rgb(255u, 255u, 255u), ht)
        : th->titlebar_fg;

    AronLayoutNode *btn = aron_layout_begin_node(ui->active_tree, id, &(AronBoxCfg){
        .id = name,
        .dir = ARON_DIR_ROW,
        .width = ARON_FIXED(btn_w),
        .height = ARON_FIXED(btn_h),
        .justify = ARON_JUSTIFY_CENTER,
        .align = ARON_ALIGN_CENTER,
        .bg = fill
    });
    if (btn != NULL) {
        AronCaptionPaint *cp = (AronCaptionPaint *)aron_arena_alloc(
            &ui->frame_arena, sizeof(AronCaptionPaint), _Alignof(AronCaptionPaint));
        if (cp != NULL) {
            cp->kind = kind;
            cp->maximized = aron_ctx_is_maximized(ui);
            cp->fg = fg;
            btn->paint_fn = aron__paint_caption_glyph;
            btn->paint_data = cp;
        }
    }
    aron_layout_end_node(ui->active_tree);

    return (prev.w > 0.0f && prev.h > 0.0f) ? prev : fallback_rect;
}

void aron_titlebar_end(AronCtx *ui) {
    if (ui == NULL || ui->active_tree == NULL) {
        return;
    }
    ui->in_titlebar = false;
    aron_layout_end_node(ui->active_tree); /* __tb_custom */

    AronTitleBarKind kind = (AronTitleBarKind)ui->titlebar_kind;
    float tb_h = aron__titlebar_height_for(kind);
    float btn_w = (kind == ARON_TITLEBAR_TOOLBOX) ? 30.0f
                : ((kind == ARON_TITLEBAR_COMPACT) ? 38.0f : 44.0f);
    bool show_min_max = (kind == ARON_TITLEBAR_STANDARD || kind == ARON_TITLEBAR_COMPACT);

    float lw = aron_get_width(ui);
    if (lw < 138.0f) lw = 138.0f;

    aron_layout_begin_node(ui->active_tree, aron_ctx_make_id(ui, "__tb_caps"), &(AronBoxCfg){
        .dir = ARON_DIR_ROW,
        .width = ARON_FIT(),
        .height = ARON_FIXED(tb_h),
        .align = ARON_ALIGN_CENTER,
        .gap = 0.0f
    });

    AronRect min_b = {0};
    AronRect max_b = {0};
    bool min_clk = false, max_clk = false, close_clk = false;
    if (show_min_max) {
        min_b = aron__caption_btn(ui, "__tb_min", 0, btn_w, tb_h,
                                  (AronRect){lw - btn_w * 3.0f, 0.0f, btn_w, tb_h}, &min_clk);
        max_b = aron__caption_btn(ui, "__tb_max", 1, btn_w, tb_h,
                                  (AronRect){lw - btn_w * 2.0f, 0.0f, btn_w, tb_h}, &max_clk);
    }
    AronRect close_b = aron__caption_btn(ui, "__tb_close", 2, btn_w, tb_h,
                                        (AronRect){lw - btn_w, 0.0f, btn_w, tb_h}, &close_clk);

    if (min_clk) aron_ctx_minimize(ui);
    if (max_clk) aron_ctx_toggle_maximize(ui);
    if (close_clk) aron_ctx_close(ui);

    aron_layout_end_node(ui->active_tree); /* __tb_caps */
    aron_ctx_register_titlebar(ui, tb_h, min_b, max_b, close_b);
    aron_layout_end_node(ui->active_tree); /* __titlebar */
}

static void aron__card_open_impl(AronCtx *ui, const char *id, bool has_accent, AronTone tone,
                                 const AronBoxCfg *opt_cfg) {
    if (ui == NULL || ui->active_tree == NULL) {
        return;
    }
    const AronTheme *th = aron_get_theme(ui);
    aron_push_id(ui, (id && id[0]) ? id : "__card");

    AronBoxCfg cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.id = id;
    cfg.dir = ARON_DIR_COL;
    cfg.width = ARON_GROW(1.0f);
    cfg.height = ARON_FIT();
    cfg.padding = ARON_PAD(14.0f);
    cfg.gap = 10.0f;
    cfg.bg = th->layer_card;
    cfg.border = th->border_card;
    cfg.border_width = 1.0f;
    cfg.radius = th->radius_md;
    cfg.shadow = !th->dark;

    if (opt_cfg != NULL) {
        cfg = *opt_cfg;
        if (cfg.id == NULL) cfg.id = id;
        if (cfg.bg.a == 0u) cfg.bg = th->layer_card;
        if (cfg.border.a == 0u && cfg.border_width == 0.0f) {
            cfg.border = th->border_card;
            cfg.border_width = 1.0f;
        }
        if (cfg.radius <= 0.0f) cfg.radius = th->radius_md;
        if (cfg.padding.top == 0.0f && cfg.padding.right == 0.0f &&
            cfg.padding.bottom == 0.0f && cfg.padding.left == 0.0f) {
            cfg.padding = ARON_PAD(14.0f);
        }
    }

    AronLayoutNode *node = aron_layout_begin_node(ui->active_tree, aron_ctx_make_id(ui, NULL), &cfg);
    if (node != NULL && has_accent) {
        AronColor bg = {0}, fg = th->accent, bd = {0};
        aron__tone_colors(th, tone, &bg, &fg, &bd);
        AronCardAccentPaint *ap = (AronCardAccentPaint *)aron_arena_alloc(
            &ui->frame_arena, sizeof(AronCardAccentPaint), _Alignof(AronCardAccentPaint));
        if (ap != NULL) {
            ap->color = fg;
            node->paint_fn = aron__paint_card_accent;
            node->paint_data = ap;
        }
    }
}

void aron_card_begin(AronCtx *ui, const char *id, const AronBoxCfg *opt_cfg) {
    aron__card_open_impl(ui, id, false, ARON_TONE_ACCENT, opt_cfg);
}

void aron_card_accent_begin(AronCtx *ui, const char *id, AronTone tone, const AronBoxCfg *opt_cfg) {
    aron__card_open_impl(ui, id, true, tone, opt_cfg);
}

void aron_card_header(AronCtx *ui, const char *title, const char *opt_badge, AronTone badge_tone) {
    if (ui == NULL || ui->active_tree == NULL) {
        return;
    }
    const AronTheme *th = aron_get_theme(ui);

    AronLayoutNode *hdr = aron_layout_begin_node(ui->active_tree, aron_ctx_make_id(ui, "__card_hdr"), &(AronBoxCfg){
        .dir = ARON_DIR_ROW,
        .width = ARON_GROW(1.0f),
        .height = ARON_FIXED(34.0f),
        .justify = ARON_JUSTIFY_SPACE_BETWEEN,
        .align = ARON_ALIGN_CENTER,
        .padding = ARON_PAD_XY(10.0f, 0.0f),
        .radius = th->radius_sm
    });
    if (hdr != NULL) {
        hdr->has_custom_rect = true;
        hdr->custom_rect.color = th->card_header_top;
        hdr->custom_rect.color2 = th->card_header_bot;
        hdr->custom_rect.has_gradient = true;
        hdr->custom_rect.radius = th->radius_sm;
        hdr->custom_rect.border_color = th->card_header_border;
        hdr->custom_rect.border_width = 1.0f;
    }
    aron_layout_add_text_node(ui->active_tree, aron_ctx_make_id(ui, NULL), ARON_FONT_BODY_BOLD,
                              title ? title : "", th->text_heading, ARON_TEXT_ALIGN_LEFT, false, NULL);
    if (opt_badge != NULL && opt_badge[0] != '\0') {
        aron_badge(ui, opt_badge, badge_tone);
    }
    aron_layout_end_node(ui->active_tree);
}

void aron_card_end(AronCtx *ui) {
    if (ui == NULL || ui->active_tree == NULL) {
        return;
    }
    aron_layout_end_node(ui->active_tree);
    aron_pop_id(ui);
}

void aron_spacer(AronCtx *ui, float px) {
    if (ui == NULL || ui->active_tree == NULL) {
        return;
    }
    float v = px > 0.0f ? px : 0.0f;
    bool parent_row = (ui->active_tree->current != NULL &&
                       ui->active_tree->current->cfg.dir == ARON_DIR_ROW);
    aron_layout_begin_node(ui->active_tree, aron_ctx_make_id(ui, NULL), &(AronBoxCfg){
        .width = parent_row ? ARON_FIXED(v) : ARON_FIXED(1.0f),
        .height = parent_row ? ARON_FIXED(1.0f) : ARON_FIXED(v)
    });
    aron_layout_end_node(ui->active_tree);
}

void aron_spacer_flex(AronCtx *ui, float weight) {
    if (ui == NULL || ui->active_tree == NULL) {
        return;
    }
    float w = weight > 0.0f ? weight : 1.0f;
    bool parent_row = (ui->active_tree->current != NULL &&
                       ui->active_tree->current->cfg.dir == ARON_DIR_ROW);
    aron_layout_begin_node(ui->active_tree, aron_ctx_make_id(ui, NULL), &(AronBoxCfg){
        .width = parent_row ? ARON_GROW(w) : ARON_FIXED(1.0f),
        .height = parent_row ? ARON_FIXED(1.0f) : ARON_GROW(w)
    });
    aron_layout_end_node(ui->active_tree);
}

void aron_divider(AronCtx *ui) {
    if (ui == NULL || ui->active_tree == NULL) {
        return;
    }
    const AronTheme *th = aron_get_theme(ui);
    bool parent_row = (ui->active_tree->current != NULL &&
                       ui->active_tree->current->cfg.dir == ARON_DIR_ROW);
    aron_layout_begin_node(ui->active_tree, aron_ctx_make_id(ui, NULL), &(AronBoxCfg){
        .width = parent_row ? ARON_FIXED(1.0f) : ARON_GROW(1.0f),
        .height = parent_row ? ARON_GROW(1.0f) : ARON_FIXED(1.0f),
        .bg = th->divider
    });
    aron_layout_end_node(ui->active_tree);
}

void aron_icon(AronCtx *ui, AronIcon icon, float size, AronColor opt_color) {
    if (ui == NULL || ui->active_tree == NULL || icon == ARON_ICON_NONE) {
        return;
    }
    const AronTheme *th = aron_get_theme(ui);
    float s = size > 0.0f ? size : 16.0f;
    AronColor col = (opt_color.a > 0u) ? opt_color : th->text_primary;
    AronLayoutNode *n = aron_layout_begin_node(ui->active_tree, aron_ctx_make_id(ui, NULL), &(AronBoxCfg){
        .width = ARON_FIXED(s),
        .height = ARON_FIXED(s)
    });
    if (n != NULL) {
        AronIconPaint *ip = (AronIconPaint *)aron_arena_alloc(
            &ui->frame_arena, sizeof(AronIconPaint), _Alignof(AronIconPaint));
        if (ip != NULL) {
            ip->icon_id = (int)icon;
            ip->color = col;
            n->paint_fn = aron__paint_icon_node;
            n->paint_data = ip;
        }
    }
    aron_layout_end_node(ui->active_tree);
}

void aron_label(AronCtx *ui, const char *text, AronFontRole role, AronColor opt_color) {
    if (ui == NULL || ui->active_tree == NULL) {
        return;
    }
    const AronTheme *th = aron_get_theme(ui);
    AronColor col = opt_color;
    if (col.a == 0u) {
        if (role == ARON_FONT_CAPTION) col = th->text_secondary;
        else if (role == ARON_FONT_TITLE || role == ARON_FONT_SUBTITLE) col = th->text_heading;
        else col = th->text_primary;
    }
    aron_layout_add_text_node(ui->active_tree, aron_ctx_make_id(ui, NULL), role,
                              text ? text : "", col, ARON_TEXT_ALIGN_LEFT, true, NULL);
}

void aron_badge(AronCtx *ui, const char *text, AronTone tone) {
    if (ui == NULL || ui->active_tree == NULL) {
        return;
    }
    const AronTheme *th = aron_get_theme(ui);
    AronColor bg = th->neu_bg, fg = th->neu_fg, border = th->neu_border;
    aron__tone_colors(th, tone, &bg, &fg, &border);

    aron_layout_begin_node(ui->active_tree, aron_ctx_make_id(ui, NULL), &(AronBoxCfg){
        .dir = ARON_DIR_ROW,
        .width = ARON_FIT(),
        .height = ARON_FIT(),
        .align = ARON_ALIGN_CENTER,
        .padding = ARON_PAD_XY(9.0f, 3.0f),
        .gap = 6.0f,
        .radius = th->radius_pill,
        .bg = bg,
        .border = border,
        .border_width = 1.0f
    });
    aron_layout_begin_node(ui->active_tree, aron_ctx_make_id(ui, NULL), &(AronBoxCfg){
        .width = ARON_FIXED(5.0f),
        .height = ARON_FIXED(5.0f),
        .radius = 2.5f,
        .bg = fg
    });
    aron_layout_end_node(ui->active_tree);

    aron_layout_add_text_node(ui->active_tree, aron_ctx_make_id(ui, NULL), ARON_FONT_CAPTION,
                              text ? text : "", fg, ARON_TEXT_ALIGN_LEFT, false, NULL);
    aron_layout_end_node(ui->active_tree);
}

void aron_status_banner(AronCtx *ui, const char *text, AronTone tone) {
    if (ui == NULL || ui->active_tree == NULL) {
        return;
    }
    const AronTheme *th = aron_get_theme(ui);
    AronColor bg = th->neu_bg, fg = th->neu_fg, border = th->neu_border;
    aron__tone_colors(th, tone, &bg, &fg, &border);

    int gkind = 0;
    if (tone == ARON_TONE_OK) gkind = 1;
    else if (tone == ARON_TONE_WARN) gkind = 2;
    else if (tone == ARON_TONE_ERR) gkind = 3;

    AronLayoutNode *banner = aron_layout_begin_node(ui->active_tree, aron_ctx_make_id(ui, NULL), &(AronBoxCfg){
        .dir = ARON_DIR_ROW,
        .width = ARON_GROW(1.0f),
        .height = ARON_FIT(),
        .align = ARON_ALIGN_CENTER,
        .padding = (AronInsets){10.0f, 14.0f, 10.0f, 16.0f},
        .gap = 10.0f,
        .radius = th->radius_md,
        .bg = bg,
        .border = border,
        .border_width = 1.0f
    });
    if (banner != NULL) {
        AronStatusBannerPaint *bp = (AronStatusBannerPaint *)aron_arena_alloc(
            &ui->frame_arena, sizeof(AronStatusBannerPaint), _Alignof(AronStatusBannerPaint));
        if (bp != NULL) {
            bp->bar_color = fg;
            banner->paint_fn = aron__paint_status_banner;
            banner->paint_data = bp;
        }
    }

    AronLayoutNode *dot = aron_layout_begin_node(ui->active_tree, aron_ctx_make_id(ui, NULL), &(AronBoxCfg){
        .width = ARON_FIXED(18.0f),
        .height = ARON_FIXED(18.0f),
        .radius = 9.0f,
        .bg = fg
    });
    if (dot != NULL) {
        AronGlyphBadgePaint *gp = (AronGlyphBadgePaint *)aron_arena_alloc(
            &ui->frame_arena, sizeof(AronGlyphBadgePaint), _Alignof(AronGlyphBadgePaint));
        if (gp != NULL) {
            gp->kind = gkind;
            gp->fg = aron_rgb(255u, 255u, 255u);
            dot->paint_fn = aron__paint_status_glyph;
            dot->paint_data = gp;
        }
    }
    aron_layout_end_node(ui->active_tree);

    aron_layout_add_text_node(ui->active_tree, aron_ctx_make_id(ui, NULL), ARON_FONT_BODY,
                              text ? text : "", th->text_primary, ARON_TEXT_ALIGN_LEFT, true,
                              &(AronBoxCfg){.width = ARON_GROW(1.0f)});
    aron_layout_end_node(ui->active_tree);
}

void aron_progress_bar(AronCtx *ui, float value_0_to_1, bool indeterminate) {
    if (ui == NULL || ui->active_tree == NULL) {
        return;
    }
    const AronTheme *th = aron_get_theme(ui);
    AronId id = aron_ctx_make_id(ui, NULL);
    bool is_new = false;
    AronWidgetState *st = aron_state_get(&ui->state_store, id, ui->frame_index, &is_new);

    float val = value_0_to_1;
    if (!(val > 0.0f)) val = 0.0f;
    if (val > 1.0f) val = 1.0f;

    if (st != NULL) {
        if (indeterminate) {
            if (is_new) st->val_t = 0.0f;
            st->val_t += ui->dt_sec * 0.78f;
            if (st->val_t >= 1.0f) st->val_t = fmodf(st->val_t, 1.0f);
            val = st->val_t;
            aron_ctx_mark_animating(ui);
        } else {
            if (is_new) {
                st->val_t = val;
            } else {
                bool anim = false;
                st->val_t = aron_anim_step(st->val_t, val, 14.0f, ui->dt_sec, &anim);
                if (anim) aron_ctx_mark_animating(ui);
            }
            val = st->val_t;
        }
    }

    AronLayoutNode *track = aron_layout_begin_node(ui->active_tree, id, &(AronBoxCfg){
        .width = ARON_GROW(1.0f),
        .height = ARON_FIXED(6.0f),
        .radius = 3.0f,
        .bg = th->layer_subtle,
        .border = th->border_card,
        .border_width = 1.0f,
        .clip = true
    });
    if (track != NULL) {
        AronPbarPaint *pp = (AronPbarPaint *)aron_arena_alloc(
            &ui->frame_arena, sizeof(AronPbarPaint), _Alignof(AronPbarPaint));
        if (pp != NULL) {
            pp->val = val;
            pp->indeterminate = indeterminate;
            pp->fill = th->accent;
            track->paint_fn = aron__paint_progress;
            track->paint_data = pp;
        }
    }
    aron_layout_end_node(ui->active_tree);
}

void aron_nav_begin(AronCtx *ui, const char *id, float width) {
    if (ui == NULL || ui->active_tree == NULL) {
        return;
    }
    const AronTheme *th = aron_get_theme(ui);
    aron_push_id(ui, (id && id[0]) ? id : "__nav");
    float nav_w = width > 0.0f ? width : 216.0f;

    AronLayoutNode *nav = aron_layout_begin_node(ui->active_tree, aron_ctx_make_id(ui, NULL), &(AronBoxCfg){
        .id = id,
        .dir = ARON_DIR_COL,
        .width = ARON_FIXED(nav_w),
        .height = ARON_GROW(1.0f),
        .padding = ARON_PAD(8.0f),
        .gap = 3.0f,
        .bg = th->sidebar_bg
    });
    if (nav != NULL) {
        AronBorderLinePaint *edge = (AronBorderLinePaint *)aron_arena_alloc(
            &ui->frame_arena, sizeof(AronBorderLinePaint), _Alignof(AronBorderLinePaint));
        if (edge != NULL) {
            edge->edge = 1;
            edge->color = th->sidebar_border;
            nav->paint_fn = aron__paint_edge_line;
            nav->paint_data = edge;
        }
    }
}

bool aron_nav_item_icon(AronCtx *ui, AronIcon icon, const char *label, bool selected) {
    if (ui == NULL || ui->active_tree == NULL) {
        return false;
    }
    const AronTheme *th = aron_get_theme(ui);
    const char *lbl = (label != NULL) ? label : "";
    AronId id = aron_ctx_make_id(ui, lbl[0] ? lbl : NULL);
    bool is_new = false;
    AronWidgetState *st = aron_state_get(&ui->state_store, id, ui->frame_index, &is_new);
    bool is_ov = aron_ctx_in_overlay(ui);
    aron_ctx_register_focusable(ui, id);

    AronRect prev = (st != NULL) ? st->prev_bounds : (AronRect){0};
    bool hovered = (st != NULL) && aron_ctx_hovered(ui, id, prev, is_ov);
    bool clicked = (st != NULL) && aron_ctx_clicked(ui, id, prev, is_ov);
    bool focused = aron_ctx_has_focus(ui, id);
    bool show_ring = aron_ctx_show_focus_ring(ui, id);
    if (ui->input_active && focused && (ui->key_pressed[ARON_KEY_ENTER] || ui->key_pressed[ARON_KEY_SPACE])) {
        clicked = true;
    }
    if (hovered) {
        aron_ctx_set_cursor(ui, ARON_CURSOR_HAND);
    }

    float ht = hovered ? 1.0f : 0.0f;
    float sel_t = selected ? 1.0f : 0.0f;
    if (st != NULL) {
        if (is_new) {
            st->hover_t = ht;
            st->val_t = sel_t;
        } else {
            bool anim_h = false, anim_s = false;
            st->hover_t = aron_anim_step(st->hover_t, ht, 16.0f, ui->dt_sec, &anim_h);
            st->val_t = aron_anim_step(st->val_t, sel_t, 16.0f, ui->dt_sec, &anim_s);
            ht = st->hover_t;
            sel_t = st->val_t;
            if (anim_h || anim_s) {
                aron_ctx_mark_animating(ui);
            }
        }
    }
    if (clicked) {
        aron_ctx_set_focus(ui, id);
        aron_ctx_request_relayout(ui);
    }

    AronColor idle_bg = aron_rgba(th->sidebar_hover_bg.r, th->sidebar_hover_bg.g, th->sidebar_hover_bg.b, 0u);
    AronColor bg = aron_color_lerp(idle_bg, th->sidebar_hover_bg, ht);
    bg = aron_color_lerp(bg, th->sidebar_active_bg, sel_t);
    AronColor fg = aron_color_lerp(th->sidebar_text, th->sidebar_hover_fg, ht);
    fg = aron_color_lerp(fg, th->sidebar_active_fg, sel_t);

    AronLayoutNode *item = aron_layout_begin_node(ui->active_tree, id, &(AronBoxCfg){
        .id = lbl[0] ? lbl : NULL,
        .dir = ARON_DIR_ROW,
        .width = ARON_GROW(1.0f),
        .height = ARON_FIXED(36.0f),
        .align = ARON_ALIGN_CENTER,
        .padding = ARON_PAD_XY(12.0f, 0.0f),
        .gap = 10.0f,
        .radius = th->radius_sm,
        .bg = bg,
        .border = show_ring ? th->border_focus : (AronColor){0},
        .border_width = show_ring ? 1.0f : 0.0f
    });
    if (item != NULL) {
        AronNavItemPaint *np = (AronNavItemPaint *)aron_arena_alloc(
            &ui->frame_arena, sizeof(AronNavItemPaint), _Alignof(AronNavItemPaint));
        if (np != NULL) {
            np->hovered = hovered;
            np->sel_t = sel_t;
            np->sep_color = (AronColor){0};
            np->bar_color = th->sidebar_active_bar;
            item->paint_fn = aron__paint_nav_item;
            item->paint_data = np;
        }
    }

    if (icon != ARON_ICON_NONE) {
        AronColor ic = aron_color_lerp(fg, th->sidebar_active_bar, sel_t);
        aron_icon(ui, icon, 15.0f, ic);
    } else {
        AronColor dot_col = aron_color_lerp(
            aron_rgba(fg.r, fg.g, fg.b, 140u), th->sidebar_active_bar, sel_t);
        aron_layout_begin_node(ui->active_tree, aron_ctx_make_id(ui, NULL), &(AronBoxCfg){
            .width = ARON_FIXED(5.0f),
            .height = ARON_FIXED(5.0f),
            .radius = 2.5f,
            .bg = dot_col
        });
        aron_layout_end_node(ui->active_tree);
    }

    aron_layout_add_text_node(ui->active_tree, aron_ctx_make_id(ui, NULL),
                              selected ? ARON_FONT_BODY_BOLD : ARON_FONT_BODY,
                              lbl, fg, ARON_TEXT_ALIGN_LEFT, false, NULL);
    aron_layout_end_node(ui->active_tree);

    aron_ctx_set_last_widget(ui, id, prev, is_ov);
    return clicked;
}

bool aron_nav_item(AronCtx *ui, const char *label, bool selected) {
    return aron_nav_item_icon(ui, ARON_ICON_NONE, label, selected);
}

void aron_nav_end(AronCtx *ui) {
    if (ui == NULL || ui->active_tree == NULL) {
        return;
    }
    aron_layout_end_node(ui->active_tree);
    aron_pop_id(ui);
}

bool aron_tabs(AronCtx *ui, const char *id, const char **labels, int count, int *selected_idx) {
    if (ui == NULL || ui->active_tree == NULL || labels == NULL || count <= 0) {
        return false;
    }
    const AronTheme *th = aron_get_theme(ui);
    AronId strip_id = aron_ctx_make_id(ui, id);
    bool strip_new = false;
    AronWidgetState *strip_st = aron_state_get(&ui->state_store, strip_id, ui->frame_index, &strip_new);
    AronRect strip_prev = (strip_st != NULL) ? strip_st->prev_bounds : (AronRect){0};

    aron_push_id(ui, (id && id[0]) ? id : "__tabs");
    bool is_ov = aron_ctx_in_overlay(ui);
    int cur = (selected_idx != NULL) ? *selected_idx : 0;
    bool changed = false;

    AronLayoutNode *strip = aron_layout_begin_node(ui->active_tree, strip_id, &(AronBoxCfg){
        .id = id,
        .dir = ARON_DIR_ROW,
        .width = ARON_GROW(1.0f),
        .height = ARON_FIT(),
        .align = ARON_ALIGN_END,
        .gap = 4.0f
    });

    float target_x = 0.0f;
    float target_w = 0.0f;
    bool found_sel_bounds = false;

    for (int i = 0; i < count; ++i) {
        const char *lbl = (labels[i] != NULL) ? labels[i] : "";
        AronId tid = aron_ctx_make_id(ui, lbl[0] ? lbl : NULL);
        bool is_new = false;
        AronWidgetState *st = aron_state_get(&ui->state_store, tid, ui->frame_index, &is_new);
        aron_ctx_register_focusable(ui, tid);

        AronRect prev = (st != NULL) ? st->prev_bounds : (AronRect){0};
        bool hovered = (st != NULL) && aron_ctx_hovered(ui, tid, prev, is_ov);
        bool clicked = (st != NULL) && aron_ctx_clicked(ui, tid, prev, is_ov);
        bool focused = aron_ctx_has_focus(ui, tid);
        bool show_ring = aron_ctx_show_focus_ring(ui, tid);
        if (ui->input_active && focused && (ui->key_pressed[ARON_KEY_ENTER] || ui->key_pressed[ARON_KEY_SPACE])) {
            clicked = true;
        }
        if (hovered) {
            aron_ctx_set_cursor(ui, ARON_CURSOR_HAND);
        }
        if (clicked) {
            aron_ctx_set_focus(ui, tid);
            if (selected_idx != NULL && *selected_idx != i) {
                *selected_idx = i;
                cur = i;
                changed = true;
                aron_ctx_request_relayout(ui);
            }
        }

        float ht = hovered ? 1.0f : 0.0f;
        if (st != NULL) {
            if (is_new) {
                st->hover_t = ht;
            } else {
                bool anim = false;
                st->hover_t = aron_anim_step(st->hover_t, ht, 16.0f, ui->dt_sec, &anim);
                ht = st->hover_t;
                if (anim) aron_ctx_mark_animating(ui);
            }
        }

        bool is_sel = (cur == i);
        if (is_sel && prev.w > 0.0f && strip_prev.w > 0.0f) {
            target_x = prev.x - strip_prev.x;
            target_w = prev.w;
            found_sel_bounds = true;
        }

        AronColor hov_fill = aron_color_lerp(
            aron_rgba(th->layer_card.r, th->layer_card.g, th->layer_card.b, 0u),
            th->layer_card, ht * 0.6f);

        aron_layout_begin_node(ui->active_tree, tid, &(AronBoxCfg){
            .id = lbl[0] ? lbl : NULL,
            .dir = ARON_DIR_ROW,
            .width = ARON_FIT(),
            .height = ARON_FIT(),
            .align = ARON_ALIGN_CENTER,
            .padding = ARON_PAD_XY(14.0f, 8.0f),
            .radius = th->radius_sm,
            .bg = is_sel ? th->layer_card : hov_fill,
            .border = show_ring ? th->border_focus : (AronColor){0},
            .border_width = show_ring ? 1.0f : 0.0f
        });

        AronColor txt_col = is_sel ? th->accent
                                   : aron_color_lerp(th->text_secondary, th->text_heading, ht);
        aron_layout_add_text_node(ui->active_tree, aron_ctx_make_id(ui, NULL),
                                  is_sel ? ARON_FONT_BODY_BOLD : ARON_FONT_BODY,
                                  lbl, txt_col, ARON_TEXT_ALIGN_CENTER, false, NULL);
        aron_layout_end_node(ui->active_tree);

        aron_ctx_set_last_widget(ui, tid, prev, is_ov);
    }

    if (strip != NULL) {
        float ind_x = target_x;
        float ind_w = target_w;
        if (strip_st != NULL && found_sel_bounds) {
            if (strip_new || strip_st->drag_offset <= 1.0f) {
                strip_st->val_t = target_x;
                strip_st->drag_offset = target_w;
            } else {
                bool ax = false, aw = false;
                strip_st->val_t = aron_anim_step(strip_st->val_t, target_x, 20.0f, ui->dt_sec, &ax);
                strip_st->drag_offset = aron_anim_step(strip_st->drag_offset, target_w, 20.0f, ui->dt_sec, &aw);
                if (ax || aw) aron_ctx_mark_animating(ui);
            }
            ind_x = strip_st->val_t;
            ind_w = strip_st->drag_offset;
        }
        AronTabStripPaint *sp = (AronTabStripPaint *)aron_arena_alloc(
            &ui->frame_arena, sizeof(AronTabStripPaint), _Alignof(AronTabStripPaint));
        if (sp != NULL) {
            sp->line_color = th->divider;
            sp->indicator = th->accent;
            sp->ind_x = ind_x;
            sp->ind_w = ind_w;
            sp->has_ind = found_sel_bounds;
            strip->paint_fn = aron__paint_tab_strip;
            strip->paint_data = sp;
        }
    }

    aron_layout_end_node(ui->active_tree);
    aron_pop_id(ui);
    return changed;
}

AronImage *aron_image_load_file(AronCtx *ui, const char *path_utf8) {
    return aron_ctx_load_image_file(ui, path_utf8, NULL, NULL);
}

AronImage *aron_image_load_mem(AronCtx *ui, const void *bytes, size_t len) {
    return aron_ctx_load_image_mem(ui, bytes, len, NULL, NULL);
}

void aron_image_destroy(AronCtx *ui, AronImage *img) {
    aron_ctx_destroy_image(ui, img);
}

void aron_image(AronCtx *ui, AronImage *img, float w, float h, float radius) {
    if (ui == NULL || ui->active_tree == NULL) {
        return;
    }
    float ew = (w > 0.0f) ? w : (img ? (float)img->width : 0.0f);
    float eh = (h > 0.0f) ? h : (img ? (float)img->height : 0.0f);
    AronLayoutNode *node = aron_layout_begin_node(ui->active_tree, aron_ctx_make_id(ui, NULL), &(AronBoxCfg){
        .width = ARON_FIXED(ew),
        .height = ARON_FIXED(eh),
        .radius = radius,
        .clip = (radius > 0.0f)
    });
    if (node != NULL) {
        node->image = img;
        node->image_radius = radius;
    }
    aron_layout_end_node(ui->active_tree);
}
