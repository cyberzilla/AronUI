#include "core/aron_internal.h"
#include "aronui/aron_widgets.h"

#include <stdio.h>
#include <string.h>

typedef struct AronTogglePaint {
    float t;
    AronColor knob;
} AronTogglePaint;

typedef struct AronSliderPaint {
    float frac;
    bool active;
    AronColor track;
    AronColor fill;
    AronColor thumb_outer;
    AronColor thumb_inner;
} AronSliderPaint;

typedef struct AronCheckPaint {
    float val_t;
    AronColor fg;
} AronCheckPaint;

typedef struct AronRadioPaint {
    float val_t;
    AronColor inner;
} AronRadioPaint;

typedef struct AronSpinPaint {
    AronColor divider;
} AronSpinPaint;

static void aron__paint_checkbox_mark(AronCtx *ui, const AronLayoutNode *node,
                                      AronCmdList *cmds, void *data) {
    (void)ui;
    const AronCheckPaint *p = (const AronCheckPaint *)data;
    if (node == NULL || cmds == NULL || p == NULL || p->val_t <= 0.15f) {
        return;
    }
    AronRect b = node->bounds;
    AronColor col = p->fg;
    col.a = (uint8_t)((float)col.a * p->val_t);
    /* Crisp vector checkmark */
    float x0 = b.x + b.w * 0.24f;
    float y0 = b.y + b.h * 0.52f;
    float x1 = b.x + b.w * 0.43f;
    float y1 = b.y + b.h * 0.72f;
    float x2 = b.x + b.w * 0.77f;
    float y2 = b.y + b.h * 0.30f;
    aron_cmd_push_line(cmds, x0, y0, x1, y1, 1.9f, col);
    aron_cmd_push_line(cmds, x1, y1, x2, y2, 1.9f, col);
}

static void aron__paint_toggle_knob(AronCtx *ui, const AronLayoutNode *node,
                                    AronCmdList *cmds, void *data) {
    (void)ui;
    const AronTogglePaint *p = (const AronTogglePaint *)data;
    if (node == NULL || cmds == NULL || p == NULL) {
        return;
    }
    AronRect b = node->bounds;
    float knob_d = b.h - 5.0f;
    if (knob_d < 8.0f) knob_d = 8.0f;
    float min_x = b.x + 2.5f;
    float max_x = b.x + b.w - 2.5f - knob_d;
    float kx = min_x + (max_x - min_x) * p->t;

    AronCmdRect rc;
    memset(&rc, 0, sizeof(rc));
    rc.bounds = (AronRect){kx, b.y + 2.5f, knob_d, knob_d};
    rc.radius = knob_d * 0.5f;
    rc.color = p->knob;
    rc.shadow_size = 2.0f;
    rc.shadow_color = aron_rgba(0u, 0u, 0u, 45u);
    aron_cmd_push_rect(cmds, &rc);
}

static void aron__paint_radio_dot(AronCtx *ui, const AronLayoutNode *node,
                                  AronCmdList *cmds, void *data) {
    (void)ui;
    const AronRadioPaint *p = (const AronRadioPaint *)data;
    if (node == NULL || cmds == NULL || p == NULL || p->val_t <= 0.05f) {
        return;
    }
    AronRect b = node->bounds;
    float d = 8.0f * p->val_t;
    AronCmdRect rc;
    memset(&rc, 0, sizeof(rc));
    rc.bounds = (AronRect){
        b.x + (b.w - d) * 0.5f,
        b.y + (b.h - d) * 0.5f,
        d,
        d
    };
    rc.radius = d * 0.5f;
    rc.color = p->inner;
    aron_cmd_push_rect(cmds, &rc);
}

