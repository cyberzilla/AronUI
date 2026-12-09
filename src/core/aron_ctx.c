#include "core/aron_internal.h"
#include "aronui/aron_test.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static AronVec2 aron__ctx_measure_cb(void *ctx, AronFontRole role, const char *utf8,
                                     float max_w, bool wrap) {
    AronCtx *ui = (AronCtx *)ctx;
    if (ui == NULL || ui->bk_ops == NULL || ui->bk == NULL || ui->bk_ops->measure_text == NULL) {
        return (AronVec2){0.0f, 0.0f};
    }
    return ui->bk_ops->measure_text(ui->bk, role, utf8, max_w, wrap);
}

static void aron__ctx_sync_theme(AronCtx *ui) {
    if (ui == NULL) {
        return;
    }
    bool dark = false;
    if (ui->theme_mode == ARON_THEME_DARK) {
        dark = true;
    } else if (ui->theme_mode == ARON_THEME_SYSTEM) {
        dark = ui->system_dark;
    }
    ui->theme = aron_theme_preset_style(dark, ui->theme_style);
    if (ui->theme_style == ARON_STYLE_FLUENT &&
        ui->theme_mode == ARON_THEME_SYSTEM && ui->system_accent.a == 255u) {
        /* Blend subtle system accent into Fluent preset accent while maintaining readable contrast */
        ui->theme.accent = ui->system_accent;
        ui->theme.accent_hover = aron_color_lerp(
            ui->system_accent, dark ? aron_rgb(255, 255, 255) : aron_rgb(0, 0, 0), 0.14f);
        ui->theme.accent_press = aron_color_lerp(
            ui->system_accent, dark ? aron_rgb(0, 0, 0) : aron_rgb(0, 0, 0), 0.22f);
        ui->theme.border_focus = ui->system_accent;
    }

    if (ui->plat_ops != NULL && ui->plat_win != NULL && ui->plat_ops->sync_dwm_chrome != NULL) {
        if (ui->backdrop == ARON_BACKDROP_SOLID && ui->in_frame && ui->bk != NULL) {
            /* Defer turning off OS Mica/Acrylic until after the new opaque Solid frame is presented */
            ui->deferred_dwm_sync = true;
            if (ui->bk_ops != NULL && ui->bk_ops->set_backdrop != NULL) {
                (void)ui->bk_ops->set_backdrop(ui->bk, ARON_BACKDROP_SOLID);
            }
        } else {
            AronBackdropMode effective = ui->plat_ops->sync_dwm_chrome(ui->plat_win, dark, ui->backdrop);
            ui->backdrop = effective;
            ui->deferred_dwm_sync = false;
            if (ui->bk_ops != NULL && ui->bk != NULL && ui->bk_ops->set_backdrop != NULL) {
                (void)ui->bk_ops->set_backdrop(ui->bk, effective);
            }
        }
    }
    aron_theme_apply_backdrop(&ui->theme, ui->backdrop);
}

static void aron__emit_node_cmds(AronCtx *ui, AronLayoutNode *node, AronCmdList *cmds) {
    if (ui == NULL || node == NULL || cmds == NULL) {
        return;
    }

    if (node->has_custom_rect) {
        AronCmdRect rc = node->custom_rect;
        rc.bounds = node->bounds;
        aron_cmd_push_rect(cmds, &rc);
    } else if (node->cfg.bg.a > 0u || node->cfg.border_width > 0.0f || node->cfg.shadow) {
        AronCmdRect rc;
        memset(&rc, 0, sizeof(rc));
        rc.bounds = node->bounds;
        rc.radius = node->cfg.radius;
        rc.color = node->cfg.bg;
        rc.border_color = node->cfg.border;
        rc.border_width = node->cfg.border_width;
        if (node->cfg.shadow) {
            rc.shadow_size = ui->theme.shadow_sm;
            rc.shadow_color = ui->theme.shadow_color;
        }
        aron_cmd_push_rect(cmds, &rc);
    }

    if (node->is_text && node->text != NULL) {
        float pl = node->cfg.padding.left > 0.0f ? node->cfg.padding.left : 0.0f;
        float pt = node->cfg.padding.top > 0.0f ? node->cfg.padding.top : 0.0f;
        float pr = node->cfg.padding.right > 0.0f ? node->cfg.padding.right : 0.0f;
        float pb = node->cfg.padding.bottom > 0.0f ? node->cfg.padding.bottom : 0.0f;
        AronRect tb = {
            node->bounds.x + pl,
            node->bounds.y + pt,
            node->bounds.w - (pl + pr),
            node->bounds.h - (pt + pb)
        };
        if (tb.w < 0.0f) tb.w = 0.0f;
        if (tb.h < 0.0f) tb.h = 0.0f;
        aron_cmd_push_text(cmds, node->font_role, node->text, tb,
                           node->text_color, node->text_align, node->text_wrap);
    }

    if (node->image != NULL) {
        aron_cmd_push_image(cmds, node->image, node->bounds, node->image_radius);
    }

    if (node->paint_fn != NULL) {
        node->paint_fn(ui, node, cmds, node->paint_data);
    }

    if (node->cfg.clip) {
        aron_cmd_push_clip(cmds, node->bounds, node->cfg.radius);
        for (AronLayoutNode *c = node->first_child; c != NULL; c = c->next_sibling) {
            aron__emit_node_cmds(ui, c, cmds);
        }
        aron_cmd_pop_clip(cmds);
    } else {
        for (AronLayoutNode *c = node->first_child; c != NULL; c = c->next_sibling) {
            aron__emit_node_cmds(ui, c, cmds);
        }
    }
}

static void aron__ctx_clear_transient_inputs(AronCtx *ui) {
    if (ui == NULL) return;
    memset(ui->mouse_pressed, 0, sizeof(ui->mouse_pressed));
    memset(ui->mouse_released, 0, sizeof(ui->mouse_released));
    ui->mouse_dblclick = false;
    ui->wheel_x = 0.0f;
    ui->wheel_y = 0.0f;
    memset(ui->key_pressed, 0, sizeof(ui->key_pressed));
    ui->key_repeat = false;
    ui->text_input[0] = '\0';
    ui->text_input_len = 0u;
    if (!ui->mouse_down[0]) {
        ui->active_drag_id = 0u;
    }
}

