#include "core/aron_internal.h"
#include "aronui/aron_widgets.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

typedef struct AronScrollbarPaint {
    float scroll_y;
    float max_scroll;
    float content_h;
    float alpha_t;
    float thickness;
    AronColor thumb_color;
} AronScrollbarPaint;

typedef struct AronChevronPaint {
    bool open;
    AronColor color;
} AronChevronPaint;

static AronColor aron__scale_alpha(AronColor c, float t) {
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    c.a = (uint8_t)lroundf((float)c.a * t);
    return c;
}

static void aron__calc_scrollbar_geom(AronRect b, float content_h, float scroll_y,
                                       float *out_track_y, float *out_thumb_y,
                                       float *out_thumb_h, float *out_travel) {
    float pad = 4.0f;
    float track_y = b.y + pad;
    float track_h = b.h - pad * 2.0f;
    if (track_h < 12.0f) track_h = 12.0f;
    float ratio = (content_h > 0.0f) ? (b.h / content_h) : 1.0f;
    if (ratio > 1.0f) ratio = 1.0f;
    float thumb_h = track_h * ratio;
    if (thumb_h < 24.0f) thumb_h = 24.0f;
    if (thumb_h > track_h) thumb_h = track_h;
    float travel = track_h - thumb_h;
    if (travel < 0.0f) travel = 0.0f;
    float max_scroll = content_h - b.h;
    float frac = (max_scroll > 0.5f) ? (scroll_y / max_scroll) : 0.0f;
    if (frac < 0.0f) frac = 0.0f;
    if (frac > 1.0f) frac = 1.0f;
    float thumb_y = track_y + travel * frac;
    if (out_track_y) *out_track_y = track_y;
    if (out_thumb_y) *out_thumb_y = thumb_y;
    if (out_thumb_h) *out_thumb_h = thumb_h;
    if (out_travel) *out_travel = travel;
}

static void aron__paint_scrollbar(AronCtx *ui, const AronLayoutNode *node,
                                  AronCmdList *cmds, void *data) {
    (void)ui;
    const AronScrollbarPaint *p = (const AronScrollbarPaint *)data;
    if (node == NULL || cmds == NULL || p == NULL || p->max_scroll <= 0.5f || p->alpha_t <= 0.02f) {
        return;
    }
    AronRect b = node->bounds;
    if (b.h < 20.0f || p->content_h <= 0.0f) {
        return;
    }
    float thumb_y = 0.0f, thumb_h = 0.0f;
    aron__calc_scrollbar_geom(b, p->content_h, p->scroll_y, NULL, &thumb_y, &thumb_h, NULL);

    float w = p->thickness > 0.5f ? p->thickness : 3.0f;
    AronCmdRect rc;
    memset(&rc, 0, sizeof(rc));
    rc.bounds = (AronRect){b.x + b.w - w - 3.5f, thumb_y, w, thumb_h};
    rc.radius = w * 0.5f;
    rc.color = aron__scale_alpha(p->thumb_color, p->alpha_t);
    aron_cmd_push_rect(cmds, &rc);
}

static void aron__paint_chevron(AronCtx *ui, const AronLayoutNode *node,
                                AronCmdList *cmds, void *data) {
    (void)ui;
    const AronChevronPaint *p = (const AronChevronPaint *)data;
    if (node == NULL || cmds == NULL || p == NULL) {
        return;
    }
    aron_cmd_push_icon(cmds, p->open ? ARON__ICON_CHEV_UP : ARON__ICON_CHEV_DOWN,
                       node->bounds, p->color);
}