static void aron__paint_slider(AronCtx *ui, const AronLayoutNode *node,
                               AronCmdList *cmds, void *data) {
    (void)ui;
    const AronSliderPaint *p = (const AronSliderPaint *)data;
    if (node == NULL || cmds == NULL || p == NULL) {
        return;
    }
    AronRect b = node->bounds;
    float pad = 8.0f;
    float track_w = b.w - pad * 2.0f;
    if (track_w < 1.0f) track_w = 1.0f;
    float track_x = b.x + pad;
    float cy = b.y + b.h * 0.5f;
    float track_h = 5.0f;

    AronCmdRect tr;
    memset(&tr, 0, sizeof(tr));
    tr.bounds = (AronRect){track_x, cy - track_h * 0.5f, track_w, track_h};
    tr.radius = track_h * 0.5f;
    tr.color = p->track;
    aron_cmd_push_rect(cmds, &tr);

    float fill_w = track_w * p->frac;
    if (fill_w > 0.5f) {
        AronCmdRect fl;
        memset(&fl, 0, sizeof(fl));
        fl.bounds = (AronRect){track_x, cy - track_h * 0.5f, fill_w, track_h};
        fl.radius = track_h * 0.5f;
        fl.color = p->fill;
        aron_cmd_push_rect(cmds, &fl);
    }

    float thumb_d = p->active ? 18.0f : 16.0f;
    float tx = track_x + fill_w - thumb_d * 0.5f;
    AronCmdRect th_out;
    memset(&th_out, 0, sizeof(th_out));
    th_out.bounds = (AronRect){tx, cy - thumb_d * 0.5f, thumb_d, thumb_d};
    th_out.radius = thumb_d * 0.5f;
    th_out.color = p->thumb_outer;
    th_out.border_color = p->thumb_inner;
    th_out.border_width = p->active ? 3.5f : 2.5f;
    aron_cmd_push_rect(cmds, &th_out);
}

static void aron__paint_spin_dividers(AronCtx *ui, const AronLayoutNode *node,
                                      AronCmdList *cmds, void *data) {
    (void)ui;
    const AronSpinPaint *p = (const AronSpinPaint *)data;
    if (node == NULL || cmds == NULL || p == NULL || node->bounds.w < 60.0f) {
        return;
    }
    AronRect b = node->bounds;
    aron_cmd_push_line(cmds, b.x + 29.0f, b.y + 1.0f, b.x + 29.0f, b.y + b.h - 1.0f, 1.0f, p->divider);
    aron_cmd_push_line(cmds, b.x + b.w - 29.0f, b.y + 1.0f, b.x + b.w - 29.0f, b.y + b.h - 1.0f, 1.0f, p->divider);
}