static void aron__ctx_update_dt(AronCtx *ui) {
    if (ui == NULL) return;
    if (ui->plat_ops != NULL && ui->plat_ops->now_ms != NULL) {
        uint64_t now = ui->plat_ops->now_ms();
        if (ui->last_frame_ms == 0u || now <= ui->last_frame_ms) {
            ui->dt_sec = 0.016f;
        } else {
            uint64_t diff = now - ui->last_frame_ms;
            ui->dt_sec = (float)diff * 0.001f;
            if (ui->dt_sec > 0.05f) ui->dt_sec = 0.05f;
        }
        ui->last_frame_ms = now;
    } else if (ui->dt_sec <= 0.0f) {
        ui->dt_sec = 0.016f;
    }
}

static void aron__ctx_handle_tab_focus(AronCtx *ui) {
    if (ui == NULL || ui->focus_ring_count <= 0) {
        return;
    }
    if (!ui->key_pressed[ARON_KEY_TAB]) {
        return;
    }
    bool reverse = (ui->key_mods & ARON_MOD_SHIFT) != 0u;
    int idx = -1;
    for (int i = 0; i < ui->focus_ring_count; ++i) {
        if (ui->focus_ring[i] == ui->focused_id) {
            idx = i;
            break;
        }
    }
    if (idx < 0) {
        ui->focused_id = reverse ? ui->focus_ring[ui->focus_ring_count - 1] : ui->focus_ring[0];
    } else if (reverse) {
        idx = (idx - 1 + ui->focus_ring_count) % ui->focus_ring_count;
        ui->focused_id = ui->focus_ring[idx];
    } else {
        idx = (idx + 1) % ui->focus_ring_count;
        ui->focused_id = ui->focus_ring[idx];
    }
    ui->focus_visible = true;
    ui->needs_relayout = true;
    ui->active_animations = true;
}

static void aron__ctx_run_frame(AronCtx *ui, bool render_backend) {
    if (ui == NULL || ui->render == NULL || ui->in_frame) {
        return;
    }
    ui->in_frame = true;

    ui->frame_index++;
    aron__ctx_update_dt(ui);

    float lw = (float)(ui->logical_w > 0 ? ui->logical_w : 1);
    float lh = (float)(ui->logical_h > 0 ? ui->logical_h : 1);

    for (int pass = 0; pass < 2; ++pass) {
        aron_arena_reset(&ui->frame_arena);
        ui->id_depth = 1;
        ui->id_stack[0] = 0u;
        ui->seq_stack[0] = 0u;
        ui->clip_depth = 0;
        ui->overlay_count = 0;
        ui->active_overlay_idx = -1;
        ui->focus_ring_count = 0;
        ui->hovered_id = 0u;
        ui->wanted_cursor = ARON_CURSOR_ARROW;
        ui->has_titlebar = false;
        ui->titlebar_h = 0.0f;
        ui->titlebar_min_btn = (AronRect){0};
        ui->titlebar_max_btn = (AronRect){0};
        ui->titlebar_close_btn = (AronRect){0};
        ui->titlebar_ctrl_count = 0;
        ui->last_widget_id = 0u;
        ui->last_widget_prev_bounds = (AronRect){0};
        ui->last_widget_is_overlay = false;

        ui->active_animations = false;
        ui->needs_relayout = false;
        ui->input_active = (pass == 0);

        aron_layout_tree_init(&ui->layout_tree, &ui->frame_arena);
        aron_layout_tree_set_state_store(&ui->layout_tree, &ui->state_store);
        ui->active_tree = &ui->layout_tree;

        AronBoxCfg root_cfg;
        memset(&root_cfg, 0, sizeof(root_cfg));
        root_cfg.id = "__aron_root";
        root_cfg.dir = ARON_DIR_COL;
        root_cfg.width = ARON_FIXED(lw);
        root_cfg.height = ARON_FIXED(lh);
        aron_layout_begin_node(&ui->layout_tree, aron_hash_cstr(0u, "__aron_root"), &root_cfg);

        ui->render(ui, ui->user_data);

        /* Safely close any unclosed overlay or root node */
        if (ui->active_overlay_idx >= 0) {
            ui->active_overlay_idx = -1;
            ui->active_tree = &ui->layout_tree;
        }
        while (ui->layout_tree.current != NULL) {
            aron_layout_end_node(&ui->layout_tree);
        }

        aron_layout_solve(&ui->layout_tree, lw, lh, aron__ctx_measure_cb, ui);

        for (int i = 0; i < ui->overlay_count; ++i) {
            AronOverlayLayer *ov = &ui->overlays[i];
            while (ov->tree.current != NULL) {
                aron_layout_end_node(&ov->tree);
            }
            if (ov->fullscreen) {
                aron_layout_solve_at(&ov->tree, 0.0f, 0.0f, lw, lh, aron__ctx_measure_cb, ui);
            } else {
                aron_layout_solve_at(&ov->tree, ov->anchor_x, ov->anchor_y, lw, lh, aron__ctx_measure_cb, ui);
            }
        }

        if (pass == 0) {
            aron__ctx_handle_tab_focus(ui);
        }

        if (!(pass == 0 && ui->needs_relayout)) {
            break;
        }
    }

    /* Update overlay occlusion snapshots for the next frame */
    ui->prev_overlay_count = ui->overlay_count;
    ui->prev_any_blocking_overlay = false;
    for (int i = 0; i < ui->overlay_count; ++i) {
        AronOverlayLayer *ov = &ui->overlays[i];
        ui->prev_overlay_blocking[i] = ov->blocking;
        if (ov->blocking) {
            ui->prev_any_blocking_overlay = true;
        }
        if (ov->tree.root != NULL) {
            ui->prev_overlays[i] = ov->tree.root->bounds;
        } else {
            ui->prev_overlays[i] = (AronRect){0};
        }
    }

    if (ui->plat_ops != NULL && ui->plat_win != NULL) {
        if (ui->plat_ops->set_titlebar_rects != NULL) {
            ui->plat_ops->set_titlebar_rects(
                ui->plat_win, ui->has_titlebar, ui->titlebar_h,
                ui->titlebar_min_btn, ui->titlebar_max_btn, ui->titlebar_close_btn);
        }
        if (ui->plat_ops->set_cursor != NULL) {
            ui->plat_ops->set_cursor(ui->plat_win, ui->wanted_cursor);
        }
    }

    aron_state_gc(&ui->state_store, ui->frame_index, 2u);

    if (render_backend && ui->bk_ops != NULL && ui->bk != NULL) {
        AronCmdList cmds;
        aron_cmdlist_init(&cmds, &ui->frame_arena);

        aron__emit_node_cmds(ui, ui->layout_tree.root, &cmds);

        for (int i = 0; i < ui->overlay_count; ++i) {
            AronOverlayLayer *ov = &ui->overlays[i];
            if (ov->blocking && ov->scrim.a > 0u) {
                AronCmdRect scrim_rc;
                memset(&scrim_rc, 0, sizeof(scrim_rc));
                scrim_rc.bounds = (AronRect){0.0f, 0.0f, lw, lh};
                scrim_rc.color = ov->scrim;
                aron_cmd_push_rect(&cmds, &scrim_rc);
            }
            if (ov->tree.root != NULL) {
                aron__emit_node_cmds(ui, ov->tree.root, &cmds);
            }
        }

        AronColor clear_col = ui->theme.canvas;
        if (ui->backdrop != ARON_BACKDROP_SOLID) {
            clear_col.a = 0u;
        }
        if (ui->bk_ops->begin_frame(ui->bk, clear_col)) {
            (void)ui->bk_ops->submit_cmds(ui->bk, cmds.items, cmds.count);
            (void)ui->bk_ops->end_frame(ui->bk);
        }
        if (ui->deferred_dwm_sync) {
            ui->deferred_dwm_sync = false;
            if (ui->plat_ops != NULL && ui->plat_win != NULL && ui->plat_ops->sync_dwm_chrome != NULL) {
                (void)ui->plat_ops->sync_dwm_chrome(ui->plat_win, ui->theme.dark, ui->backdrop);
            }
        }
    }

    ui->needs_relayout = false;
    ui->needs_paint = false;
    aron__ctx_clear_transient_inputs(ui);

    if (ui->plat_ops != NULL && ui->plat_win != NULL && ui->plat_ops->set_timer != NULL) {
        ui->plat_ops->set_timer(ui->plat_win, 16u, ui->active_animations);
    }
    ui->in_frame = false;
}

