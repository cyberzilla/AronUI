#include "core/aron_internal.h"
#include "aronui/aron_widgets.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

typedef struct AronTextBoxPaint {
    const char *disp_text;
    size_t disp_len;
    const char *placeholder;
    bool is_empty;
    bool focused;
    bool multiline;
    size_t disp_caret;
    size_t disp_sel_a;
    size_t disp_sel_b;
    float scroll_x;
    float scroll_y;
    AronColor text_color;
    AronColor placeholder_color;
    AronColor sel_color;
    AronColor accent_color;
} AronTextBoxPaint;

static size_t aron__safe_strlen(const char *buf, size_t cap) {
    if (buf == NULL || cap == 0u) return 0u;
    const char *nul = (const char *)memchr(buf, '\0', cap);
    if (nul != NULL) {
        return (size_t)(nul - buf);
    }
    return cap - 1u;
}

static size_t aron__utf8_snap_floor(const char *s, size_t len, size_t pos) {
    if (pos > len) pos = len;
    if (pos == 0u || pos == len) return pos;
    while (pos > 0u && (((uint8_t)s[pos] & 0xC0u) == 0x80u)) {
        pos--;
    }
    return pos;
}

static size_t aron__byte_to_cp(const char *s, size_t len, size_t byte_pos) {
    size_t pos = aron__utf8_snap_floor(s, len, byte_pos);
    size_t cp = 0u;
    size_t i = 0u;
    while (i < pos && i < len) {
        i = aron_utf8_next(s, len, i);
        cp++;
    }
    return cp;
}

static size_t aron__cp_to_byte(const char *s, size_t len, size_t target_cp) {
    size_t cp = 0u;
    size_t i = 0u;
    while (i < len && cp < target_cp) {
        i = aron_utf8_next(s, len, i);
        cp++;
    }
    return i;
}

static void aron__delete_range(char *buf, size_t *len, size_t a, size_t b) {
    if (a >= b || b > *len) return;
    memmove(buf + a, buf + b, *len - b + 1u);
    *len -= (b - a);
}

static size_t aron__line_start(const char *s, size_t pos) {
    while (pos > 0u && s[pos - 1u] != '\n') {
        pos--;
    }
    return pos;
}

static size_t aron__line_end(const char *s, size_t len, size_t pos) {
    while (pos < len && s[pos] != '\n') {
        pos++;
    }
    return pos;
}