bool aron_button(AronCtx *ui, const char *label, const AronBtnCfg *opt_cfg) {
    if (ui == NULL || ui->active_tree == NULL) {
        return false;
    }
    const AronTheme *th = aron_get_theme(ui);
    AronBtnCfg cfg = {ARON_BTN_SECONDARY, 0.0f, 0.0f, false, ARON_ICON_NONE};
    if (opt_cfg != NULL) {
        cfg = *opt_cfg;
    }

    const char *lbl = (label != NULL) ? label : "";
    AronId id = aron_ctx_make_id(ui, lbl[0] ? lbl : NULL);
    bool is_new = false;
    AronWidgetState *st = aron_state_get(&ui->state_store, id, ui->frame_index, &is_new);
    bool is_ov = aron_ctx_in_overlay(ui);
    if (!cfg.disabled) {
        aron_ctx_register_focusable(ui, id);
    }

    AronRect prev = (st != NULL) ? st->prev_bounds : (AronRect){0};
    bool hovered = (!cfg.disabled && st != NULL) && aron_ctx_hovered(ui, id, prev, is_ov);
    bool pressed = hovered && ui->mouse_down[0];
    bool clicked = (!cfg.disabled && st != NULL) && aron_ctx_clicked(ui, id, prev, is_ov);
    bool focused = !cfg.disabled && aron_ctx_has_focus(ui, id);
    bool show_ring = !cfg.disabled && aron_ctx_show_focus_ring(ui, id);
    if (ui->input_active && focused && (ui->key_pressed[ARON_KEY_ENTER] || ui->key_pressed[ARON_KEY_SPACE])) {
        clicked = true;
    }
    if (hovered) {
        aron_ctx_set_cursor(ui, ARON_CURSOR_HAND);
    }
    if (clicked) {
        aron_ctx_set_focus(ui, id);
        aron_ctx_request_relayout(ui);
    }

    float ht = hovered ? 1.0f : 0.0f;
    float pt = pressed ? 1.0f : 0.0f;
    if (st != NULL) {
        if (is_new) {
            st->hover_t = ht;
            st->press_t = pt;
        } else {
            bool ah = false, ap = false;
            st->hover_t = aron_anim_step(st->hover_t, ht, 16.0f, ui->dt_sec, &ah);
            st->press_t = aron_anim_step(st->press_t, pt, 20.0f, ui->dt_sec, &ap);
            ht = st->hover_t;
            pt = st->press_t;
            if (ah || ap) aron_ctx_mark_animating(ui);
        }
    }

    AronColor bg = th->control_bg;
    AronColor fg = th->text_primary;
    AronColor border = th->border_control;
    float bw = 1.0f;

    bool navbar_pill = (ui->in_titlebar && ui->theme_style != ARON_STYLE_FLUENT &&
                        cfg.kind != ARON_BTN_PRIMARY && cfg.kind != ARON_BTN_DANGER_OUTLINE);

    if (cfg.disabled) {
        bg = th->layer_subtle;
        fg = th->text_disabled;
        border = th->divider;
    } else if (navbar_pill) {
        /* Translucent pill button on colored accent title bars */
        bg = aron_color_lerp(aron_rgba(0u, 0u, 0u, 36u), aron_rgba(0u, 0u, 0u, 70u), ht);
        if (pressed) bg = aron_rgba(0u, 0u, 0u, 90u);
        fg = th->titlebar_fg;
        border = aron_rgba(255u, 255u, 255u, 64u);
    } else if (cfg.kind == ARON_BTN_PRIMARY) {
        bg = aron_color_lerp(th->accent, th->accent_hover, ht);
        bg = aron_color_lerp(bg, th->accent_press, pt);
        fg = th->text_on_accent;
        border = bg;
    } else if (cfg.kind == ARON_BTN_SUBTLE) {
        AronColor trans = aron_rgba(th->control_hover.r, th->control_hover.g, th->control_hover.b, 0u);
        bg = aron_color_lerp(trans, th->control_hover, ht);
        bg = aron_color_lerp(bg, th->control_press, pt);
        border = (AronColor){0};
        bw = 0.0f;
    } else if (cfg.kind == ARON_BTN_DANGER_OUTLINE) {
        AronColor trans = aron_rgba(th->err_bg.r, th->err_bg.g, th->err_bg.b, 0u);
        bg = aron_color_lerp(trans, th->err_fg, ht);
        fg = aron_color_lerp(th->err_fg, aron_rgb(255u, 255u, 255u), ht);
        border = th->err_fg;
    } else {
        bg = aron_color_lerp(th->control_bg, th->control_hover, ht);
        bg = aron_color_lerp(bg, th->control_press, pt);
        border = th->border_control;
    }

    if (show_ring) {
        border = navbar_pill ? aron_rgb(255u, 255u, 255u) : th->border_focus;
        bw = 1.0f;
    }

    float def_h = (ui->in_titlebar && (ui->titlebar_kind == ARON_TITLEBAR_COMPACT ||
                                       ui->titlebar_kind == ARON_TITLEBAR_TOOLBOX))
                      ? 26.0f
                      : (ui->in_titlebar ? 28.0f : 32.0f);
    float btn_h = (cfg.height > 0.0f) ? cfg.height : def_h;
    bool has_icon = (cfg.icon != ARON_ICON_NONE);
    bool has_lbl = (lbl[0] != '\0');
    float pad_x = (has_icon && !has_lbl) ? 8.0f : (ui->in_titlebar ? 10.0f : 13.0f);

    aron_layout_begin_node(ui->active_tree, id, &(AronBoxCfg){
        .id = has_lbl ? lbl : NULL,
        .dir = ARON_DIR_ROW,
        .width = (cfg.width > 0.0f) ? ARON_FIXED(cfg.width) : ARON_FIT(),
        .height = ARON_FIXED(btn_h),
        .justify = ARON_JUSTIFY_CENTER,
        .align = ARON_ALIGN_CENTER,
        .padding = ARON_PAD_XY(pad_x, 0.0f),
        .gap = (has_icon && has_lbl) ? 7.0f : 0.0f,
        .radius = th->btn_radius,
        .bg = bg,
        .border = border,
        .border_width = bw,
        .shadow = (!cfg.disabled && cfg.kind == ARON_BTN_PRIMARY && !th->dark)
    });
    if (has_icon) {
        aron_icon(ui, cfg.icon, ui->in_titlebar ? 13.0f : 14.0f, fg);
    }
    if (has_lbl) {
        aron_layout_add_text_node(ui->active_tree, aron_ctx_make_id(ui, NULL),
                                  cfg.kind == ARON_BTN_PRIMARY ? ARON_FONT_BODY_BOLD : ARON_FONT_BODY,
                                  lbl, fg, ARON_TEXT_ALIGN_CENTER, false, NULL);
    }
    aron_layout_end_node(ui->active_tree);

    aron_ctx_set_last_widget(ui, id, prev, is_ov);
    return clicked;
}