/* ---- Platform Event Callbacks ---- */

static void aron__plat_on_event(void *ud, const AronPlatformEvent *ev) {
    AronCtx *ui = (AronCtx *)ud;
    if (ui == NULL || ev == NULL) {
        return;
    }
    switch (ev->type) {
    case ARON_PLAT_EVT_RESIZE: {
        if (ev->width <= 0 || ev->height <= 0) {
            break;
        }
        uint32_t d = ev->dpi >= 96u ? ev->dpi : (ui->dpi >= 96u ? ui->dpi : 96u);
        ui->dpi = d;
        ui->dpi_scale = (float)d / 96.0f;
        int pw = ev->width > 0 ? ev->width : 1;
        int ph = ev->height > 0 ? ev->height : 1;
        ui->logical_w = (int)floorf((float)pw / ui->dpi_scale + 0.5f);
        ui->logical_h = (int)floorf((float)ph / ui->dpi_scale + 0.5f);
        if (ui->logical_w < 1) ui->logical_w = 1;
        if (ui->logical_h < 1) ui->logical_h = 1;
        if (ui->bk_ops != NULL && ui->bk != NULL && ui->bk_ops->resize != NULL) {
            if (!ui->bk_ops->resize(ui->bk, pw, ph, ui->dpi)) {
                (void)ui->bk_ops->reset_device(ui->bk);
            }
        }
        ui->needs_paint = true;
        break;
    }
    case ARON_PLAT_EVT_DPI_CHANGED: {
        uint32_t d = ev->dpi >= 96u ? ev->dpi : 96u;
        ui->dpi = d;
        ui->dpi_scale = (float)d / 96.0f;
        int pw = ev->width > 0 ? ev->width : 1;
        int ph = ev->height > 0 ? ev->height : 1;
        ui->logical_w = (int)floorf((float)pw / ui->dpi_scale + 0.5f);
        ui->logical_h = (int)floorf((float)ph / ui->dpi_scale + 0.5f);
        if (ui->bk_ops != NULL && ui->bk != NULL && ui->bk_ops->resize != NULL) {
            (void)ui->bk_ops->resize(ui->bk, pw, ph, ui->dpi);
        }
        ui->needs_paint = true;
        break;
    }
    case ARON_PLAT_EVT_MOUSE_MOVE:
        ui->mouse_pos = (AronVec2){ev->x, ev->y};
        ui->key_mods = ev->mods;
        ui->needs_paint = true;
        break;
    case ARON_PLAT_EVT_MOUSE_BUTTON: {
        int b = ev->button;
        if (b >= 0 && b < 3) {
            ui->mouse_pos = (AronVec2){ev->x, ev->y};
            ui->key_mods = ev->mods;
            ui->mouse_down[b] = ev->down;
            if (ev->down) {
                ui->focus_visible = false;
                ui->mouse_pressed[b] = true;
            } else {
                ui->mouse_released[b] = true;
            }
            if (ev->double_click) {
                ui->mouse_dblclick = true;
            }
            ui->needs_paint = true;
        }
        break;
    }
    case ARON_PLAT_EVT_MOUSE_WHEEL:
        ui->mouse_pos = (AronVec2){ev->x, ev->y};
        ui->wheel_x += ev->delta_x;
        ui->wheel_y += ev->delta_y;
        ui->key_mods = ev->mods;
        ui->needs_paint = true;
        break;
    case ARON_PLAT_EVT_KEY:
        if ((int)ev->key >= 0 && (int)ev->key < ARON_KEY_SLOTS) {
            ui->key_down[ev->key] = ev->down;
            if (ev->down) {
                ui->key_pressed[ev->key] = true;
            }
            ui->key_repeat = ev->repeat;
            ui->key_mods = ev->mods;
            ui->needs_paint = true;
        }
        break;
    case ARON_PLAT_EVT_TEXT: {
        size_t slen = strlen(ev->utf8);
        if (slen > 0u && ui->text_input_len + slen < sizeof(ui->text_input)) {
            memcpy(ui->text_input + ui->text_input_len, ev->utf8, slen);
            ui->text_input_len += slen;
            ui->text_input[ui->text_input_len] = '\0';
            ui->needs_paint = true;
        }
        break;
    }
    case ARON_PLAT_EVT_FOCUS:
        if (!ev->focused) {
            memset(ui->mouse_down, 0, sizeof(ui->mouse_down));
            memset(ui->key_down, 0, sizeof(ui->key_down));
            ui->active_drag_id = 0u;
        }
        ui->needs_paint = true;
        break;
    case ARON_PLAT_EVT_THEME_CHANGED:
        ui->system_dark = ev->system_dark;
        ui->system_accent = ev->system_accent;
        aron__ctx_sync_theme(ui);
        ui->needs_paint = true;
        break;
    case ARON_PLAT_EVT_PAINT:
        if (ui->bk != NULL && !ui->in_frame) {
            aron__ctx_run_frame(ui, true);
        } else {
            ui->needs_paint = true;
        }
        break;
    case ARON_PLAT_EVT_INVALIDATE:
    case ARON_PLAT_EVT_TIMER:
        ui->needs_paint = true;
        break;
    case ARON_PLAT_EVT_CLOSE:
    default:
        break;
    }
}