static void aron__paint_textbox(AronCtx *ui, const AronLayoutNode *node,
                                AronCmdList *cmds, void *data) {
    const AronTextBoxPaint *p = (const AronTextBoxPaint *)data;
    if (ui == NULL || node == NULL || cmds == NULL || p == NULL) {
        return;
    }

    AronRect b = node->bounds;
    float pad_x = 10.0f;
    float pad_y = p->multiline ? 8.0f : 6.0f;
    AronRect inner = {
        b.x + pad_x,
        b.y + pad_y,
        b.w - pad_x * 2.0f,
        b.h - pad_y * 2.0f
    };
    if (inner.w < 1.0f) inner.w = 1.0f;
    if (inner.h < 1.0f) inner.h = 1.0f;

    /* WinUI 3 style subtle bottom focus accent bar */
    if (p->focused && b.h >= 4.0f) {
        AronCmdRect fbar;
        memset(&fbar, 0, sizeof(fbar));
        fbar.bounds = (AronRect){b.x + 2.0f, b.y + b.h - 2.0f, b.w - 4.0f, 2.0f};
        fbar.radius = 1.0f;
        fbar.color = p->accent_color;
        aron_cmd_push_rect(cmds, &fbar);
    }

    aron_cmd_push_clip(cmds, inner, 0.0f);

    float wrap_w = p->multiline ? inner.w : 100000.0f;
    AronRect text_draw_bounds = {
        inner.x - p->scroll_x,
        p->multiline ? (inner.y - p->scroll_y) : inner.y,
        p->multiline ? inner.w : 100000.0f,
        p->multiline ? 100000.0f : inner.h
    };
    if (!p->multiline) {
        AronVec2 tm = aron_ctx_measure_text(ui, ARON_FONT_BODY, p->is_empty ? "Ay" : p->disp_text,
                                            100000.0f, false);
        if (tm.y > 0.0f && inner.h > tm.y) {
            text_draw_bounds.y = inner.y + (inner.h - tm.y) * 0.5f;
        }
    }

    /* Selection highlights */
    if (p->focused && p->disp_sel_a < p->disp_sel_b && !p->is_empty) {
        size_t s0 = p->disp_sel_a;
        size_t s1 = p->disp_sel_b;
        if (s1 > p->disp_len) s1 = p->disp_len;
        if (!p->multiline) {
            AronRect r0 = aron_ctx_hit_test_text_pos(ui, ARON_FONT_BODY, p->disp_text, wrap_w, false, s0);
            AronRect r1 = aron_ctx_hit_test_text_pos(ui, ARON_FONT_BODY, p->disp_text, wrap_w, false, s1);
            float x0 = text_draw_bounds.x + r0.x;
            float x1 = text_draw_bounds.x + r1.x;
            if (x1 > x0) {
                AronCmdRect sr;
                memset(&sr, 0, sizeof(sr));
                sr.bounds = (AronRect){x0, text_draw_bounds.y + r0.y, x1 - x0, r0.h > 0.0f ? r0.h : 18.0f};
                sr.radius = 2.0f;
                sr.color = p->sel_color;
                aron_cmd_push_rect(cmds, &sr);
            }
        } else {
            /* Line-by-line selection rects for multiline */
            size_t cur = s0;
            while (cur < s1) {
                size_t le = aron__line_end(p->disp_text, p->disp_len, cur);
                size_t seg_end = (le < s1) ? le : s1;
                AronRect r0 = aron_ctx_hit_test_text_pos(ui, ARON_FONT_BODY, p->disp_text, wrap_w, true, cur);
                AronRect r1 = aron_ctx_hit_test_text_pos(ui, ARON_FONT_BODY, p->disp_text, wrap_w, true, seg_end);
                float sx0 = text_draw_bounds.x + r0.x;
                float sx1 = text_draw_bounds.x + r1.x;
                if (seg_end < s1 && sx1 <= sx0) {
                    sx1 = sx0 + 6.0f;
                }
                if (sx1 > sx0) {
                    AronCmdRect sr;
                    memset(&sr, 0, sizeof(sr));
                    sr.bounds = (AronRect){sx0, text_draw_bounds.y + r0.y, sx1 - sx0, r0.h > 0.0f ? r0.h : 18.0f};
                    sr.color = p->sel_color;
                    aron_cmd_push_rect(cmds, &sr);
                }
                cur = (le < s1) ? (le + 1u) : s1;
            }
        }
    }

    /* Text or placeholder */
    if (p->is_empty) {
        if (p->placeholder != NULL && p->placeholder[0] != '\0') {
            aron_cmd_push_text(cmds, ARON_FONT_BODY, p->placeholder, text_draw_bounds,
                               p->placeholder_color, ARON_TEXT_ALIGN_LEFT, p->multiline);
        }
    } else {
        aron_cmd_push_text(cmds, ARON_FONT_BODY, p->disp_text, text_draw_bounds,
                           p->text_color, ARON_TEXT_ALIGN_LEFT, p->multiline);
    }

    /* Caret */
    if (p->focused) {
        AronRect cr = aron_ctx_hit_test_text_pos(ui, ARON_FONT_BODY,
                                                 p->is_empty ? "" : p->disp_text,
                                                 wrap_w, p->multiline,
                                                 p->is_empty ? 0u : p->disp_caret);
        AronCmdRect bar;
        memset(&bar, 0, sizeof(bar));
        bar.bounds = (AronRect){
            text_draw_bounds.x + cr.x,
            text_draw_bounds.y + cr.y,
            1.5f,
            cr.h > 0.0f ? cr.h : 18.0f
        };
        bar.color = p->accent_color;
        aron_cmd_push_rect(cmds, &bar);
    }

    aron_cmd_pop_clip(cmds);
}