bool aron_checkbox(AronCtx *ui, const char *label, bool *checked) {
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
    if (ui->input_active && focused && (ui->key_pressed[ARON_KEY_SPACE] || ui->key_pressed[ARON_KEY_ENTER])) {
        clicked = true;
    }
    if (hovered) aron_ctx_set_cursor(ui, ARON_CURSOR_HAND);

    bool val = (checked != NULL) ? *checked : false;
    bool changed = false;
    if (clicked) {
        aron_ctx_set_focus(ui, id);
        if (checked != NULL) {
            *checked = !*checked;
            val = *checked;
            changed = true;
            aron_ctx_request_relayout(ui);
        }
    }

    float ht = hovered ? 1.0f : 0.0f;
    float vt = val ? 1.0f : 0.0f;
    if (st != NULL) {
        if (is_new) {
            st->hover_t = ht;
            st->val_t = vt;
        } else {
            bool ah = false, av = false;
            st->hover_t = aron_anim_step(st->hover_t, ht, 16.0f, ui->dt_sec, &ah);
            st->val_t = aron_anim_step(st->val_t, vt, 18.0f, ui->dt_sec, &av);
            ht = st->hover_t;
            vt = st->val_t;
            if (ah || av) aron_ctx_mark_animating(ui);
        }
    }

    AronColor box_bg = aron_color_lerp(
        aron_color_lerp(th->layer_card, th->control_hover, ht),
        th->accent, vt);
    AronColor box_border = aron_color_lerp(th->border_control, th->accent, vt);
    if (show_ring) box_border = th->border_focus;

    aron_layout_begin_node(ui->active_tree, id, &(AronBoxCfg){
        .id = lbl[0] ? lbl : NULL,
        .dir = ARON_DIR_ROW,
        .width = ARON_FIT(),
        .height = ARON_FIT(),
        .align = ARON_ALIGN_CENTER,
        .padding = ARON_PAD_XY(2.0f, 3.0f),
        .gap = 8.0f
    });

    AronLayoutNode *box = aron_layout_begin_node(ui->active_tree, aron_ctx_make_id(ui, NULL), &(AronBoxCfg){
        .width = ARON_FIXED(18.0f),
        .height = ARON_FIXED(18.0f),
        .radius = 3.5f,
        .bg = box_bg,
        .border = box_border,
        .border_width = 1.0f
    });
    if (box != NULL) {
        AronCheckPaint *cp = (AronCheckPaint *)aron_arena_alloc(
            &ui->frame_arena, sizeof(AronCheckPaint), _Alignof(AronCheckPaint));
        if (cp != NULL) {
            cp->val_t = vt;
            cp->fg = th->text_on_accent;
            box->paint_fn = aron__paint_checkbox_mark;
            box->paint_data = cp;
        }
    }
    aron_layout_end_node(ui->active_tree);

    if (lbl[0] != '\0') {
        aron_layout_add_text_node(ui->active_tree, aron_ctx_make_id(ui, NULL),
                                  ARON_FONT_BODY, lbl, th->text_primary,
                                  ARON_TEXT_ALIGN_LEFT, false, NULL);
    }
    aron_layout_end_node(ui->active_tree);

    aron_ctx_set_last_widget(ui, id, prev, is_ov);
    return changed;
}