static void aron__plat_query_titlebar_hit(void *ud, AronVec2 lpos, bool *out_over_client_ctrl) {
    if (out_over_client_ctrl) {
        *out_over_client_ctrl = false;
    }
    AronCtx *ui = (AronCtx *)ud;
    if (ui == NULL || out_over_client_ctrl == NULL) {
        return;
    }
    if (ui->prev_any_blocking_overlay) {
        *out_over_client_ctrl = true;
        return;
    }
    for (int i = 0; i < ui->titlebar_ctrl_count; ++i) {
        if (aron_rect_contains(ui->titlebar_ctrls[i], lpos)) {
            *out_over_client_ctrl = true;
            return;
        }
    }
}

/* ---- Internal Helper API ---- */

AronId aron_ctx_make_id(AronCtx *ui, const char *label) {
    if (ui == NULL) {
        return aron_hash_cstr(0u, label ? label : "");
    }
    int top = ui->id_depth > 0 ? ui->id_depth - 1 : 0;
    AronId seed = ui->id_stack[top];
    if (label != NULL && label[0] != '\0') {
        return aron_hash_cstr(seed, label);
    }
    uint32_t seq = ++ui->seq_stack[top];
    return aron_hash_bytes(seed, &seq, sizeof(seq));
}

bool aron_ctx_in_clip(const AronCtx *ui, AronVec2 pt) {
    if (ui == NULL) return true;
    for (int i = 0; i < ui->clip_depth; ++i) {
        if (!aron_rect_contains(ui->clip_stack[i], pt)) {
            return false;
        }
    }
    return true;
}

bool aron_ctx_is_occluded(const AronCtx *ui, AronVec2 pt, bool is_overlay) {
    if (ui == NULL || is_overlay) {
        return false;
    }
    if (ui->prev_any_blocking_overlay) {
        return true;
    }
    for (int i = 0; i < ui->prev_overlay_count; ++i) {
        if (aron_rect_contains(ui->prev_overlays[i], pt)) {
            return true;
        }
    }
    return false;
}

bool aron_ctx_hovered(const AronCtx *ui, AronId id, AronRect prev_bounds, bool is_overlay) {
    if (ui == NULL || prev_bounds.w <= 0.0f || prev_bounds.h <= 0.0f) {
        return false;
    }
    if (ui->active_drag_id != 0u && ui->active_drag_id != id) {
        return false;
    }
    if (!aron_rect_contains(prev_bounds, ui->mouse_pos)) {
        return false;
    }
    if (!aron_ctx_in_clip(ui, ui->mouse_pos)) {
        return false;
    }
    if (aron_ctx_is_occluded(ui, ui->mouse_pos, is_overlay)) {
        return false;
    }
    return true;
}

bool aron_ctx_clicked(const AronCtx *ui, AronId id, AronRect prev_bounds, bool is_overlay) {
    if (ui == NULL || !ui->input_active) {
        return false;
    }
    bool hov = aron_ctx_hovered(ui, id, prev_bounds, is_overlay);
    if (ui->mouse_pressed[0] && hov) {
        ((AronCtx *)ui)->active_drag_id = id;
    }
    if (ui->mouse_released[0] && ui->active_drag_id == id && hov) {
        return true;
    }
    return false;
}

void aron_ctx_register_focusable(AronCtx *ui, AronId id) {
    if (ui == NULL || id == 0u || ui->focus_ring_count >= ARON_MAX_FOCUS_RING) {
        return;
    }
    for (int i = 0; i < ui->focus_ring_count; ++i) {
        if (ui->focus_ring[i] == id) return;
    }
    ui->focus_ring[ui->focus_ring_count++] = id;
}

void aron_ctx_set_focus(AronCtx *ui, AronId id) {
    if (ui != NULL) {
        ui->focus_visible = false;
        if (ui->focused_id != id) {
            ui->focused_id = id;
            ui->needs_relayout = true;
        }
    }
}

bool aron_ctx_has_focus(const AronCtx *ui, AronId id) {
    return (ui != NULL && id != 0u && ui->focused_id == id);
}

bool aron_ctx_show_focus_ring(const AronCtx *ui, AronId id) {
    return (ui != NULL && id != 0u && ui->focused_id == id && ui->focus_visible);
}

void aron_ctx_push_clip_bounds(AronCtx *ui, AronRect r) {
    if (ui != NULL && ui->clip_depth < ARON_MAX_CLIP_STACK) {
        ui->clip_stack[ui->clip_depth++] = r;
    }
}

void aron_ctx_pop_clip_bounds(AronCtx *ui) {
    if (ui != NULL && ui->clip_depth > 0) {
        ui->clip_depth--;
    }
}

bool aron_ctx_in_overlay(const AronCtx *ui) {
    return (ui != NULL && ui->active_overlay_idx >= 0);
}

void aron_ctx_begin_overlay(AronCtx *ui, AronId id, float anchor_x, float anchor_y,
                            bool blocking, AronColor scrim) {
    if (ui == NULL || ui->overlay_count >= ARON_MAX_OVERLAYS) {
        return;
    }
    int idx = ui->overlay_count++;
    AronOverlayLayer *ov = &ui->overlays[idx];
    memset(ov, 0, sizeof(*ov));
    ov->id = id;
    ov->anchor_x = anchor_x;
    ov->anchor_y = anchor_y;
    ov->fullscreen = false;
    ov->blocking = blocking;
    ov->scrim = scrim;
    aron_layout_tree_init(&ov->tree, &ui->frame_arena);
    aron_layout_tree_set_state_store(&ov->tree, &ui->state_store);
    ui->active_overlay_idx = idx;
    ui->active_tree = &ov->tree;
}