static void aron__handle_scroll_input(AronCtx *ui, AronId id, AronWidgetState *st, bool is_new,
                                      AronRect prev, float view_h, float content_h, bool is_ov) {
    if (ui == NULL || st == NULL) return;
    float max_scroll = content_h - view_h;
    if (max_scroll < 0.0f) max_scroll = 0.0f;

    float track_y = 0.0f, thumb_y = 0.0f, thumb_h = 0.0f, travel = 0.0f;
    if (prev.h > 8.0f && max_scroll > 0.5f) {
        aron__calc_scrollbar_geom(prev, content_h, st->scroll_y, &track_y, &thumb_y, &thumb_h, &travel);
    }

    bool track_hov = false;
    bool did_scroll = false;
    if (ui->input_active && !aron_ctx_is_occluded(ui, ui->mouse_pos, is_ov) &&
        aron_ctx_in_clip(ui, ui->mouse_pos) && aron_rect_contains(prev, ui->mouse_pos)) {
        if (ui->wheel_y != 0.0f && max_scroll > 0.5f) {
            st->scroll_y -= ui->wheel_y * 36.0f;
            did_scroll = true;
            aron_ctx_request_relayout(ui);
        }
        if (max_scroll > 0.5f && ui->mouse_pos.x >= prev.x + prev.w - 18.0f) {
            track_hov = true;
            aron_ctx_set_cursor(ui, ARON_CURSOR_HAND);
            if (ui->mouse_pressed[0]) {
                st->scroll_drag = true;
                ui->active_drag_id = id;
                if (ui->mouse_pos.y >= thumb_y && ui->mouse_pos.y <= thumb_y + thumb_h) {
                    /* Preserve exact grab point within thumb so initial click never jumps */
                    st->drag_offset = ui->mouse_pos.y - thumb_y;
                } else {
                    /* Track click outside thumb jumps thumb center to cursor and starts drag */
                    st->drag_offset = thumb_h * 0.5f;
                }
            }
        }
    }

    if (st->scroll_drag) {
        if (ui->mouse_down[0] && ui->active_drag_id == id && travel > 0.5f && max_scroll > 0.5f) {
            aron_ctx_set_cursor(ui, ARON_CURSOR_HAND);
            float desired_thumb_y = ui->mouse_pos.y - st->drag_offset;
            float t = (desired_thumb_y - track_y) / travel;
            if (t < 0.0f) t = 0.0f;
            if (t > 1.0f) t = 1.0f;
            float next_scroll = t * max_scroll;
            if (fabsf(next_scroll - st->scroll_y) > 0.25f) {
                st->scroll_y = next_scroll;
                aron_ctx_request_relayout(ui);
            }
            did_scroll = true;
        } else if (!ui->mouse_down[0]) {
            st->scroll_drag = false;
        }
    }

    if (st->scroll_y < 0.0f) st->scroll_y = 0.0f;
    if (st->scroll_y > max_scroll) st->scroll_y = max_scroll;

    /* Auto-hide scrollbar visibility & hover thickness state */
    if (max_scroll <= 0.5f) {
        st->scroll_alpha_t = 0.0f;
        st->hover_t = 0.0f;
        st->scroll_idle_sec = 0.0f;
    } else if (is_new) {
        st->scroll_alpha_t = 0.85f;
        st->hover_t = 0.0f;
        st->scroll_idle_sec = 0.0f;
    } else {
        bool engaged = (did_scroll || track_hov || st->scroll_drag);
        if (engaged) {
            st->scroll_idle_sec = 0.0f;
        } else {
            st->scroll_idle_sec += ui->dt_sec;
        }
        float target_a = (engaged || st->scroll_idle_sec < 0.85f) ? 1.0f : 0.0f;
        float rate_a = (target_a > st->scroll_alpha_t) ? 18.0f : 6.5f;
        bool aa = false, ah = false;
        st->scroll_alpha_t = aron_anim_step(st->scroll_alpha_t, target_a, rate_a, ui->dt_sec, &aa);
        st->hover_t = aron_anim_step(st->hover_t, (track_hov || st->scroll_drag) ? 1.0f : 0.0f,
                                     18.0f, ui->dt_sec, &ah);
        if (aa || ah || (st->scroll_alpha_t > 0.02f && target_a > 0.5f && !engaged)) {
            aron_ctx_mark_animating(ui);
        }
    }
}

void aron_scroll_begin(AronCtx *ui, const char *id_str, float w, float h) {
    if (ui == NULL || ui->active_tree == NULL) {
        return;
    }
    const AronTheme *th = aron_get_theme(ui);
    AronId id = aron_ctx_make_id(ui, id_str);
    bool is_new = false;
    AronWidgetState *st = aron_state_get(&ui->state_store, id, ui->frame_index, &is_new);
    bool is_ov = aron_ctx_in_overlay(ui);

    AronRect prev = (st != NULL) ? st->prev_bounds : (AronRect){0};
    float view_h = (prev.h > 0.0f) ? prev.h : (h > 0.0f ? h : 0.0f);
    float content_h = (st != NULL) ? st->prev_content.y : 0.0f;
    float max_scroll = content_h - view_h;
    if (max_scroll < 0.0f) max_scroll = 0.0f;

    aron__handle_scroll_input(ui, id, st, is_new, prev, view_h, content_h, is_ov);

    AronLayoutNode *node = aron_layout_begin_node(ui->active_tree, id, &(AronBoxCfg){
        .id = id_str,
        .dir = ARON_DIR_COL,
        .width = (w > 0.0f) ? ARON_FIXED(w) : ARON_GROW(1.0f),
        .height = (h > 0.0f) ? ARON_FIXED(h) : ARON_GROW(1.0f),
        .padding = (AronInsets){4.0f, 10.0f, 4.0f, 4.0f},
        .gap = 6.0f,
        .clip = true,
        .scroll_y = true
    });
    if (node != NULL && st != NULL) {
        node->scroll_y = st->scroll_y;
        if (max_scroll > 0.5f && st->scroll_alpha_t > 0.02f) {
            AronScrollbarPaint *sp = (AronScrollbarPaint *)aron_arena_alloc(
                &ui->frame_arena, sizeof(AronScrollbarPaint), _Alignof(AronScrollbarPaint));
            if (sp != NULL) {
                sp->scroll_y = st->scroll_y;
                sp->max_scroll = max_scroll;
                sp->content_h = content_h;
                sp->alpha_t = st->scroll_alpha_t;
                sp->thickness = 2.5f + 3.5f * st->hover_t;
                uint8_t base_a = (uint8_t)lroundf(90.0f + 65.0f * st->hover_t);
                sp->thumb_color = th->dark ? aron_rgba(255u, 255u, 255u, base_a)
                                           : aron_rgba(0u, 0u, 0u, base_a);
                node->paint_fn = aron__paint_scrollbar;
                node->paint_data = sp;
            }
        }
    }

    aron_ctx_push_clip_bounds(ui, prev);
    aron_push_id(ui, (id_str && id_str[0]) ? id_str : "__scroll");
}

