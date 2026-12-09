#include "core/aron_internal.h"
#include "aronui/aron_widgets.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

typedef struct AronCaptionPaint {
    int kind; /* 0=min, 1=max/restore, 2=close */
    bool maximized;
    AronColor fill;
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

typedef struct AronTabBarPaint {
    bool active;
    AronColor indicator;
} AronTabBarPaint;

typedef struct AronGlyphBadgePaint {
    AronColor fg;
    const char *glyph;
} AronGlyphBadgePaint;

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
        AronColor tint = aron_color_lerp(th->layer_card, th->accent, th->dark ? 0.20f : 0.12f);
        tint.a = 240u;
        *out_bg = tint;
        *out_fg = th->accent;
        *out_border = aron_color_lerp(th->border_card, th->accent, 0.45f);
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
    AronCmdRect rc;
    memset(&rc, 0, sizeof(rc));
    rc.color = p->color;
    if (p->edge == 0) {
        rc.bounds = (AronRect){node->bounds.x, node->bounds.y + node->bounds.h - 1.0f, node->bounds.w, 1.0f};
    } else {
        rc.bounds = (AronRect){node->bounds.x + node->bounds.w - 1.0f, node->bounds.y, 1.0f, node->bounds.h};
    }
    aron_cmd_push_rect(cmds, &rc);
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

    AronCmdRect rc;
    if (p->kind == 0) {
        /* Minimize bar: 10x1 centered */
        memset(&rc, 0, sizeof(rc));
        rc.bounds = (AronRect){cx - 5.0f, cy - 0.5f, 10.0f, 1.2f};
        rc.radius = 0.5f;
        rc.color = p->fg;
        aron_cmd_push_rect(cmds, &rc);
    } else if (p->kind == 1) {
        if (!p->maximized) {
            /* Maximize square: 10x10 hollow rounded outline */
            memset(&rc, 0, sizeof(rc));
            rc.bounds = (AronRect){cx - 5.0f, cy - 5.0f, 10.0f, 10.0f};
            rc.radius = 1.5f;
            rc.border_color = p->fg;
            rc.border_width = 1.1f;
            aron_cmd_push_rect(cmds, &rc);
        } else {
            /* Restore overlapping double squares */
            memset(&rc, 0, sizeof(rc));
            rc.bounds = (AronRect){cx - 2.5f, cy - 5.0f, 7.5f, 7.5f};
            rc.radius = 1.5f;
            rc.border_color = p->fg;
            rc.border_width = 1.1f;
            aron_cmd_push_rect(cmds, &rc);

            memset(&rc, 0, sizeof(rc));
            rc.bounds = (AronRect){cx - 5.0f, cy - 2.5f, 7.5f, 7.5f};
            rc.radius = 1.5f;
            rc.color = p->fill.a > 0u ? p->fill : aron_rgba(128u, 128u, 128u, 1u);
            rc.border_color = p->fg;
            rc.border_width = 1.1f;
            aron_cmd_push_rect(cmds, &rc);
        }
    } else {
        /* Close button: crisp multiplication glyph centered */
        AronVec2 m = aron_ctx_measure_text(ui, ARON_FONT_SUBTITLE, "\xC3\x97", 100.0f, false);
        AronRect tb = b;
        if (m.y > 0.0f && b.h > m.y) {
            tb.y = b.y + (b.h - m.y) * 0.5f - 1.0f;
            tb.h = m.y + 2.0f;
        }
        aron_cmd_push_text(cmds, ARON_FONT_SUBTITLE, "\xC3\x97", tb, p->fg, ARON_TEXT_ALIGN_CENTER, false);
    }
}