void aron_ctx_begin_fullscreen_overlay(AronCtx *ui, AronId id, bool blocking, AronColor scrim) {
    aron_ctx_begin_overlay(ui, id, 0.0f, 0.0f, blocking, scrim);
    if (ui != NULL && ui->active_overlay_idx >= 0) {
        ui->overlays[ui->active_overlay_idx].fullscreen = true;
    }
}

void aron_ctx_end_overlay(AronCtx *ui) {
    if (ui == NULL || ui->active_overlay_idx < 0) {
        return;
    }
    AronOverlayLayer *ov = &ui->overlays[ui->active_overlay_idx];
    while (ov->tree.current != NULL) {
        aron_layout_end_node(&ov->tree);
    }
    ui->active_overlay_idx = -1;
    ui->active_tree = &ui->layout_tree;
}

void aron_ctx_request_relayout(AronCtx *ui) {
    if (ui != NULL) {
        ui->needs_relayout = true;
    }
}

void aron_ctx_mark_animating(AronCtx *ui) {
    if (ui != NULL) {
        ui->active_animations = true;
    }
}

void aron_ctx_set_cursor(AronCtx *ui, AronCursor cursor) {
    if (ui != NULL) {
        ui->wanted_cursor = cursor;
    }
}

void aron_ctx_set_last_widget(AronCtx *ui, AronId id, AronRect prev_bounds, bool is_overlay) {
    if (ui != NULL) {
        ui->last_widget_id = id;
        ui->last_widget_prev_bounds = prev_bounds;
        ui->last_widget_is_overlay = is_overlay;
        if (ui->in_titlebar && !is_overlay && prev_bounds.w > 0.0f && prev_bounds.h > 0.0f) {
            aron_ctx_register_titlebar_client_rect(ui, prev_bounds);
        }
    }
}

AronVec2 aron_ctx_measure_text(AronCtx *ui, AronFontRole role, const char *utf8, float max_w, bool wrap) {
    return aron__ctx_measure_cb(ui, role, utf8, max_w, wrap);
}

size_t aron_ctx_hit_test_text_point(AronCtx *ui, AronFontRole role, const char *utf8,
                                    float max_w, bool wrap, float px, float py) {
    if (ui == NULL || ui->bk_ops == NULL || ui->bk == NULL || ui->bk_ops->hit_test_text_point == NULL) {
        return 0u;
    }
    return ui->bk_ops->hit_test_text_point(ui->bk, role, utf8, max_w, wrap, px, py);
}

AronRect aron_ctx_hit_test_text_pos(AronCtx *ui, AronFontRole role, const char *utf8,
                                    float max_w, bool wrap, size_t utf8_byte_pos) {
    if (ui == NULL || ui->bk_ops == NULL || ui->bk == NULL || ui->bk_ops->hit_test_text_pos == NULL) {
        return (AronRect){0.0f, 0.0f, 1.0f, 14.0f};
    }
    return ui->bk_ops->hit_test_text_pos(ui->bk, role, utf8, max_w, wrap, utf8_byte_pos);
}

void aron_ctx_register_titlebar(AronCtx *ui, float h, AronRect min_b, AronRect max_b, AronRect close_b) {
    if (ui == NULL) return;
    ui->has_titlebar = true;
    ui->titlebar_h = h;
    ui->titlebar_min_btn = min_b;
    ui->titlebar_max_btn = max_b;
    ui->titlebar_close_btn = close_b;
}

void aron_ctx_register_titlebar_client_rect(AronCtx *ui, AronRect r) {
    if (ui != NULL && ui->titlebar_ctrl_count < ARON_MAX_TITLEBAR_CTRLS && r.w > 0.0f && r.h > 0.0f) {
        ui->titlebar_ctrls[ui->titlebar_ctrl_count++] = r;
    }
}

void aron_ctx_minimize(AronCtx *ui) {
    if (ui && ui->plat_ops && ui->plat_win && ui->plat_ops->minimize_window) {
        ui->plat_ops->minimize_window(ui->plat_win);
    }
}

void aron_ctx_toggle_maximize(AronCtx *ui) {
    if (ui && ui->plat_ops && ui->plat_win && ui->plat_ops->toggle_maximize_window) {
        ui->plat_ops->toggle_maximize_window(ui->plat_win);
    }
}

void aron_ctx_close(AronCtx *ui) {
    if (ui && ui->plat_ops && ui->plat_win && ui->plat_ops->close_window) {
        ui->plat_ops->close_window(ui->plat_win);
    }
}

bool aron_ctx_is_maximized(const AronCtx *ui) {
    if (ui && ui->plat_ops && ui->plat_win && ui->plat_ops->is_maximized) {
        return ui->plat_ops->is_maximized(ui->plat_win);
    }
    return false;
}

AronImage *aron_ctx_load_image_file(AronCtx *ui, const char *path_utf8, int *w, int *h) {
    if (ui && ui->bk_ops && ui->bk && ui->bk_ops->load_image_file) {
        return ui->bk_ops->load_image_file(ui->bk, path_utf8, w, h);
    }
    return NULL;
}

AronImage *aron_ctx_load_image_mem(AronCtx *ui, const void *bytes, size_t len, int *w, int *h) {
    if (ui && ui->bk_ops && ui->bk && ui->bk_ops->load_image_mem) {
        return ui->bk_ops->load_image_mem(ui->bk, bytes, len, w, h);
    }
    return NULL;
}

void aron_ctx_destroy_image(AronCtx *ui, AronImage *img) {
    if (ui && ui->bk_ops && ui->bk && ui->bk_ops->destroy_image) {
        ui->bk_ops->destroy_image(ui->bk, img);
    }
}

/* ---- Public Core API ---- */