void aron_scroll_end(AronCtx *ui) {
    if (ui == NULL || ui->active_tree == NULL) {
        return;
    }
    aron_pop_id(ui);
    aron_ctx_pop_clip_bounds(ui);
    aron_layout_end_node(ui->active_tree);
}

void aron_virtual_list(AronCtx *ui, const char *id_str, int total_rows, float row_height,
                       float w, float h, AronVirtualRowFn row_fn, void *user_data) {
    if (ui == NULL || ui->active_tree == NULL || row_fn == NULL) {
        return;
    }
    const AronTheme *th = aron_get_theme(ui);
    float rh = (row_height > 0.0f) ? row_height : 32.0f;
    int nrows = (total_rows > 0) ? total_rows : 0;

    AronId id = aron_ctx_make_id(ui, id_str);
    bool is_new = false;
    AronWidgetState *st = aron_state_get(&ui->state_store, id, ui->frame_index, &is_new);
    bool is_ov = aron_ctx_in_overlay(ui);

    AronRect prev = (st != NULL) ? st->prev_bounds : (AronRect){0};
    float view_h = (prev.h > 0.0f) ? prev.h : (h > 0.0f ? h : 200.0f);
    float total_h = (float)nrows * rh;
    float max_scroll = total_h - view_h;
    if (max_scroll < 0.0f) max_scroll = 0.0f;

    aron__handle_scroll_input(ui, id, st, is_new, prev, view_h, total_h, is_ov);
    float sy = (st != NULL) ? st->scroll_y : 0.0f;

    int first = (int)floorf(sy / rh) - 2;
    if (first < 0) first = 0;
    int vis_count = (int)ceilf(view_h / rh) + 5;
    int last = first + vis_count;
    if (last > nrows) last = nrows;

    AronLayoutNode *node = aron_layout_begin_node(ui->active_tree, id, &(AronBoxCfg){
        .id = id_str,
        .dir = ARON_DIR_COL,
        .width = (w > 0.0f) ? ARON_FIXED(w) : ARON_GROW(1.0f),
        .height = (h > 0.0f) ? ARON_FIXED(h) : ARON_GROW(1.0f),
        .bg = th->layer_card,
        .border = th->border_card,
        .border_width = 1.0f,
        .radius = th->radius_md,
        .clip = true,
        .scroll_y = true
    });
    if (node != NULL) {
        node->scroll_y = sy - (float)first * rh;
        if (node->scroll_y < 0.0f) node->scroll_y = 0.0f;
        if (max_scroll > 0.5f && st != NULL && st->scroll_alpha_t > 0.02f) {
            AronScrollbarPaint *sp = (AronScrollbarPaint *)aron_arena_alloc(
                &ui->frame_arena, sizeof(AronScrollbarPaint), _Alignof(AronScrollbarPaint));
            if (sp != NULL) {
                sp->scroll_y = sy;
                sp->max_scroll = max_scroll;
                sp->content_h = total_h;
                sp->alpha_t = st->scroll_alpha_t;
                sp->thickness = 2.5f + 3.5f * st->hover_t;
                uint8_t base_a = (uint8_t)lroundf(90.0f + 65.0f * st->hover_t);
                sp->thumb_color = th->dark ? aron_rgba(255u, 255u, 255u, base_a)
                                           : aron_rgba(0u, 0u, 0u, base_a);
                node->paint_fn = aron__paint_scrollbar;
                node->paint_data = sp;
            }
        }
    }

    aron_ctx_push_clip_bounds(ui, prev);
    aron_push_id(ui, (id_str && id_str[0]) ? id_str : "__vlist");

    for (int row = first; row < last; ++row) {
        aron_push_id_int(ui, row);
        AronColor stripe = (row % 2 == 1)
            ? (th->dark ? aron_rgba(255u, 255u, 255u, 5u) : aron_rgba(0u, 0u, 0u, 4u))
            : (AronColor){0};
        aron_layout_begin_node(ui->active_tree, aron_ctx_make_id(ui, NULL), &(AronBoxCfg){
            .dir = ARON_DIR_ROW,
            .width = ARON_GROW(1.0f),
            .height = ARON_FIXED(rh),
            .align = ARON_ALIGN_CENTER,
            .padding = ARON_PAD_XY(12.0f, 0.0f),
            .gap = 8.0f,
            .bg = stripe
        });
        row_fn(ui, row, user_data);
        aron_layout_end_node(ui->active_tree);
        aron_pop_id(ui);
    }

    aron_pop_id(ui);
    aron_ctx_pop_clip_bounds(ui);
    aron_layout_end_node(ui->active_tree);
}