static void aron__paint_status_glyph(AronCtx *ui, const AronLayoutNode *node,
                                     AronCmdList *cmds, void *data) {
    const AronGlyphBadgePaint *p = (const AronGlyphBadgePaint *)data;
    if (node == NULL || cmds == NULL || p == NULL || p->glyph == NULL) {
        return;
    }
    AronRect tb = node->bounds;
    AronVec2 m = aron_ctx_measure_text(ui, ARON_FONT_CAPTION, p->glyph, 100.0f, false);
    if (m.y > 0.0f && tb.h > m.y) {
        tb.y = node->bounds.y + (node->bounds.h - m.y) * 0.5f;
        tb.h = m.y;
    }
    aron_cmd_push_text(cmds, ARON_FONT_CAPTION, p->glyph, tb,
                       p->fg, ARON_TEXT_ALIGN_CENTER, false);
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
        float seg_w = b.w * 0.34f;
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

static void aron__paint_tab_indicator(AronCtx *ui, const AronLayoutNode *node,
                                      AronCmdList *cmds, void *data) {
    (void)ui;
    const AronTabBarPaint *p = (const AronTabBarPaint *)data;
    if (node == NULL || cmds == NULL || p == NULL || !p->active) {
        return;
    }
    AronRect b = node->bounds;
    float bar_w = b.w * 0.52f;
    if (bar_w < 14.0f) bar_w = b.w;
    AronCmdRect rc;
    memset(&rc, 0, sizeof(rc));
    rc.bounds = (AronRect){b.x + (b.w - bar_w) * 0.5f, b.y + b.h - 2.5f, bar_w, 2.5f};
    rc.radius = 1.25f;
    rc.color = p->indicator;
    aron_cmd_push_rect(cmds, &rc);
}

void aron_titlebar_begin(AronCtx *ui, const char *title, const char *subtitle) {
    if (ui == NULL || ui->active_tree == NULL) {
        return;
    }
    const AronTheme *th = aron_get_theme(ui);

    AronId outer_id = aron_ctx_make_id(ui, "__titlebar");
    AronBoxCfg outer_cfg;
    memset(&outer_cfg, 0, sizeof(outer_cfg));
    outer_cfg.id = "__titlebar";
    outer_cfg.dir = ARON_DIR_ROW;
    outer_cfg.width = ARON_GROW(1.0f);
    outer_cfg.height = ARON_FIXED(38.0f);
    outer_cfg.align = ARON_ALIGN_CENTER;
    outer_cfg.padding = (AronInsets){0.0f, 0.0f, 0.0f, 14.0f};
    outer_cfg.gap = 10.0f;
    outer_cfg.bg = th->titlebar;

    AronLayoutNode *outer = aron_layout_begin_node(ui->active_tree, outer_id, &outer_cfg);
    if (outer != NULL) {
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
    aron_layout_begin_node(ui->active_tree, aron_ctx_make_id(ui, "__tb_accent_dot"), &(AronBoxCfg){
        .width = ARON_FIXED(3.0f),
        .height = ARON_FIXED(14.0f),
        .radius = 1.5f,
        .bg = th->accent
    });
    aron_layout_end_node(ui->active_tree);

    if (title != NULL && title[0] != '\0') {
        aron_layout_add_text_node(ui->active_tree, aron_ctx_make_id(ui, "__tb_title"),
                                  ARON_FONT_BODY_BOLD, title, th->text_primary,
                                  ARON_TEXT_ALIGN_LEFT, false, NULL);
    }
    if (subtitle != NULL && subtitle[0] != '\0') {
        aron_layout_add_text_node(ui->active_tree, aron_ctx_make_id(ui, "__tb_sub"),
                                  ARON_FONT_CAPTION, subtitle, th->text_secondary,
                                  ARON_TEXT_ALIGN_LEFT, false, NULL);
    }
    aron_layout_end_node(ui->active_tree); /* __tb_brand */

    /* Interactive custom child slot */
    aron_layout_begin_node(ui->active_tree, aron_ctx_make_id(ui, "__tb_custom"), &(AronBoxCfg){
        .dir = ARON_DIR_ROW,
        .width = ARON_GROW(1.0f),
        .height = ARON_FIXED(38.0f),
        .align = ARON_ALIGN_CENTER,
        .gap = 8.0f,
        .padding = ARON_PAD_XY(6.0f, 0.0f)
    });
    ui->in_titlebar = true;
}

static AronRect aron__caption_btn(AronCtx *ui, const char *name, int kind,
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
        st->hover_t = aron_anim_step(st->hover_t, ht, 18.0f, ui->dt_sec, &anim);
        ht = st->hover_t;
        if (anim) {
            aron_ctx_mark_animating(ui);
        }
    }

    AronColor target_bg = (kind == 2)
        ? (pressed ? aron_rgb(175u, 36u, 24u) : aron_rgb(196u, 43u, 28u))
        : (pressed ? th->control_press : th->control_hover);
    AronColor fill = aron_color_lerp(aron_rgba(target_bg.r, target_bg.g, target_bg.b, 0u),
                                     target_bg, ht);
    AronColor fg = (kind == 2)
        ? aron_color_lerp(th->text_primary, aron_rgb(255u, 255u, 255u), ht)
        : th->text_primary;

    AronLayoutNode *btn = aron_layout_begin_node(ui->active_tree, id, &(AronBoxCfg){
        .id = name,
        .dir = ARON_DIR_ROW,
        .width = ARON_FIXED(46.0f),
        .height = ARON_FIXED(38.0f),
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
            cp->fill = fill.a > 0u ? fill : th->titlebar;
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

    float lw = aron_get_width(ui);
    if (lw < 138.0f) lw = 138.0f;

    aron_layout_begin_node(ui->active_tree, aron_ctx_make_id(ui, "__tb_caps"), &(AronBoxCfg){
        .dir = ARON_DIR_ROW,
        .width = ARON_FIT(),
        .height = ARON_FIXED(38.0f),
        .align = ARON_ALIGN_CENTER,
        .gap = 0.0f
    });

    bool min_clk = false, max_clk = false, close_clk = false;
    AronRect min_b = aron__caption_btn(ui, "__tb_min", 0, (AronRect){lw - 138.0f, 0.0f, 46.0f, 38.0f}, &min_clk);
    AronRect max_b = aron__caption_btn(ui, "__tb_max", 1, (AronRect){lw - 92.0f, 0.0f, 46.0f, 38.0f}, &max_clk);
    AronRect close_b = aron__caption_btn(ui, "__tb_close", 2, (AronRect){lw - 46.0f, 0.0f, 46.0f, 38.0f}, &close_clk);

    if (min_clk) aron_ctx_minimize(ui);
    if (max_clk) aron_ctx_toggle_maximize(ui);
    if (close_clk) aron_ctx_close(ui);

    aron_layout_end_node(ui->active_tree); /* __tb_caps */
    aron_ctx_register_titlebar(ui, 38.0f, min_b, max_b, close_b);
    aron_layout_end_node(ui->active_tree); /* __titlebar */
}

void aron_card_begin(AronCtx *ui, const char *id, const AronBoxCfg *opt_cfg) {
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
    cfg.padding = ARON_PAD(16.0f);
    cfg.gap = 10.0f;
    cfg.bg = th->layer_card;
    cfg.border = th->border_card;
    cfg.border_width = 1.0f;
    cfg.radius = th->radius_lg;
    cfg.shadow = !th->dark;

    if (opt_cfg != NULL) {
        cfg = *opt_cfg;
        if (cfg.id == NULL) cfg.id = id;
        if (cfg.bg.a == 0u) cfg.bg = th->layer_card;
        if (cfg.border.a == 0u && cfg.border_width == 0.0f) {
            cfg.border = th->border_card;
            cfg.border_width = 1.0f;
        }
        if (cfg.radius <= 0.0f) cfg.radius = th->radius_lg;
        if (cfg.padding.top == 0.0f && cfg.padding.right == 0.0f &&
            cfg.padding.bottom == 0.0f && cfg.padding.left == 0.0f) {
            cfg.padding = ARON_PAD(16.0f);
        }
    }

    aron_layout_begin_node(ui->active_tree, aron_ctx_make_id(ui, NULL), &cfg);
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

void aron_label(AronCtx *ui, const char *text, AronFontRole role, AronColor opt_color) {
    if (ui == NULL || ui->active_tree == NULL) {
        return;
    }
    const AronTheme *th = aron_get_theme(ui);
    AronColor col = opt_color;
    if (col.a == 0u) {
        col = (role == ARON_FONT_CAPTION) ? th->text_secondary : th->text_primary;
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
        .padding = ARON_PAD_XY(10.0f, 3.0f),
        .radius = th->radius_pill,
        .bg = bg,
        .border = border,
        .border_width = 1.0f
    });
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

    const char *glyph = "i";
    if (tone == ARON_TONE_OK) glyph = "\xE2\x9C\x93"; /* checkmark */
    else if (tone == ARON_TONE_WARN) glyph = "!";
    else if (tone == ARON_TONE_ERR) glyph = "\xC3\x97"; /* x */

    aron_layout_begin_node(ui->active_tree, aron_ctx_make_id(ui, NULL), &(AronBoxCfg){
        .dir = ARON_DIR_ROW,
        .width = ARON_GROW(1.0f),
        .height = ARON_FIT(),
        .align = ARON_ALIGN_CENTER,
        .padding = ARON_PAD_XY(14.0f, 10.0f),
        .gap = 10.0f,
        .radius = th->radius_md,
        .bg = bg,
        .border = border,
        .border_width = 1.0f
    });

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
            gp->fg = aron_rgb(255u, 255u, 255u);
            gp->glyph = glyph;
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
            st->val_t += ui->dt_sec * 0.85f;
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
    float nav_w = width > 0.0f ? width : 200.0f;

    AronLayoutNode *nav = aron_layout_begin_node(ui->active_tree, aron_ctx_make_id(ui, NULL), &(AronBoxCfg){
        .id = id,
        .dir = ARON_DIR_COL,
        .width = ARON_FIXED(nav_w),
        .height = ARON_GROW(1.0f),
        .padding = ARON_PAD(8.0f),
        .gap = 4.0f,
        .bg = th->layer_subtle
    });
    if (nav != NULL) {
        AronBorderLinePaint *edge = (AronBorderLinePaint *)aron_arena_alloc(
            &ui->frame_arena, sizeof(AronBorderLinePaint), _Alignof(AronBorderLinePaint));
        if (edge != NULL) {
            edge->edge = 1;
            edge->color = th->divider;
            nav->paint_fn = aron__paint_edge_line;
            nav->paint_data = edge;
        }
    }
}

bool aron_nav_item(AronCtx *ui, const char *label, bool selected) {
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
    bool pressed = hovered && ui->mouse_down[0];
    bool clicked = (st != NULL) && aron_ctx_clicked(ui, id, prev, is_ov);
    bool focused = aron_ctx_has_focus(ui, id);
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

    AronColor idle_bg = aron_rgba(th->control_bg.r, th->control_bg.g, th->control_bg.b, 0u);
    AronColor hov_bg = pressed ? th->control_press : th->control_hover;
    AronColor base = aron_color_lerp(idle_bg, hov_bg, ht);
    AronColor sel_bg = th->dark
        ? aron_rgba(255u, 255u, 255u, 18u)
        : aron_rgba(0u, 0u, 0u, 12u);
    AronColor bg = aron_color_lerp(base, sel_bg, sel_t);

    aron_layout_begin_node(ui->active_tree, id, &(AronBoxCfg){
        .id = lbl[0] ? lbl : NULL,
        .dir = ARON_DIR_ROW,
        .width = ARON_GROW(1.0f),
        .height = ARON_FIXED(36.0f),
        .align = ARON_ALIGN_CENTER,
        .padding = ARON_PAD_XY(10.0f, 0.0f),
        .gap = 10.0f,
        .radius = th->radius_md,
        .bg = bg,
        .border = focused ? th->border_focus : (AronColor){0},
        .border_width = focused ? 1.5f : 0.0f
    });

    /* Win11 left accent pill indicator */
    AronColor pill_col = aron_rgba(th->accent.r, th->accent.g, th->accent.b, 0u);
    pill_col = aron_color_lerp(pill_col, th->accent, sel_t);
    aron_layout_begin_node(ui->active_tree, aron_ctx_make_id(ui, NULL), &(AronBoxCfg){
        .width = ARON_FIXED(3.0f),
        .height = ARON_FIXED(16.0f),
        .radius = 1.5f,
        .bg = pill_col
    });
    aron_layout_end_node(ui->active_tree);

    aron_layout_add_text_node(ui->active_tree, aron_ctx_make_id(ui, NULL),
                              selected ? ARON_FONT_BODY_BOLD : ARON_FONT_BODY,
                              lbl, selected ? th->text_primary : th->text_secondary,
                              ARON_TEXT_ALIGN_LEFT, false, NULL);
    aron_layout_end_node(ui->active_tree);

    aron_ctx_set_last_widget(ui, id, prev, is_ov);
    return clicked;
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
    aron_push_id(ui, (id && id[0]) ? id : "__tabs");
    bool is_ov = aron_ctx_in_overlay(ui);
    int cur = (selected_idx != NULL) ? *selected_idx : 0;
    bool changed = false;

    aron_layout_begin_node(ui->active_tree, aron_ctx_make_id(ui, NULL), &(AronBoxCfg){
        .id = id,
        .dir = ARON_DIR_ROW,
        .width = ARON_FIT(),
        .height = ARON_FIT(),
        .align = ARON_ALIGN_CENTER,
        .padding = ARON_PAD(3.0f),
        .gap = 2.0f,
        .radius = th->radius_md,
        .bg = th->layer_subtle,
        .border = th->border_card,
        .border_width = 1.0f
    });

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
        AronColor hov_fill = aron_color_lerp(
            aron_rgba(th->control_hover.r, th->control_hover.g, th->control_hover.b, 0u),
            th->control_hover, ht);

        AronLayoutNode *tbtn = aron_layout_begin_node(ui->active_tree, tid, &(AronBoxCfg){
            .id = lbl[0] ? lbl : NULL,
            .dir = ARON_DIR_ROW,
            .width = ARON_FIT(),
            .height = ARON_FIT(),
            .align = ARON_ALIGN_CENTER,
            .padding = ARON_PAD_XY(14.0f, 6.0f),
            .radius = th->radius_sm,
            .bg = is_sel ? th->layer_card : hov_fill,
            .border = focused ? th->border_focus : (is_sel ? th->border_card : (AronColor){0}),
            .border_width = (focused || is_sel) ? 1.0f : 0.0f,
            .shadow = is_sel && !th->dark
        });
        if (tbtn != NULL && is_sel) {
            AronTabBarPaint *tp = (AronTabBarPaint *)aron_arena_alloc(
                &ui->frame_arena, sizeof(AronTabBarPaint), _Alignof(AronTabBarPaint));
            if (tp != NULL) {
                tp->active = true;
                tp->indicator = th->accent;
                tbtn->paint_fn = aron__paint_tab_indicator;
                tbtn->paint_data = tp;
            }
        }

        aron_layout_add_text_node(ui->active_tree, aron_ctx_make_id(ui, NULL),
                                  is_sel ? ARON_FONT_BODY_BOLD : ARON_FONT_BODY,
                                  lbl, is_sel ? th->text_primary : th->text_secondary,
                                  ARON_TEXT_ALIGN_CENTER, false, NULL);
        aron_layout_end_node(ui->active_tree);

        aron_ctx_set_last_widget(ui, tid, prev, is_ov);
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