static AronCtx *aron__ctx_alloc(const AronAppConfig *cfg, bool headless,
                                int h_w, int h_h, uint32_t h_dpi) {
    AronCtx *ui = (AronCtx *)calloc(1u, sizeof(AronCtx));
    if (ui == NULL) {
        return NULL;
    }
    aron_arena_init(&ui->frame_arena, 16384u);
    aron_state_store_init(&ui->state_store, 64u);
    ui->theme_mode = cfg ? cfg->theme : ARON_THEME_LIGHT;
    ui->backdrop = cfg ? cfg->backdrop : ARON_BACKDROP_SOLID;
    ui->render = cfg ? cfg->render : NULL;
    ui->user_data = cfg ? cfg->user_data : NULL;
    ui->dt_sec = 0.016f;
    ui->bk_ops = aron_backend_win32_ops();

    if (headless) {
        ui->dpi = h_dpi >= 96u ? h_dpi : 96u;
        ui->dpi_scale = (float)ui->dpi / 96.0f;
        ui->logical_w = h_w > 0 ? h_w : 400;
        ui->logical_h = h_h > 0 ? h_h : 300;
        int pw = (int)floorf((float)ui->logical_w * ui->dpi_scale + 0.5f);
        int ph = (int)floorf((float)ui->logical_h * ui->dpi_scale + 0.5f);
        ui->bk = ui->bk_ops->create_headless_target(pw > 0 ? pw : 1, ph > 0 ? ph : 1, ui->dpi);
        if (ui->bk == NULL) {
            aron_state_store_destroy(&ui->state_store);
            aron_arena_destroy(&ui->frame_arena);
            free(ui);
            return NULL;
        }
        ui->theme = aron_theme_preset_style(ui->theme_mode == ARON_THEME_DARK, ui->theme_style);
        return ui;
    }

    ui->plat_ops = aron_platform_win32_ops();
    ui->system_dark = ui->plat_ops->query_system_dark();
    ui->system_accent = ui->plat_ops->query_system_accent();
    aron__ctx_sync_theme(ui);

    static const AronPlatformCallbacks cbs = {
        .on_event = aron__plat_on_event,
        .query_titlebar_hit = aron__plat_query_titlebar_hit
    };
    AronPlatformWindowCfg wcfg;
    memset(&wcfg, 0, sizeof(wcfg));
    wcfg.title = (cfg && cfg->title) ? cfg->title : "AronUI";
    wcfg.width = (cfg && cfg->width > 0) ? cfg->width : 960;
    wcfg.height = (cfg && cfg->height > 0) ? cfg->height : 640;
    wcfg.min_width = (cfg && cfg->min_width > 0) ? cfg->min_width : 480;
    wcfg.min_height = (cfg && cfg->min_height > 0) ? cfg->min_height : 360;
    wcfg.custom_titlebar = cfg ? cfg->custom_titlebar : true;
    wcfg.hidden = true;
    wcfg.backdrop = ui->backdrop;
    wcfg.dark = (ui->theme_mode == ARON_THEME_DARK) ||
                (ui->theme_mode == ARON_THEME_SYSTEM && ui->system_dark);
    wcfg.callbacks = &cbs;
    wcfg.user_data = ui;

    ui->plat_win = ui->plat_ops->create_window(&wcfg);
    if (ui->plat_win == NULL) {
        aron_state_store_destroy(&ui->state_store);
        aron_arena_destroy(&ui->frame_arena);
        free(ui);
        return NULL;
    }

    int cw = 0, ch = 0;
    ui->plat_ops->get_client_size(ui->plat_win, &cw, &ch);
    ui->dpi = ui->plat_ops->get_dpi(ui->plat_win);
    ui->dpi_scale = (float)ui->dpi / 96.0f;
    ui->logical_w = (int)floorf((float)(cw > 0 ? cw : 1) / ui->dpi_scale + 0.5f);
    ui->logical_h = (int)floorf((float)(ch > 0 ? ch : 1) / ui->dpi_scale + 0.5f);
    if (ui->logical_w < 1) ui->logical_w = 1;
    if (ui->logical_h < 1) ui->logical_h = 1;

    ui->backdrop = ui->plat_ops->sync_dwm_chrome(ui->plat_win, wcfg.dark, ui->backdrop);
    ui->bk = ui->bk_ops->create_window_target(
        ui->plat_ops->get_native_handle(ui->plat_win),
        cw > 0 ? cw : 1, ch > 0 ? ch : 1, ui->dpi, ui->backdrop);
    aron_theme_apply_backdrop(&ui->theme, ui->backdrop);
    if (ui->bk == NULL) {
        ui->plat_ops->destroy_window(ui->plat_win);
        aron_state_store_destroy(&ui->state_store);
        aron_arena_destroy(&ui->frame_arena);
        free(ui);
        return NULL;
    }
    ui->needs_paint = true;
    return ui;
}

static void aron__ctx_free(AronCtx *ui) {
    if (ui == NULL) return;
    if (ui->bk_ops && ui->bk) {
        ui->bk_ops->destroy(ui->bk);
        ui->bk = NULL;
    }
    if (ui->plat_ops && ui->plat_win) {
        ui->plat_ops->destroy_window(ui->plat_win);
        ui->plat_win = NULL;
    }
    aron_state_store_destroy(&ui->state_store);
    aron_arena_destroy(&ui->frame_arena);
    free(ui);
}

AronWindow *aron_window_create(const AronAppConfig *cfg) {
    if (cfg == NULL || cfg->render == NULL) {
        return NULL;
    }
    AronCtx *ui = aron__ctx_alloc(cfg, false, 0, 0, 96u);
    if (ui == NULL) {
        return NULL;
    }
    AronWindow *win = (AronWindow *)calloc(1u, sizeof(AronWindow));
    if (win == NULL) {
        aron__ctx_free(ui);
        return NULL;
    }
    win->ctx = ui;
    win->owns_plat = true;
    return win;
}

int aron_window_run(AronWindow *win) {
    if (win == NULL || win->ctx == NULL) {
        return 1;
    }
    AronCtx *ui = win->ctx;
    ui->plat_ops->show_window(ui->plat_win, true);
    aron__ctx_run_frame(ui, true);

    bool quit = false;
    while (!quit) {
        if (!ui->plat_ops->pump_events(ui->plat_win, &quit) || quit) {
            break;
        }
        if (ui->needs_paint || ui->needs_relayout) {
            aron__ctx_run_frame(ui, true);
        } else {
            ui->plat_ops->wait_message(ui->plat_win);
        }
    }
    return 0;
}

void aron_window_destroy(AronWindow *win) {
    if (win == NULL) return;
    aron__ctx_free(win->ctx);
    free(win);
}

int aron_run(const AronAppConfig *cfg) {
    AronWindow *win = aron_window_create(cfg);
    if (win == NULL) {
        return 1;
    }
    int rc = aron_window_run(win);
    aron_window_destroy(win);
    return rc;
}

void aron_invalidate(AronCtx *ui) {
    if (ui != NULL) {
        if (ui->in_frame) {
            ui->active_animations = true;
        } else {
            ui->needs_paint = true;
            ui->needs_relayout = true;
        }
    }
}

void aron_post_invalidate(AronWindow *win) {
    if (win && win->ctx && win->ctx->plat_ops && win->ctx->plat_win &&
        win->ctx->plat_ops->post_invalidate) {
        win->ctx->plat_ops->post_invalidate(win->ctx->plat_win);
    }
}