bool aron_combobox(AronCtx *ui, const char *id_str, const char **items, int count,
                   int *selected_idx, float width) {
    if (ui == NULL || ui->active_tree == NULL) {
        return false;
    }
    const AronTheme *th = aron_get_theme(ui);
    AronId id = aron_ctx_make_id(ui, id_str);
    AronId ov_id = aron_hash_cstr(id, "__combo_ov");
    AronWidgetState *st = aron_state_get(&ui->state_store, id, ui->frame_index, NULL);
    AronWidgetState *ov_st = aron_state_get(&ui->state_store, ov_id, ui->frame_index, NULL);
    bool is_ov = aron_ctx_in_overlay(ui);
    aron_ctx_register_focusable(ui, id);

    AronRect prev = (st != NULL) ? st->prev_bounds : (AronRect){0};
    AronRect ov_prev = (ov_st != NULL) ? ov_st->prev_bounds : (AronRect){0};
    bool is_open = (st != NULL && st->val_t > 0.5f);

    /* Close if open and Escape or click outside both combo button & dropdown menu */
    if (is_open && ui->input_active) {
        if (ui->key_pressed[ARON_KEY_ESCAPE]) {
            st->val_t = 0.0f;
            is_open = false;
            aron_ctx_request_relayout(ui);
        } else if (ui->mouse_pressed[0]) {
            bool in_hdr = aron_rect_contains(prev, ui->mouse_pos);
            bool in_menu = aron_rect_contains(ov_prev, ui->mouse_pos);
            if (!in_hdr && !in_menu) {
                st->val_t = 0.0f;
                is_open = false;
                aron_ctx_request_relayout(ui);
            }
        }
    }

    bool hovered = (st != NULL) && aron_ctx_hovered(ui, id, prev, is_ov);
    bool clicked = (st != NULL) && aron_ctx_clicked(ui, id, prev, is_ov);
    /* Allow clicking this ComboBox's own header to toggle/close it while its dropdown overlay is active */
    if (is_open && !is_ov && ui->input_active && st != NULL &&
        aron_rect_contains(prev, ui->mouse_pos) &&
        !aron_rect_contains(ov_prev, ui->mouse_pos) &&
        aron_ctx_in_clip(ui, ui->mouse_pos)) {
        bool blocked_by_other = false;
        for (int i = 0; i < ui->prev_overlay_count; ++i) {
            if (!ui->prev_overlay_blocking[i]) continue;
            AronRect r = ui->prev_overlays[i];
            bool same_menu = (fabsf(r.x - ov_prev.x) < 1.0f && fabsf(r.y - ov_prev.y) < 1.0f &&
                              fabsf(r.w - ov_prev.w) < 1.0f && fabsf(r.h - ov_prev.h) < 1.0f);
            if (!same_menu) {
                blocked_by_other = true;
                break;
            }
        }
        if (!blocked_by_other) {
            hovered = true;
            if (ui->mouse_pressed[0]) {
                ui->active_drag_id = id;
            }
            if (ui->mouse_released[0] && ui->active_drag_id == id) {
                clicked = true;
            }
        }
    }
    bool focused = aron_ctx_has_focus(ui, id);
    bool show_ring = aron_ctx_show_focus_ring(ui, id);
    if (ui->input_active && focused &&
        (ui->key_pressed[ARON_KEY_SPACE] || ui->key_pressed[ARON_KEY_ENTER])) {
        clicked = true;
    }
    if (hovered) {
        aron_ctx_set_cursor(ui, ARON_CURSOR_HAND);
    }
    if (clicked && st != NULL) {
        st->val_t = (st->val_t > 0.5f) ? 0.0f : 1.0f;
        is_open = (st->val_t > 0.5f);
        aron_ctx_set_focus(ui, id);
        aron_ctx_request_relayout(ui);
    }

    float ot = is_open ? 1.0f : 0.0f;
    if (st != NULL) {
        if (!is_open) {
            st->open_t = 0.0f;
            ot = 0.0f;
        } else {
            if (st->open_t <= 0.01f) st->open_t = 0.15f;
            bool ao = false;
            st->open_t = aron_anim_step(st->open_t, 1.0f, 22.0f, ui->dt_sec, &ao);
            ot = st->open_t;
            if (ao) aron_ctx_mark_animating(ui);
        }
    }

    int cur = (selected_idx != NULL) ? *selected_idx : 0;
    const char *preview = (items != NULL && cur >= 0 && cur < count && items[cur] != NULL)
        ? items[cur] : "";
    float combo_w = (width > 0.0f) ? width : 200.0f;

    aron_layout_begin_node(ui->active_tree, id, &(AronBoxCfg){
        .id = id_str,
        .dir = ARON_DIR_ROW,
        .width = (width > 0.0f) ? ARON_FIXED(width) : ARON_GROW(1.0f),
        .height = ARON_FIXED(34.0f),
        .justify = ARON_JUSTIFY_SPACE_BETWEEN,
        .align = ARON_ALIGN_CENTER,
        .padding = ARON_PAD_XY(12.0f, 0.0f),
        .gap = 8.0f,
        .radius = th->btn_radius,
        .bg = hovered ? th->control_hover : th->layer_card,
        .border = (show_ring || is_open) ? th->border_focus : th->border_control,
        .border_width = 1.0f,
        .clip = true
    });
    aron_layout_add_text_node(ui->active_tree, aron_ctx_make_id(ui, NULL), ARON_FONT_BODY,
                              preview, th->text_primary, ARON_TEXT_ALIGN_LEFT, false,
                              &(AronBoxCfg){.width = ARON_GROW(1.0f)});
    AronLayoutNode *chev = aron_layout_begin_node(ui->active_tree, aron_ctx_make_id(ui, NULL), &(AronBoxCfg){
        .width = ARON_FIXED(16.0f),
        .height = ARON_FIXED(16.0f)
    });
    if (chev != NULL) {
        AronChevronPaint *cp = (AronChevronPaint *)aron_arena_alloc(
            &ui->frame_arena, sizeof(AronChevronPaint), _Alignof(AronChevronPaint));
        if (cp != NULL) {
            cp->open = is_open;
            cp->color = th->text_secondary;
            chev->paint_fn = aron__paint_chevron;
            chev->paint_data = cp;
        }
    }
    aron_layout_end_node(ui->active_tree);
    aron_layout_end_node(ui->active_tree);
    aron_ctx_set_last_widget(ui, id, prev, is_ov);

    bool changed = false;
    if (is_open && items != NULL && count > 0) {
        float menu_w = (prev.w > 0.0f) ? prev.w : combo_w;
        float est_h = (float)count * 32.0f + 8.0f;
        float win_h = aron_get_height(ui);
        float ax = prev.x;
        bool open_up = (prev.y + prev.h + 4.0f + est_h > win_h - 8.0f && prev.y > est_h + 8.0f);
        float ay = open_up ? (prev.y - est_h - 4.0f + (1.0f - ot) * 6.0f)
                           : (prev.y + prev.h + 4.0f - (1.0f - ot) * 6.0f);

        aron_ctx_begin_overlay(ui, ov_id, ax, ay, is_open, (AronColor){0});
        aron_push_id(ui, (id_str && id_str[0]) ? id_str : "__combo_ov");

        AronLayoutNode *menu = aron_layout_begin_node(ui->active_tree, ov_id, &(AronBoxCfg){
            .dir = ARON_DIR_COL,
            .width = ARON_FIXED(menu_w),
            .height = ARON_FIT(),
            .padding = ARON_PAD(4.0f),
            .gap = 2.0f,
            .radius = th->radius_md,
            .bg = aron__scale_alpha(th->popup, ot),
            .border = aron__scale_alpha(th->border_card, ot),
            .border_width = 1.0f,
            .shadow = true
        });
        if (menu != NULL) {
            menu->has_custom_rect = true;
            menu->custom_rect.color = aron__scale_alpha(th->popup, ot);
            menu->custom_rect.radius = th->radius_md;
            menu->custom_rect.border_color = aron__scale_alpha(th->border_card, ot);
            menu->custom_rect.border_width = 1.0f;
            menu->custom_rect.shadow_size = th->shadow_md;
            menu->custom_rect.shadow_color = aron__scale_alpha(th->shadow_color, ot);
        }

        for (int i = 0; i < count; ++i) {
            const char *opt = (items[i] != NULL) ? items[i] : "";
            AronId oid = aron_ctx_make_id(ui, opt[0] ? opt : NULL);
            AronWidgetState *ost = aron_state_get(&ui->state_store, oid, ui->frame_index, NULL);
            AronRect oprev = (ost != NULL) ? ost->prev_bounds : (AronRect){0};

            bool ohov = is_open && (ost != NULL) && aron_ctx_hovered(ui, oid, oprev, true);
            bool oclk = is_open && (ost != NULL) && aron_ctx_clicked(ui, oid, oprev, true);
            if (ohov) aron_ctx_set_cursor(ui, ARON_CURSOR_HAND);

            if (oclk) {
                if (selected_idx != NULL && *selected_idx != i) {
                    *selected_idx = i;
                    cur = i;
                    changed = true;
                }
                if (st != NULL) st->val_t = 0.0f;
                aron_ctx_request_relayout(ui);
            }

            bool is_sel = (cur == i);
            AronColor obg = ohov ? th->control_hover
                                 : (is_sel ? th->layer_subtle : (AronColor){0});
            aron_layout_begin_node(ui->active_tree, oid, &(AronBoxCfg){
                .id = opt[0] ? opt : NULL,
                .dir = ARON_DIR_ROW,
                .width = ARON_GROW(1.0f),
                .height = ARON_FIXED(30.0f),
                .align = ARON_ALIGN_CENTER,
                .padding = ARON_PAD_XY(10.0f, 0.0f),
                .gap = 8.0f,
                .radius = th->radius_sm,
                .bg = aron__scale_alpha(obg, ot)
            });
            if (is_sel) {
                aron_icon(ui, ARON_ICON_CHECK, 12.0f, aron__scale_alpha(th->accent, ot));
            } else {
                ARON_BOX(ui, &(AronBoxCfg){.width = ARON_FIXED(12.0f), .height = ARON_FIXED(12.0f)}) {}
            }
            aron_layout_add_text_node(ui->active_tree, aron_ctx_make_id(ui, NULL),
                                      is_sel ? ARON_FONT_BODY_BOLD : ARON_FONT_BODY,
                                      opt, aron__scale_alpha(is_sel ? th->accent : th->text_primary, ot),
                                      ARON_TEXT_ALIGN_LEFT, false, NULL);
            aron_layout_end_node(ui->active_tree);
        }

        aron_layout_end_node(ui->active_tree);
        aron_pop_id(ui);
        aron_ctx_end_overlay(ui);
    }

    return changed;
}