bool aron_toggle_switch(AronCtx *ui, const char *label, bool *on) {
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
    if (ui->input_active && focused && (ui->key_pressed[ARON_KEY_SPACE] || ui->key_pressed[ARON_KEY_ENTER])) {
        clicked = true;
    }
    if (hovered) aron_ctx_set_cursor(ui, ARON_CURSOR_HAND);

    bool val = (on != NULL) ? *on : false;
    bool changed = false;
    if (clicked) {
        aron_ctx_set_focus(ui, id);
        if (on != NULL) {
            *on = !*on;
            val = *on;
            changed = true;
            aron_ctx_request_relayout(ui);
        }
    }

    float ht = hovered ? 1.0f : 0.0f;
    float vt = val ? 1.0f : 0.0f;
    if (st != NULL) {
        if (is_new) {
            st->hover_t = ht;
            st->val_t = vt;
        } else {
            bool ah = false, av = false;
            st->hover_t = aron_anim_step(st->hover_t, ht, 16.0f, ui->dt_sec, &ah);
            st->val_t = aron_anim_step(st->val_t, vt, 18.0f, ui->dt_sec, &av);
            ht = st->hover_t;
            vt = st->val_t;
            if (ah || av) aron_ctx_mark_animating(ui);
        }
    }

    AronColor off_base = th->dark ? aron_rgb(72u, 85u, 92u) : aron_rgb(197u, 207u, 217u);
    AronColor track_off = aron_color_lerp(off_base, th->control_hover, ht * 0.4f);
    AronColor track_bg = aron_color_lerp(track_off, th->accent, vt);
    AronColor track_border = show_ring ? th->border_focus : aron_color_lerp(track_off, th->accent, vt);

    aron_layout_begin_node(ui->active_tree, id, &(AronBoxCfg){
        .id = lbl[0] ? lbl : NULL,
        .dir = ARON_DIR_ROW,
        .width = ARON_FIT(),
        .height = ARON_FIT(),
        .align = ARON_ALIGN_CENTER,
        .padding = ARON_PAD_XY(2.0f, 3.0f),
        .gap = 10.0f
    });

    AronLayoutNode *track = aron_layout_begin_node(ui->active_tree, aron_ctx_make_id(ui, NULL), &(AronBoxCfg){
        .width = ARON_FIXED(38.0f),
        .height = ARON_FIXED(21.0f),
        .radius = 10.5f,
        .bg = track_bg,
        .border = track_border,
        .border_width = show_ring ? 1.0f : 0.0f
    });
    if (track != NULL) {
        AronTogglePaint *tp = (AronTogglePaint *)aron_arena_alloc(
            &ui->frame_arena, sizeof(AronTogglePaint), _Alignof(AronTogglePaint));
        if (tp != NULL) {
            tp->t = vt;
            tp->knob = aron_rgb(255u, 255u, 255u);
            track->paint_fn = aron__paint_toggle_knob;
            track->paint_data = tp;
        }
    }
    aron_layout_end_node(ui->active_tree);

    if (lbl[0] != '\0') {
        aron_layout_add_text_node(ui->active_tree, aron_ctx_make_id(ui, NULL),
                                  ARON_FONT_BODY, lbl, th->text_primary,
                                  ARON_TEXT_ALIGN_LEFT, false, NULL);
    }
    aron_layout_end_node(ui->active_tree);

    aron_ctx_set_last_widget(ui, id, prev, is_ov);
    return changed;
}

bool aron_radio_button(AronCtx *ui, const char *group_id, const char *label,
                       int option_val, int *selected_val) {
    if (ui == NULL || ui->active_tree == NULL) {
        return false;
    }
    const AronTheme *th = aron_get_theme(ui);
    aron_push_id(ui, (group_id && group_id[0]) ? group_id : "__radio");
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
    if (ui->input_active && focused && (ui->key_pressed[ARON_KEY_SPACE] || ui->key_pressed[ARON_KEY_ENTER])) {
        clicked = true;
    }
    if (hovered) aron_ctx_set_cursor(ui, ARON_CURSOR_HAND);

    bool changed = false;
    if (clicked) {
        aron_ctx_set_focus(ui, id);
        if (selected_val != NULL && *selected_val != option_val) {
            *selected_val = option_val;
            changed = true;
            aron_ctx_request_relayout(ui);
        }
    }
    bool sel = (selected_val != NULL && *selected_val == option_val);

    float ht = hovered ? 1.0f : 0.0f;
    float vt = sel ? 1.0f : 0.0f;
    if (st != NULL) {
        if (is_new) {
            st->hover_t = ht;
            st->val_t = vt;
        } else {
            bool ah = false, av = false;
            st->hover_t = aron_anim_step(st->hover_t, ht, 16.0f, ui->dt_sec, &ah);
            st->val_t = aron_anim_step(st->val_t, vt, 18.0f, ui->dt_sec, &av);
            ht = st->hover_t;
            vt = st->val_t;
            if (ah || av) aron_ctx_mark_animating(ui);
        }
    }

    AronColor ring_bg = aron_color_lerp(
        aron_color_lerp(th->layer_card, th->control_hover, ht),
        th->accent, vt);
    AronColor ring_border = aron_color_lerp(th->border_control, th->accent, vt);
    if (show_ring) ring_border = th->border_focus;

    aron_layout_begin_node(ui->active_tree, id, &(AronBoxCfg){
        .id = lbl[0] ? lbl : NULL,
        .dir = ARON_DIR_ROW,
        .width = ARON_FIT(),
        .height = ARON_FIT(),
        .align = ARON_ALIGN_CENTER,
        .padding = ARON_PAD_XY(2.0f, 3.0f),
        .gap = 8.0f
    });

    AronLayoutNode *ring = aron_layout_begin_node(ui->active_tree, aron_ctx_make_id(ui, NULL), &(AronBoxCfg){
        .width = ARON_FIXED(18.0f),
        .height = ARON_FIXED(18.0f),
        .radius = 9.0f,
        .bg = ring_bg,
        .border = ring_border,
        .border_width = 1.0f
    });
    if (ring != NULL) {
        AronRadioPaint *rp = (AronRadioPaint *)aron_arena_alloc(
            &ui->frame_arena, sizeof(AronRadioPaint), _Alignof(AronRadioPaint));
        if (rp != NULL) {
            rp->val_t = vt;
            rp->inner = th->text_on_accent;
            ring->paint_fn = aron__paint_radio_dot;
            ring->paint_data = rp;
        }
    }
    aron_layout_end_node(ui->active_tree);

    if (lbl[0] != '\0') {
        aron_layout_add_text_node(ui->active_tree, aron_ctx_make_id(ui, NULL),
                                  ARON_FONT_BODY, lbl, th->text_primary,
                                  ARON_TEXT_ALIGN_LEFT, false, NULL);
    }
    aron_layout_end_node(ui->active_tree);

    aron_ctx_set_last_widget(ui, id, prev, is_ov);
    aron_pop_id(ui);
    return changed;
}