void aron_push_id(AronCtx *ui, const char *str_id) {
    if (ui == NULL || ui->id_depth >= ARON_MAX_ID_STACK) return;
    AronId next = aron_hash_cstr(ui->id_stack[ui->id_depth - 1], str_id ? str_id : "");
    ui->id_stack[ui->id_depth] = next;
    ui->seq_stack[ui->id_depth] = 0u;
    ui->id_depth++;
}

void aron_push_id_int(AronCtx *ui, int idx) {
    if (ui == NULL || ui->id_depth >= ARON_MAX_ID_STACK) return;
    AronId next = aron_hash_bytes(ui->id_stack[ui->id_depth - 1], &idx, sizeof(idx));
    ui->id_stack[ui->id_depth] = next;
    ui->seq_stack[ui->id_depth] = 0u;
    ui->id_depth++;
}

void aron_pop_id(AronCtx *ui) {
    if (ui != NULL && ui->id_depth > 1) {
        ui->id_depth--;
    }
}

const AronTheme *aron_get_theme(const AronCtx *ui) {
    return (ui != NULL) ? &ui->theme : NULL;
}

void aron_set_theme_mode(AronCtx *ui, AronThemeMode mode) {
    if (ui == NULL) return;
    if (ui->theme_mode != mode) {
        ui->theme_mode = mode;
        aron__ctx_sync_theme(ui);
        aron_invalidate(ui);
    }
}

AronThemeMode aron_get_theme_mode(const AronCtx *ui) {
    return (ui != NULL) ? ui->theme_mode : ARON_THEME_LIGHT;
}

void aron_set_theme_style(AronCtx *ui, AronThemeStyle style) {
    if (ui == NULL) return;
    if (ui->theme_style != style) {
        ui->theme_style = style;
        aron__ctx_sync_theme(ui);
        aron_invalidate(ui);
    }
}

AronThemeStyle aron_get_theme_style(const AronCtx *ui) {
    return (ui != NULL) ? ui->theme_style : ARON_STYLE_FLUENT;
}

void aron_set_backdrop(AronCtx *ui, AronBackdropMode mode) {
    if (ui == NULL) return;
    if (ui->backdrop != mode) {
        ui->backdrop = mode;
        aron__ctx_sync_theme(ui);
        aron_invalidate(ui);
    }
}

AronBackdropMode aron_get_backdrop(const AronCtx *ui) {
    return (ui != NULL) ? ui->backdrop : ARON_BACKDROP_SOLID;
}

float aron_get_dpi_scale(const AronCtx *ui) {
    return (ui != NULL && ui->dpi_scale > 0.0f) ? ui->dpi_scale : 1.0f;
}

float aron_get_width(const AronCtx *ui) {
    return (ui != NULL) ? (float)ui->logical_w : 0.0f;
}

float aron_get_height(const AronCtx *ui) {
    return (ui != NULL) ? (float)ui->logical_h : 0.0f;
}

void aron_begin_box(AronCtx *ui, const AronBoxCfg *cfg) {
    if (ui == NULL || ui->active_tree == NULL) return;
    AronId id = (cfg && cfg->id) ? aron_ctx_make_id(ui, cfg->id) : aron_ctx_make_id(ui, NULL);
    (void)aron_layout_begin_node(ui->active_tree, id, cfg);
}

void aron_begin_row(AronCtx *ui, const AronBoxCfg *cfg) {
    AronBoxCfg copy;
    if (cfg != NULL) {
        copy = *cfg;
    } else {
        memset(&copy, 0, sizeof(copy));
    }
    copy.dir = ARON_DIR_ROW;
    aron_begin_box(ui, &copy);
}

void aron_begin_col(AronCtx *ui, const AronBoxCfg *cfg) {
    AronBoxCfg copy;
    if (cfg != NULL) {
        copy = *cfg;
    } else {
        memset(&copy, 0, sizeof(copy));
    }
    copy.dir = ARON_DIR_COL;
    aron_begin_box(ui, &copy);
}

void aron_end_box(AronCtx *ui) {
    if (ui == NULL || ui->active_tree == NULL) return;
    aron_layout_end_node(ui->active_tree);
}

bool aron_clipboard_set(AronCtx *ui, const char *utf8) {
    if (ui == NULL) return false;
    if (ui->plat_ops && ui->plat_win && ui->plat_ops->clipboard_set_utf8) {
        return ui->plat_ops->clipboard_set_utf8(ui->plat_win, utf8);
    }
    if (utf8 == NULL) utf8 = "";
    size_t n = strlen(utf8);
    if (n >= sizeof(ui->headless_clipboard)) n = sizeof(ui->headless_clipboard) - 1u;
    memcpy(ui->headless_clipboard, utf8, n);
    ui->headless_clipboard[n] = '\0';
    return true;
}

bool aron_clipboard_get(AronCtx *ui, char *out, size_t cap) {
    if (ui == NULL || out == NULL || cap == 0u) return false;
    if (ui->plat_ops && ui->plat_win && ui->plat_ops->clipboard_get_utf8) {
        return ui->plat_ops->clipboard_get_utf8(ui->plat_win, out, cap);
    }
    size_t n = strlen(ui->headless_clipboard);
    if (n >= cap) n = cap - 1u;
    memcpy(out, ui->headless_clipboard, n);
    out[n] = '\0';
    return true;
}

bool aron_dialog_open_file(AronCtx *ui, const char *filter_desc,
                           const char *filter_pat, char *out_utf8, size_t cap) {
    if (ui && ui->plat_ops && ui->plat_win && ui->plat_ops->dialog_open_file) {
        return ui->plat_ops->dialog_open_file(ui->plat_win, filter_desc, filter_pat, out_utf8, cap);
    }
    return false;
}

bool aron_dialog_save_file(AronCtx *ui, const char *filter_desc,
                           const char *filter_pat, const char *def_ext,
                           char *out_utf8, size_t cap) {
    if (ui && ui->plat_ops && ui->plat_win && ui->plat_ops->dialog_save_file) {
        return ui->plat_ops->dialog_save_file(ui->plat_win, filter_desc, filter_pat, def_ext, out_utf8, cap);
    }
    return false;
}

/* ---- Headless Tester API ---- */

struct AronTester {
    AronCtx *ctx;
};