bool aron_modal_begin(AronCtx *ui, const char *id_str, const char *title, bool *open, float width) {
    if (ui == NULL || open == NULL) {
        return false;
    }
    const AronTheme *th = aron_get_theme(ui);
    AronId id = aron_ctx_make_id(ui, id_str);
    bool is_new = false;
    AronWidgetState *st = aron_state_get(&ui->state_store, id, ui->frame_index, &is_new);

    if (!*open) {
        if (st != NULL) st->open_t = 0.0f;
        return false;
    }

    if (ui->input_active && ui->key_pressed[ARON_KEY_ESCAPE]) {
        *open = false;
        if (st != NULL) st->open_t = 0.0f;
        aron_ctx_request_relayout(ui);
        return false;
    }

    float ot = 1.0f;
    if (st != NULL) {
        if (is_new || st->open_t <= 0.01f) st->open_t = 0.25f;
        bool ao = false;
        st->open_t = aron_anim_step(st->open_t, 1.0f, 24.0f, ui->dt_sec, &ao);
        ot = st->open_t;
        if (ao) aron_ctx_mark_animating(ui);
    }

    float lw = aron_get_width(ui);
    float lh = aron_get_height(ui);
    float mw = (width > 0.0f) ? width : 400.0f;

    aron_ctx_begin_fullscreen_overlay(ui, id, true, aron__scale_alpha(th->overlay_scrim, ot));
    aron_push_id(ui, (id_str && id_str[0]) ? id_str : "__modal");

    /* Fullscreen centering flex backdrop wrapper (no vertical shift so modal text stays steady) */
    aron_layout_begin_node(ui->active_tree, aron_ctx_make_id(ui, "__modal_wrap"), &(AronBoxCfg){
        .dir = ARON_DIR_COL,
        .width = ARON_FIXED(lw),
        .height = ARON_FIXED(lh),
        .justify = ARON_JUSTIFY_CENTER,
        .align = ARON_ALIGN_CENTER
    });

    /* Dialog card */
    AronLayoutNode *card = aron_layout_begin_node(ui->active_tree, id, &(AronBoxCfg){
        .id = id_str,
        .dir = ARON_DIR_COL,
        .width = ARON_FIXED(mw),
        .height = ARON_FIT(),
        .padding = ARON_PAD(18.0f),
        .gap = 12.0f,
        .radius = th->radius_md,
        .bg = aron__scale_alpha(th->popup, ot),
        .border = aron__scale_alpha(th->border_card, ot),
        .border_width = 1.0f,
        .shadow = true
    });
    if (card != NULL) {
        card->has_custom_rect = true;
        card->custom_rect.color = aron__scale_alpha(th->popup, ot);
        card->custom_rect.radius = th->radius_md;
        card->custom_rect.border_color = aron__scale_alpha(th->border_card, ot);
        card->custom_rect.border_width = 1.0f;
        card->custom_rect.shadow_size = th->shadow_lg;
        card->custom_rect.shadow_color = aron__scale_alpha(th->shadow_color, ot);
    }

    /* Clean modal header row */
    aron_layout_begin_node(ui->active_tree, aron_ctx_make_id(ui, "__modal_hdr"), &(AronBoxCfg){
        .dir = ARON_DIR_ROW,
        .width = ARON_GROW(1.0f),
        .height = ARON_FIXED(30.0f),
        .justify = ARON_JUSTIFY_SPACE_BETWEEN,
        .align = ARON_ALIGN_CENTER
    });
    aron_layout_add_text_node(ui->active_tree, aron_ctx_make_id(ui, NULL), ARON_FONT_SUBTITLE,
                              title ? title : "", aron__scale_alpha(th->text_heading, ot),
                              ARON_TEXT_ALIGN_LEFT, false, NULL);
    aron_push_id(ui, "__modal_close");
    if (aron_button(ui, NULL, &(AronBtnCfg){.kind = ARON_BTN_SUBTLE, .width = 24.0f, .height = 24.0f,
                                            .icon = ARON_ICON_CLOSE})) {
        *open = false;
        if (st != NULL) st->open_t = 0.0f;
        aron_ctx_request_relayout(ui);
    }
    aron_pop_id(ui);
    aron_layout_end_node(ui->active_tree);
    return true;
}