bool aron_textbox(AronCtx *ui, const char *id_str, char *buf, size_t cap, const AronTextBoxCfg *opt_cfg) {
    if (ui == NULL || ui->active_tree == NULL || buf == NULL || cap == 0u) {
        return false;
    }
    const AronTheme *th = aron_get_theme(ui);
    AronTextBoxCfg cfg = {NULL, 0.0f, 0.0f, false, false, false};
    if (opt_cfg != NULL) {
        cfg = *opt_cfg;
    }

    AronId id = aron_ctx_make_id(ui, id_str);
    bool is_new = false;
    AronWidgetState *st = aron_state_get(&ui->state_store, id, ui->frame_index, &is_new);
    bool is_ov = aron_ctx_in_overlay(ui);
    aron_ctx_register_focusable(ui, id);

    size_t len = aron__safe_strlen(buf, cap);
    if (st != NULL) {
        if (is_new) {
            st->caret = len;
            st->sel_anchor = len;
        }
        st->caret = aron__utf8_snap_floor(buf, len, st->caret);
        st->sel_anchor = aron__utf8_snap_floor(buf, len, st->sel_anchor);
    }

    /* Build password display string if masked */
    const char *disp = buf;
    size_t disp_len = len;
    if (cfg.password && len > 0u) {
        size_t n_cp = aron__byte_to_cp(buf, len, len);
        size_t need = n_cp * 3u + 1u;
        char *masked = (char *)aron_arena_alloc(&ui->frame_arena, need, 1u);
        if (masked != NULL) {
            for (size_t i = 0u; i < n_cp; ++i) {
                masked[i * 3u + 0u] = '\xE2';
                masked[i * 3u + 1u] = '\x80';
                masked[i * 3u + 2u] = '\xA2';
            }
            masked[n_cp * 3u] = '\0';
            disp = masked;
            disp_len = n_cp * 3u;
        }
    }

    AronRect prev = (st != NULL) ? st->prev_bounds : (AronRect){0};
    bool hovered = (st != NULL) && aron_ctx_hovered(ui, id, prev, is_ov);
    bool focused = aron_ctx_has_focus(ui, id);
    if (hovered) {
        aron_ctx_set_cursor(ui, ARON_CURSOR_IBEAM);
    }

    float pad_x = 10.0f;
    float pad_y = cfg.multiline ? 8.0f : 6.0f;
    float inner_w = (prev.w > pad_x * 2.0f) ? (prev.w - pad_x * 2.0f) : 200.0f;
    float inner_h = (prev.h > pad_y * 2.0f) ? (prev.h - pad_y * 2.0f) : 24.0f;
    float wrap_w = cfg.multiline ? inner_w : 100000.0f;

    /* Pointer hit testing -> focus, caret placement, drag select */
    if (st != NULL && ui->input_active) {
        bool mouse_drag = (ui->active_drag_id == id && ui->mouse_down[0]);
        if ((ui->mouse_pressed[0] && hovered) || mouse_drag) {
            if (ui->mouse_pressed[0] && hovered) {
                aron_ctx_set_focus(ui, id);
                focused = true;
                ui->active_drag_id = id;
            }
            float rx = ui->mouse_pos.x - (prev.x + pad_x) + st->text_scroll_x;
            float ry = ui->mouse_pos.y - (prev.y + pad_y) + (cfg.multiline ? st->scroll_y : 0.0f);
            if (!cfg.multiline) ry = 4.0f;
            size_t dpos = aron_ctx_hit_test_text_point(ui, ARON_FONT_BODY, disp, wrap_w, cfg.multiline, rx, ry);
            size_t bpos = cfg.password ? aron__cp_to_byte(buf, len, dpos / 3u) : aron__utf8_snap_floor(buf, len, dpos);
            st->caret = bpos;
            if (ui->mouse_pressed[0] && ((ui->key_mods & ARON_MOD_SHIFT) == 0u)) {
                st->sel_anchor = bpos;
            }
            if (ui->mouse_dblclick && hovered) {
                /* Word select around caret */
                size_t s = st->caret;
                size_t e = st->caret;
                while (s > 0u && buf[s - 1u] != ' ' && buf[s - 1u] != '\n' && buf[s - 1u] != '\t') s--;
                while (e < len && buf[e] != ' ' && buf[e] != '\n' && buf[e] != '\t') e++;
                st->sel_anchor = aron__utf8_snap_floor(buf, len, s);
                st->caret = aron__utf8_snap_floor(buf, len, e);
            }
        }
        if (cfg.multiline && hovered && (ui->wheel_y != 0.0f)) {
            st->scroll_y -= ui->wheel_y * 24.0f;
            if (st->scroll_y < 0.0f) st->scroll_y = 0.0f;
        }
    }

    bool modified = false;
    if (ui->input_active && focused && st != NULL) {
        bool shift = (ui->key_mods & ARON_MOD_SHIFT) != 0u;
        bool ctrl = (ui->key_mods & ARON_MOD_CTRL) != 0u;
        size_t sa = st->caret < st->sel_anchor ? st->caret : st->sel_anchor;
        size_t sb = st->caret > st->sel_anchor ? st->caret : st->sel_anchor;
        bool has_sel = (sa < sb);

        if (ctrl && ui->key_pressed[ARON_KEY_A]) {
            st->sel_anchor = 0u;
            st->caret = len;
        }
        if (ctrl && ui->key_pressed[ARON_KEY_C] && !cfg.password && has_sel) {
            size_t n = sb - sa;
            char *clip = (char *)aron_arena_alloc(&ui->frame_arena, n + 1u, 1u);
            if (clip != NULL) {
                memcpy(clip, buf + sa, n);
                clip[n] = '\0';
                (void)aron_clipboard_set(ui, clip);
            }
        }
        if (ctrl && ui->key_pressed[ARON_KEY_X] && !cfg.password && !cfg.readonly && has_sel) {
            size_t n = sb - sa;
            char *clip = (char *)aron_arena_alloc(&ui->frame_arena, n + 1u, 1u);
            if (clip != NULL) {
                memcpy(clip, buf + sa, n);
                clip[n] = '\0';
                (void)aron_clipboard_set(ui, clip);
            }
            aron__delete_range(buf, &len, sa, sb);
            st->caret = st->sel_anchor = sa;
            modified = true;
        }
        if (ctrl && ui->key_pressed[ARON_KEY_V] && !cfg.readonly) {
            char clip_buf[2048];
            if (aron_clipboard_get(ui, clip_buf, sizeof(clip_buf))) {
                if (has_sel) {
                    aron__delete_range(buf, &len, sa, sb);
                    st->caret = st->sel_anchor = sa;
                }
                if (!cfg.multiline) {
                    for (size_t k = 0u; clip_buf[k] != '\0'; ++k) {
                        if (clip_buf[k] == '\r' || clip_buf[k] == '\n') clip_buf[k] = ' ';
                    }
                }
                if (aron_utf8_insert_capped(buf, cap, &st->caret, clip_buf, strlen(clip_buf))) {
                    len = aron__safe_strlen(buf, cap);
                    st->sel_anchor = st->caret;
                    modified = true;
                }
            }
        }

        if (ui->key_pressed[ARON_KEY_LEFT]) {
            if (!shift && has_sel) {
                st->caret = sa;
            } else {
                st->caret = aron_utf8_prev(buf, st->caret);
            }
            if (!shift) st->sel_anchor = st->caret;
        }
        if (ui->key_pressed[ARON_KEY_RIGHT]) {
            if (!shift && has_sel) {
                st->caret = sb;
            } else {
                st->caret = aron_utf8_next(buf, len, st->caret);
            }
            if (!shift) st->sel_anchor = st->caret;
        }
        if (ui->key_pressed[ARON_KEY_HOME]) {
            st->caret = cfg.multiline ? aron__line_start(buf, st->caret) : 0u;
            if (!shift) st->sel_anchor = st->caret;
        }
        if (ui->key_pressed[ARON_KEY_END]) {
            st->caret = cfg.multiline ? aron__line_end(buf, len, st->caret) : len;
            if (!shift) st->sel_anchor = st->caret;
        }

        if (!cfg.readonly) {
            sa = st->caret < st->sel_anchor ? st->caret : st->sel_anchor;
            sb = st->caret > st->sel_anchor ? st->caret : st->sel_anchor;
            has_sel = (sa < sb);

            if (ui->key_pressed[ARON_KEY_BACKSPACE]) {
                if (has_sel) {
                    aron__delete_range(buf, &len, sa, sb);
                    st->caret = st->sel_anchor = sa;
                    modified = true;
                } else if (st->caret > 0u) {
                    size_t prev_c = aron_utf8_prev(buf, st->caret);
                    aron__delete_range(buf, &len, prev_c, st->caret);
                    st->caret = st->sel_anchor = prev_c;
                    modified = true;
                }
            }
            if (ui->key_pressed[ARON_KEY_DELETE]) {
                if (has_sel) {
                    aron__delete_range(buf, &len, sa, sb);
                    st->caret = st->sel_anchor = sa;
                    modified = true;
                } else if (st->caret < len) {
                    size_t next_c = aron_utf8_next(buf, len, st->caret);
                    aron__delete_range(buf, &len, st->caret, next_c);
                    st->sel_anchor = st->caret;
                    modified = true;
                }
            }
            if (cfg.multiline && ui->key_pressed[ARON_KEY_ENTER]) {
                if (has_sel) {
                    aron__delete_range(buf, &len, sa, sb);
                    st->caret = st->sel_anchor = sa;
                }
                if (aron_utf8_insert_capped(buf, cap, &st->caret, "\n", 1u)) {
                    len = aron__safe_strlen(buf, cap);
                    st->sel_anchor = st->caret;
                    modified = true;
                }
            }
            if ((!ctrl || (ui->key_mods & ARON_MOD_ALT) != 0u) && ui->text_input_len > 0u) {
                char clean_in[128];
                size_t ci = 0u;
                for (size_t i = 0u; i < ui->text_input_len && ci + 1u < sizeof(clean_in); ++i) {
                    uint8_t ch = (uint8_t)ui->text_input[i];
                    if (ch >= 0x20u && ch != 0x7Fu) {
                        clean_in[ci++] = (char)ch;
                    }
                }
                clean_in[ci] = '\0';
                if (ci > 0u) {
                    sa = st->caret < st->sel_anchor ? st->caret : st->sel_anchor;
                    sb = st->caret > st->sel_anchor ? st->caret : st->sel_anchor;
                    if (sa < sb) {
                        aron__delete_range(buf, &len, sa, sb);
                        st->caret = st->sel_anchor = sa;
                    }
                    if (aron_utf8_insert_capped(buf, cap, &st->caret, clean_in, ci)) {
                        len = aron__safe_strlen(buf, cap);
                        st->sel_anchor = st->caret;
                        modified = true;
                    }
                }
            }
        }
    }

    if (modified) {
        aron_ctx_request_relayout(ui);
        /* Refresh password mask if buffer changed this frame */
        if (cfg.password && len > 0u) {
            size_t n_cp = aron__byte_to_cp(buf, len, len);
            size_t need = n_cp * 3u + 1u;
            char *masked = (char *)aron_arena_alloc(&ui->frame_arena, need, 1u);
            if (masked != NULL) {
                for (size_t i = 0u; i < n_cp; ++i) {
                    masked[i * 3u + 0u] = '\xE2';
                    masked[i * 3u + 1u] = '\x80';
                    masked[i * 3u + 2u] = '\xA2';
                }
                masked[n_cp * 3u] = '\0';
                disp = masked;
                disp_len = n_cp * 3u;
            }
        } else {
            disp = buf;
            disp_len = len;
        }
    }

    size_t caret_b = (st != NULL) ? st->caret : len;
    size_t anchor_b = (st != NULL) ? st->sel_anchor : len;
    size_t disp_caret = cfg.password ? aron__byte_to_cp(buf, len, caret_b) * 3u : caret_b;
    size_t disp_anchor = cfg.password ? aron__byte_to_cp(buf, len, anchor_b) * 3u : anchor_b;

    /* Ensure caret remains visible inside inner viewport */
    if (focused && st != NULL && len > 0u) {
        AronRect cr = aron_ctx_hit_test_text_pos(ui, ARON_FONT_BODY, disp, wrap_w, cfg.multiline, disp_caret);
        if (!cfg.multiline) {
            if (cr.x - st->text_scroll_x > inner_w - 4.0f) {
                st->text_scroll_x = cr.x - (inner_w - 4.0f);
            } else if (cr.x - st->text_scroll_x < 0.0f) {
                st->text_scroll_x = cr.x;
            }
            if (st->text_scroll_x < 0.0f) st->text_scroll_x = 0.0f;
        } else {
            float ch = (cr.h > 0.0f) ? cr.h : 18.0f;
            if (cr.y + ch - st->scroll_y > inner_h) {
                st->scroll_y = cr.y + ch - inner_h;
            } else if (cr.y - st->scroll_y < 0.0f) {
                st->scroll_y = cr.y;
            }
            if (st->scroll_y < 0.0f) st->scroll_y = 0.0f;
        }
    } else if (st != NULL && len == 0u) {
        st->text_scroll_x = 0.0f;
        st->scroll_y = 0.0f;
    }

    /* Stable string copy for deferred paint command */
    char *paint_str = (disp_len > 0u) ? aron_arena_strdup(&ui->frame_arena, disp) : "";
    if (paint_str == NULL) paint_str = "";

    float default_h = cfg.multiline ? 96.0f : 34.0f;
    AronLayoutNode *node = aron_layout_begin_node(ui->active_tree, id, &(AronBoxCfg){
        .id = id_str,
        .width = (cfg.width > 0.0f) ? ARON_FIXED(cfg.width) : ARON_GROW(1.0f),
        .height = (cfg.height > 0.0f) ? ARON_FIXED(cfg.height) : ARON_FIXED(default_h),
        .radius = th->btn_radius,
        .bg = cfg.readonly ? th->layer_subtle : th->layer_card,
        .border = focused ? th->border_focus : (hovered ? th->text_secondary : th->border_control),
        .border_width = focused ? 1.5f : 1.0f,
        .clip = true
    });
    if (node != NULL) {
        AronTextBoxPaint *tp = (AronTextBoxPaint *)aron_arena_alloc(
            &ui->frame_arena, sizeof(AronTextBoxPaint), _Alignof(AronTextBoxPaint));
        if (tp != NULL) {
            tp->disp_text = paint_str;
            tp->disp_len = disp_len;
            tp->placeholder = cfg.placeholder ? aron_arena_strdup(&ui->frame_arena, cfg.placeholder) : NULL;
            tp->is_empty = (len == 0u);
            tp->focused = focused;
            tp->multiline = cfg.multiline;
            tp->disp_caret = disp_caret;
            tp->disp_sel_a = disp_caret < disp_anchor ? disp_caret : disp_anchor;
            tp->disp_sel_b = disp_caret > disp_anchor ? disp_caret : disp_anchor;
            tp->scroll_x = st ? st->text_scroll_x : 0.0f;
            tp->scroll_y = st ? st->scroll_y : 0.0f;
            tp->text_color = cfg.readonly ? th->text_secondary : th->text_primary;
            tp->placeholder_color = th->text_disabled;
            tp->sel_color = aron_rgba(th->accent.r, th->accent.g, th->accent.b, th->dark ? 95u : 65u);
            tp->accent_color = th->accent;
            node->paint_fn = aron__paint_textbox;
            node->paint_data = tp;
        }
    }
    aron_layout_end_node(ui->active_tree);

    aron_ctx_set_last_widget(ui, id, prev, is_ov);
    return modified;
}