bool aron_slider(AronCtx *ui, const char *id_str, float min_v, float max_v, float *val) {
    if (ui == NULL || ui->active_tree == NULL) {
        return false;
    }
    const AronTheme *th = aron_get_theme(ui);
    AronId id = aron_ctx_make_id(ui, id_str);
    bool is_new = false;
    AronWidgetState *st = aron_state_get(&ui->state_store, id, ui->frame_index, &is_new);
    bool is_ov = aron_ctx_in_overlay(ui);
    aron_ctx_register_focusable(ui, id);

    if (max_v <= min_v) max_v = min_v + 1.0f;

    AronRect prev = (st != NULL) ? st->prev_bounds : (AronRect){0};
    bool hovered = (st != NULL) && aron_ctx_hovered(ui, id, prev, is_ov);
    bool focused = aron_ctx_has_focus(ui, id);
    bool show_ring = aron_ctx_show_focus_ring(ui, id);
    if (hovered) aron_ctx_set_cursor(ui, ARON_CURSOR_HAND);

    if (ui->input_active && ui->mouse_pressed[0] && hovered) {
        ui->active_drag_id = id;
        aron_ctx_set_focus(ui, id);
    }
    bool dragging = (ui->input_active && ui->active_drag_id == id && ui->mouse_down[0] && prev.w > 0.0f);

    bool changed = false;
    float cur = (val != NULL) ? *val : min_v;
    if (cur < min_v) cur = min_v;
    if (cur > max_v) cur = max_v;

    if (dragging) {
        float pad = 8.0f;
        float track_w = prev.w - pad * 2.0f;
        if (track_w < 1.0f) track_w = 1.0f;
        float t = (ui->mouse_pos.x - (prev.x + pad)) / track_w;
        if (t < 0.0f) t = 0.0f;
        if (t > 1.0f) t = 1.0f;
        float next_v = min_v + t * (max_v - min_v);
        if (val != NULL && next_v != *val) {
            *val = next_v;
            cur = next_v;
            changed = true;
            aron_ctx_request_relayout(ui);
        }
    } else if (ui->input_active && focused) {
        float step = (max_v - min_v) * 0.05f;
        float next_v = cur;
        if (ui->key_pressed[ARON_KEY_LEFT] || ui->key_pressed[ARON_KEY_DOWN]) next_v -= step;
        if (ui->key_pressed[ARON_KEY_RIGHT] || ui->key_pressed[ARON_KEY_UP]) next_v += step;
        if (next_v < min_v) next_v = min_v;
        if (next_v > max_v) next_v = max_v;
        if (val != NULL && next_v != *val) {
            *val = next_v;
            cur = next_v;
            changed = true;
            aron_ctx_request_relayout(ui);
        }
    }

    float target_frac = (cur - min_v) / (max_v - min_v);
    if (target_frac < 0.0f) target_frac = 0.0f;
    if (target_frac > 1.0f) target_frac = 1.0f;

    float ht = (hovered || dragging) ? 1.0f : 0.0f;
    float vt = target_frac;
    if (st != NULL) {
        if (is_new) {
            st->hover_t = ht;
            st->val_t = vt;
        } else {
            bool ah = false, av = false;
            st->hover_t = aron_anim_step(st->hover_t, ht, 16.0f, ui->dt_sec, &ah);
            if (dragging) {
                st->val_t = vt;
            } else {
                st->val_t = aron_anim_step(st->val_t, vt, 20.0f, ui->dt_sec, &av);
            }
            vt = st->val_t;
            if (ah || av) aron_ctx_mark_animating(ui);
        }
    }

    AronLayoutNode *node = aron_layout_begin_node(ui->active_tree, id, &(AronBoxCfg){
        .id = id_str,
        .width = ARON_GROW(1.0f),
        .height = ARON_FIXED(28.0f),
        .border = show_ring ? th->border_focus : (AronColor){0},
        .border_width = show_ring ? 1.0f : 0.0f,
        .radius = th->btn_radius
    });
    if (node != NULL) {
        AronSliderPaint *sp = (AronSliderPaint *)aron_arena_alloc(
            &ui->frame_arena, sizeof(AronSliderPaint), _Alignof(AronSliderPaint));
        if (sp != NULL) {
            sp->frac = vt;
            sp->active = hovered || dragging;
            sp->track = th->dark ? aron_rgb(56u, 68u, 74u) : aron_rgb(220u, 227u, 236u);
            sp->fill = th->accent;
            sp->thumb_outer = th->layer_card;
            sp->thumb_inner = th->accent;
            node->paint_fn = aron__paint_slider;
            node->paint_data = sp;
        }
    }
    aron_layout_end_node(ui->active_tree);

    aron_ctx_set_last_widget(ui, id, prev, is_ov);
    return changed;
}