void aron_modal_end(AronCtx *ui) {
    if (ui == NULL || ui->active_tree == NULL) {
        return;
    }
    aron_layout_end_node(ui->active_tree); /* modal card */
    aron_layout_end_node(ui->active_tree); /* modal wrap */
    aron_pop_id(ui);
    aron_ctx_end_overlay(ui);
}

void aron_toast(AronCtx *ui, const char *id_str, const char *msg, AronTone tone, bool *visible) {
    if (ui == NULL || visible == NULL) {
        return;
    }
    const AronTheme *th = aron_get_theme(ui);
    AronId id = aron_ctx_make_id(ui, id_str);
    bool is_new = false;
    AronWidgetState *st = aron_state_get(&ui->state_store, id, ui->frame_index, &is_new);

    if (!*visible) {
        if (st != NULL) st->open_t = 0.0f;
        return;
    }

    float ot = 1.0f;
    if (st != NULL) {
        if (is_new || st->open_t <= 0.01f) st->open_t = 0.25f;
        bool ao = false;
        st->open_t = aron_anim_step(st->open_t, 1.0f, 24.0f, ui->dt_sec, &ao);
        ot = st->open_t;
        if (ao) aron_ctx_mark_animating(ui);
    }

    float tw = 310.0f;
    float th_est = (st != NULL && st->prev_bounds.h > 0.0f) ? st->prev_bounds.h : 48.0f;
    float ax = aron_get_width(ui) - tw - 16.0f;
    float ay = aron_get_height(ui) - th_est - 16.0f;
    if (ax < 8.0f) ax = 8.0f;
    if (ay < 8.0f) ay = 8.0f;

    AronColor accent_dot = th->accent;
    AronIcon ticon = ARON_ICON_INFO;
    if (tone == ARON_TONE_OK) { accent_dot = th->ok_fg; ticon = ARON_ICON_CHECK; }
    else if (tone == ARON_TONE_WARN) { accent_dot = th->warn_fg; ticon = ARON_ICON_WARN; }
    else if (tone == ARON_TONE_ERR) { accent_dot = th->err_fg; ticon = ARON_ICON_ERROR; }

    aron_ctx_begin_overlay(ui, id, ax, ay, false, (AronColor){0});
    aron_push_id(ui, (id_str && id_str[0]) ? id_str : "__toast");

    AronLayoutNode *card = aron_layout_begin_node(ui->active_tree, id, &(AronBoxCfg){
        .id = id_str,
        .dir = ARON_DIR_ROW,
        .width = ARON_FIXED(tw),
        .height = ARON_FIT(),
        .align = ARON_ALIGN_CENTER,
        .padding = ARON_PAD_XY(12.0f, 10.0f),
        .gap = 10.0f,
        .radius = th->radius_md,
        .bg = aron__scale_alpha(th->popup, ot),
        .border = aron__scale_alpha(th->border_card, ot),
        .border_width = 1.0f,
        .shadow = true
    });
    if (card != NULL) {
        card->has_custom_rect = true;
        card->custom_rect.color = aron__scale_alpha(th->popup, ot);
        card->custom_rect.radius = th->radius_md;
        card->custom_rect.border_color = aron__scale_alpha(th->border_card, ot);
        card->custom_rect.border_width = 1.0f;
        card->custom_rect.shadow_size = th->shadow_md;
        card->custom_rect.shadow_color = aron__scale_alpha(th->shadow_color, ot);
    }

    aron_icon(ui, ticon, 15.0f, aron__scale_alpha(accent_dot, ot));

    aron_layout_add_text_node(ui->active_tree, aron_ctx_make_id(ui, NULL), ARON_FONT_BODY,
                              msg ? msg : "", aron__scale_alpha(th->text_primary, ot),
                              ARON_TEXT_ALIGN_LEFT, true,
                              &(AronBoxCfg){.width = ARON_GROW(1.0f)});

    aron_push_id(ui, "__toast_close");
    if (aron_button(ui, NULL, &(AronBtnCfg){.kind = ARON_BTN_SUBTLE, .width = 22.0f, .height = 22.0f,
                                            .icon = ARON_ICON_CLOSE})) {
        *visible = false;
        if (st != NULL) st->open_t = 0.0f;
        aron_ctx_request_relayout(ui);
    }
    aron_pop_id(ui);

    aron_layout_end_node(ui->active_tree);
    aron_pop_id(ui);
    aron_ctx_end_overlay(ui);
}