AronTester *aron_tester_create(int w, int h, uint32_t dpi, AronRenderFn render, void *user_data) {
    if (render == NULL) return NULL;
    AronAppConfig cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.width = w > 0 ? w : 400;
    cfg.height = h > 0 ? h : 300;
    cfg.theme = ARON_THEME_LIGHT;
    cfg.backdrop = ARON_BACKDROP_SOLID;
    cfg.render = render;
    cfg.user_data = user_data;

    AronCtx *ui = aron__ctx_alloc(&cfg, true, cfg.width, cfg.height, dpi);
    if (ui == NULL) {
        return NULL;
    }
    AronTester *t = (AronTester *)calloc(1u, sizeof(AronTester));
    if (t == NULL) {
        aron__ctx_free(ui);
        return NULL;
    }
    t->ctx = ui;
    return t;
}

void aron_tester_destroy(AronTester *t) {
    if (t == NULL) return;
    aron__ctx_free(t->ctx);
    free(t);
}

void aron_tester_render(AronTester *t) {
    if (t != NULL && t->ctx != NULL) {
        aron__ctx_run_frame(t->ctx, true);
    }
}

void aron_tester_mouse_move(AronTester *t, float x, float y) {
    if (t == NULL || t->ctx == NULL) return;
    t->ctx->mouse_pos = (AronVec2){x, y};
    aron__ctx_run_frame(t->ctx, true);
}

void aron_tester_mouse_down(AronTester *t, float x, float y) {
    if (t == NULL || t->ctx == NULL) return;
    t->ctx->mouse_pos = (AronVec2){x, y};
    t->ctx->mouse_down[0] = true;
    t->ctx->mouse_pressed[0] = true;
    aron__ctx_run_frame(t->ctx, true);
}

void aron_tester_mouse_up(AronTester *t, float x, float y) {
    if (t == NULL || t->ctx == NULL) return;
    t->ctx->mouse_pos = (AronVec2){x, y};
    t->ctx->mouse_down[0] = false;
    t->ctx->mouse_released[0] = true;
    aron__ctx_run_frame(t->ctx, true);
}

void aron_tester_mouse_click(AronTester *t, float x, float y) {
    aron_tester_mouse_down(t, x, y);
    aron_tester_mouse_up(t, x, y);
}

void aron_tester_mouse_wheel(AronTester *t, float x, float y, float delta) {
    if (t == NULL || t->ctx == NULL) return;
    t->ctx->mouse_pos = (AronVec2){x, y};
    t->ctx->wheel_y += delta;
    aron__ctx_run_frame(t->ctx, true);
}

void aron_tester_key(AronTester *t, AronKey key, uint32_t mods, bool down) {
    if (t == NULL || t->ctx == NULL) return;
    if ((int)key >= 0 && (int)key < ARON_KEY_SLOTS) {
        t->ctx->key_down[key] = down;
        if (down) {
            t->ctx->key_pressed[key] = true;
        }
        t->ctx->key_mods = mods;
        aron__ctx_run_frame(t->ctx, true);
    }
}

void aron_tester_text(AronTester *t, const char *utf8) {
    if (t == NULL || t->ctx == NULL || utf8 == NULL) return;
    size_t len = strlen(utf8);
    if (len >= sizeof(t->ctx->text_input)) len = sizeof(t->ctx->text_input) - 1u;
    memcpy(t->ctx->text_input, utf8, len);
    t->ctx->text_input[len] = '\0';
    t->ctx->text_input_len = len;
    aron__ctx_run_frame(t->ctx, true);
}

void aron_tester_step_ms(AronTester *t, float ms) {
    if (t == NULL || t->ctx == NULL) return;
    t->ctx->dt_sec = (ms > 0.0f) ? (ms * 0.001f) : 0.016f;
    if (t->ctx->dt_sec > 0.1f) t->ctx->dt_sec = 0.1f;
    aron__ctx_run_frame(t->ctx, true);
}

void aron_tester_set_dpi(AronTester *t, uint32_t dpi) {
    if (t == NULL || t->ctx == NULL) return;
    uint32_t d = dpi >= 96u ? dpi : 96u;
    t->ctx->dpi = d;
    t->ctx->dpi_scale = (float)d / 96.0f;
    int pw = (int)floorf((float)t->ctx->logical_w * t->ctx->dpi_scale + 0.5f);
    int ph = (int)floorf((float)t->ctx->logical_h * t->ctx->dpi_scale + 0.5f);
    if (t->ctx->bk_ops && t->ctx->bk && t->ctx->bk_ops->resize) {
        (void)t->ctx->bk_ops->resize(t->ctx->bk, pw > 0 ? pw : 1, ph > 0 ? ph : 1, d);
    }
}

AronCtx *aron_tester_ctx(AronTester *t) {
    return (t != NULL) ? t->ctx : NULL;
}

bool aron_tester_get_rect(AronTester *t, const char *id_label, AronRect *out_rect) {
    if (t == NULL || t->ctx == NULL || id_label == NULL || out_rect == NULL) {
        return false;
    }
    AronCtx *ui = t->ctx;
    AronLayoutNode *n = aron_layout_find_node_by_str(&ui->layout_tree, id_label);
    if (n != NULL) {
        *out_rect = n->bounds;
        return true;
    }
    for (int i = 0; i < ui->overlay_count; ++i) {
        n = aron_layout_find_node_by_str(&ui->overlays[i].tree, id_label);
        if (n != NULL) {
            *out_rect = n->bounds;
            return true;
        }
    }
    AronId hid = aron_hash_cstr(0u, id_label);
    if (aron_layout_get_rect(&ui->layout_tree, hid, out_rect)) {
        return true;
    }
    for (int i = 0; i < ui->overlay_count; ++i) {
        if (aron_layout_get_rect(&ui->overlays[i].tree, hid, out_rect)) {
            return true;
        }
    }
    return false;
}

AronColor aron_tester_sample_pixel(AronTester *t, int px, int py) {
    if (t == NULL || t->ctx == NULL || t->ctx->bk_ops == NULL || t->ctx->bk == NULL) {
        return aron_rgba(0u, 0u, 0u, 0u);
    }
    return t->ctx->bk_ops->sample_pixel(t->ctx->bk, px, py);
}

bool aron_tester_save_png(AronTester *t, const char *path_utf8) {
    if (t == NULL || t->ctx == NULL || t->ctx->bk_ops == NULL || t->ctx->bk == NULL) {
        return false;
    }
    return t->ctx->bk_ops->save_png(t->ctx->bk, path_utf8);
}