bool aron_number_spin(AronCtx *ui, const char *id_str, int min_v, int max_v, int step, int *val) {
    if (ui == NULL || ui->active_tree == NULL) {
        return false;
    }
    const AronTheme *th = aron_get_theme(ui);
    if (max_v < min_v) max_v = min_v;
    if (step <= 0) step = 1;

    AronId id = aron_ctx_make_id(ui, id_str);
    AronWidgetState *st = aron_state_get(&ui->state_store, id, ui->frame_index, NULL);
    bool is_ov = aron_ctx_in_overlay(ui);
    aron_ctx_register_focusable(ui, id);

    AronRect prev = (st != NULL) ? st->prev_bounds : (AronRect){0};
    bool focused = aron_ctx_has_focus(ui, id);
    bool show_ring = aron_ctx_show_focus_ring(ui, id);

    aron_push_id(ui, (id_str && id_str[0]) ? id_str : "__spin");
    AronId dec_id = aron_ctx_make_id(ui, "__dec");
    AronId inc_id = aron_ctx_make_id(ui, "__inc");
    AronWidgetState *dec_st = aron_state_get(&ui->state_store, dec_id, ui->frame_index, NULL);
    AronWidgetState *inc_st = aron_state_get(&ui->state_store, inc_id, ui->frame_index, NULL);
    AronRect dec_prev = dec_st ? dec_st->prev_bounds : (AronRect){0};
    AronRect inc_prev = inc_st ? inc_st->prev_bounds : (AronRect){0};

    bool dec_hov = dec_st && aron_ctx_hovered(ui, dec_id, dec_prev, is_ov);
    bool inc_hov = inc_st && aron_ctx_hovered(ui, inc_id, inc_prev, is_ov);
    bool dec_clk = dec_st && aron_ctx_clicked(ui, dec_id, dec_prev, is_ov);
    bool inc_clk = inc_st && aron_ctx_clicked(ui, inc_id, inc_prev, is_ov);

    if (dec_hov || inc_hov) {
        aron_ctx_set_cursor(ui, ARON_CURSOR_HAND);
    }

    int cur = (val != NULL) ? *val : min_v;
    int next_v = cur;
    if (dec_clk || (ui->input_active && focused && (ui->key_pressed[ARON_KEY_DOWN] || ui->key_pressed[ARON_KEY_LEFT]))) {
        next_v -= step;
        aron_ctx_set_focus(ui, id);
    }
    if (inc_clk || (ui->input_active && focused && (ui->key_pressed[ARON_KEY_UP] || ui->key_pressed[ARON_KEY_RIGHT]))) {
        next_v += step;
        aron_ctx_set_focus(ui, id);
    }
    if (next_v < min_v) next_v = min_v;
    if (next_v > max_v) next_v = max_v;

    bool changed = false;
    if (val != NULL && next_v != *val) {
        *val = next_v;
        cur = next_v;
        changed = true;
        aron_ctx_request_relayout(ui);
    }

    char num_buf[32];
    (void)snprintf(num_buf, sizeof(num_buf), "%d", cur);

    AronLayoutNode *spin = aron_layout_begin_node(ui->active_tree, id, &(AronBoxCfg){
        .id = id_str,
        .dir = ARON_DIR_ROW,
        .width = ARON_FIXED(124.0f),
        .height = ARON_FIXED(33.0f),
        .align = ARON_ALIGN_CENTER,
        .padding = ARON_PAD(1.0f),
        .radius = th->btn_radius,
        .bg = th->layer_card,
        .border = show_ring ? th->border_focus : th->border_control,
        .border_width = 1.0f,
        .clip = true
    });
    if (spin != NULL) {
        AronSpinPaint *sp = (AronSpinPaint *)aron_arena_alloc(
            &ui->frame_arena, sizeof(AronSpinPaint), _Alignof(AronSpinPaint));
        if (sp != NULL) {
            sp->divider = th->border_control;
            spin->paint_fn = aron__paint_spin_dividers;
            spin->paint_data = sp;
        }
    }

    aron_layout_begin_node(ui->active_tree, dec_id, &(AronBoxCfg){
        .dir = ARON_DIR_ROW,
        .width = ARON_FIXED(28.0f),
        .height = ARON_FIXED(31.0f),
        .justify = ARON_JUSTIFY_CENTER,
        .align = ARON_ALIGN_CENTER,
        .bg = dec_hov ? th->control_hover : th->control_bg
    });
    aron_layout_add_text_node(ui->active_tree, aron_ctx_make_id(ui, NULL), ARON_FONT_BODY_BOLD,
                              "-", (cur > min_v) ? th->text_primary : th->text_disabled,
                              ARON_TEXT_ALIGN_CENTER, false, &(AronBoxCfg){ .width = ARON_GROW(1.0f) });
    aron_layout_end_node(ui->active_tree);

    aron_layout_begin_node(ui->active_tree, aron_ctx_make_id(ui, NULL), &(AronBoxCfg){
        .dir = ARON_DIR_ROW,
        .width = ARON_GROW(1.0f),
        .height = ARON_FIXED(31.0f),
        .justify = ARON_JUSTIFY_CENTER,
        .align = ARON_ALIGN_CENTER
    });
    aron_layout_add_text_node(ui->active_tree, aron_ctx_make_id(ui, NULL), ARON_FONT_BODY,
                              num_buf, th->text_primary, ARON_TEXT_ALIGN_CENTER, false,
                              &(AronBoxCfg){ .width = ARON_GROW(1.0f) });
    aron_layout_end_node(ui->active_tree);

    aron_layout_begin_node(ui->active_tree, inc_id, &(AronBoxCfg){
        .dir = ARON_DIR_ROW,
        .width = ARON_FIXED(28.0f),
        .height = ARON_FIXED(31.0f),
        .justify = ARON_JUSTIFY_CENTER,
        .align = ARON_ALIGN_CENTER,
        .bg = inc_hov ? th->control_hover : th->control_bg
    });
    aron_layout_add_text_node(ui->active_tree, aron_ctx_make_id(ui, NULL), ARON_FONT_BODY_BOLD,
                              "+", (cur < max_v) ? th->text_primary : th->text_disabled,
                              ARON_TEXT_ALIGN_CENTER, false, &(AronBoxCfg){ .width = ARON_GROW(1.0f) });
    aron_layout_end_node(ui->active_tree);

    aron_layout_end_node(ui->active_tree);
    aron_pop_id(ui);

    aron_ctx_set_last_widget(ui, id, prev, is_ov);
    return changed;
}