void aron_tooltip(AronCtx *ui, const char *text) {
    if (ui == NULL || ui->last_widget_id == 0u || text == NULL || text[0] == '\0') {
        return;
    }
    const AronTheme *th = aron_get_theme(ui);
    bool hov = aron_ctx_hovered(ui, ui->last_widget_id,
                                ui->last_widget_prev_bounds, ui->last_widget_is_overlay);
    AronId tid = aron_hash_cstr(ui->last_widget_id, "__tooltip");
    AronWidgetState *st = aron_state_get(&ui->state_store, tid, ui->frame_index, NULL);
    if (st == NULL) {
        return;
    }
    if (hov) {
        st->hover_t += ui->dt_sec;
        if (st->hover_t < 0.45f) {
            aron_ctx_mark_animating(ui);
        }
    } else {
        st->hover_t = 0.0f;
    }
    if (!hov || st->hover_t < 0.40f) {
        return;
    }

    float lw = aron_get_width(ui);
    float lh = aron_get_height(ui);
    float ax = ui->mouse_pos.x + 12.0f;
    float ay = ui->mouse_pos.y + 18.0f;
    if (ax + 200.0f > lw) ax = lw - 204.0f;
    if (ay + 36.0f > lh) ay = ui->mouse_pos.y - 34.0f;
    if (ax < 6.0f) ax = 6.0f;
    if (ay < 6.0f) ay = 6.0f;

    aron_ctx_begin_overlay(ui, tid, ax, ay, false, (AronColor){0});
    aron_layout_begin_node(ui->active_tree, tid, &(AronBoxCfg){
        .dir = ARON_DIR_ROW,
        .width = ARON_FIT(),
        .height = ARON_FIT(),
        .padding = ARON_PAD_XY(10.0f, 6.0f),
        .radius = th->radius_sm,
        .bg = th->popup,
        .border = th->border_card,
        .border_width = 1.0f,
        .shadow = true
    });
    aron_layout_add_text_node(ui->active_tree, aron_hash_cstr(tid, "txt"), ARON_FONT_CAPTION,
                              text, th->text_primary, ARON_TEXT_ALIGN_LEFT, false, NULL);
    aron_layout_end_node(ui->active_tree);
    aron_ctx_end_overlay(ui);
}
