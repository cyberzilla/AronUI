#include "core/aron_internal.h"

#include <math.h>
#include <stdalign.h>
#include <string.h>

static bool aron__finite_f(float v) {
    return isfinite(v) != 0;
}

static float aron__nonneg_f(float v) {
    return (aron__finite_f(v) && v > 0.0f) ? v : 0.0f;
}

static float aron__clamp01(float v) {
    if (!aron__finite_f(v) || v <= 0.0f) {
        return 0.0f;
    }
    if (v >= 1.0f) {
        return 1.0f;
    }
    return v;
}

static float aron__clamp_dim_flags(float val, AronSize sz, bool *clamped_min, bool *clamped_max) {
    if (clamped_min != NULL) {
        *clamped_min = false;
    }
    if (clamped_max != NULL) {
        *clamped_max = false;
    }
    float eff_min = aron__nonneg_f(sz.min);
    bool has_max = aron__finite_f(sz.max) && sz.max > 0.0f;
    float eff_max = has_max ? ((sz.max < eff_min) ? eff_min : sz.max) : 0.0f;

    if (!aron__finite_f(val)) {
        if (val > 0.0f) {
            if (has_max) {
                if (clamped_max != NULL) {
                    *clamped_max = true;
                }
                return eff_max;
            }
            return eff_min;
        }
        val = 0.0f;
    } else if (val < 0.0f) {
        val = 0.0f;
    }

    if (val < eff_min) {
        if (clamped_min != NULL) {
            *clamped_min = true;
        }
        return eff_min;
    }
    if (has_max && val > eff_max) {
        if (clamped_max != NULL) {
            *clamped_max = true;
        }
        return eff_max;
    }
    return val;
}

static float aron__clamp_dim(float val, AronSize sz) {
    return aron__clamp_dim_flags(val, sz, NULL, NULL);
}

static AronLayoutNode *aron__layout_alloc_node(AronLayoutTree *tree, AronId id, const AronBoxCfg *cfg) {
    if (tree == NULL || tree->arena == NULL) {
        return NULL;
    }
    if (tree->root != NULL && tree->current == NULL) {
        return NULL;
    }

    AronLayoutNode *node = (AronLayoutNode *)aron_arena_alloc(
        tree->arena, sizeof(AronLayoutNode), alignof(AronLayoutNode));
    if (node == NULL) {
        return NULL;
    }
    memset(node, 0, sizeof(AronLayoutNode));

    if (cfg != NULL) {
        node->cfg = *cfg;
    }

    if (node->cfg.id != NULL) {
        char *dup_id = aron_arena_strdup(tree->arena, node->cfg.id);
        node->id_str = dup_id;
        node->cfg.id = dup_id;
        if (id == 0u && dup_id != NULL) {
            AronId seed = (tree->current != NULL) ? tree->current->id : 0u;
            id = aron_hash_cstr(seed, dup_id);
        }
    }
    node->id = id;

    if (tree->nodes_head == NULL) {
        tree->nodes_head = node;
    } else {
        tree->nodes_tail->next_all = node;
    }
    tree->nodes_tail = node;
    tree->node_count++;

    if (tree->root == NULL) {
        tree->root = node;
    } else if (tree->current != NULL) {
        AronLayoutNode *parent = tree->current;
        node->parent = parent;
        if (parent->first_child == NULL) {
            parent->first_child = node;
        } else {
            parent->last_child->next_sibling = node;
        }
        parent->last_child = node;
        parent->child_count++;
    }

    return node;
}

void aron_layout_tree_init(AronLayoutTree *tree, AronArena *arena) {
    if (tree == NULL) {
        return;
    }
    memset(tree, 0, sizeof(AronLayoutTree));
    tree->arena = arena;
}

void aron_layout_tree_set_state_store(AronLayoutTree *tree, AronStateStore *store) {
    if (tree == NULL) {
        return;
    }
    tree->state_store = store;
}

AronLayoutNode *aron_layout_begin_node(AronLayoutTree *tree, AronId id, const AronBoxCfg *cfg) {
    AronLayoutNode *node = aron__layout_alloc_node(tree, id, cfg);
    if (node == NULL) {
        return NULL;
    }
    if (tree->state_store != NULL && node->id != 0u) {
        AronWidgetState *st = aron_state_find(tree->state_store, node->id);
        if (st != NULL) {
            node->scroll_x = st->scroll_x;
            node->scroll_y = st->scroll_y;
        }
    }
    tree->current = node;
    return node;
}

AronLayoutNode *aron_layout_add_text_node(AronLayoutTree *tree, AronId id, AronFontRole role,
                                          const char *utf8, AronColor color, int align,
                                          bool wrap, const AronBoxCfg *opt_cfg) {
    AronLayoutNode *node = aron__layout_alloc_node(tree, id, opt_cfg);
    if (node == NULL) {
        return NULL;
    }
    node->is_text = true;
    const char *src = (utf8 != NULL) ? utf8 : "";
    char *dup = aron_arena_strdup(tree->arena, src);
    node->text = (dup != NULL) ? dup : "";
    node->font_role = role;
    node->text_color = color;
    node->text_align = align;
    node->text_wrap = wrap;
    return node;
}

void aron_layout_end_node(AronLayoutTree *tree) {
    if (tree == NULL || tree->current == NULL) {
        return;
    }
    tree->current = tree->current->parent;
}

static void aron__pass1_fit_width(AronLayoutNode *node, AronMeasureTextFn measure_fn, void *measure_ctx) {
    if (node->is_text) {
        float pad_x = aron__nonneg_f(node->cfg.padding.left) + aron__nonneg_f(node->cfg.padding.right);
        if (measure_fn != NULL) {
            AronVec2 m = measure_fn(measure_ctx, node->font_role, node->text ? node->text : "", 0.0f, false);
            node->measured_unwrapped.x = aron__nonneg_f(m.x);
            node->measured_unwrapped.y = aron__nonneg_f(m.y);
        } else {
            node->measured_unwrapped = (AronVec2){0.0f, 0.0f};
        }
        if (node->cfg.width.kind == ARON_SIZE_FIXED) {
            node->fit_w = aron__clamp_dim(node->cfg.width.value, node->cfg.width);
        } else {
            node->fit_w = aron__clamp_dim(pad_x + node->measured_unwrapped.x, node->cfg.width);
        }
        return;
    }

    for (AronLayoutNode *c = node->first_child; c != NULL; c = c->next_sibling) {
        aron__pass1_fit_width(c, measure_fn, measure_ctx);
    }

    float pad_x = aron__nonneg_f(node->cfg.padding.left) + aron__nonneg_f(node->cfg.padding.right);
    float gap = aron__nonneg_f(node->cfg.gap);

    if (node->cfg.width.kind == ARON_SIZE_FIXED) {
        node->fit_w = aron__clamp_dim(node->cfg.width.value, node->cfg.width);
        return;
    }

    float content_w = 0.0f;
    if (node->child_count == 0u) {
        content_w = aron__nonneg_f(node->intrinsic_size.x);
    } else if (node->cfg.dir == ARON_DIR_ROW) {
        double sum = 0.0;
        for (AronLayoutNode *c = node->first_child; c != NULL; c = c->next_sibling) {
            float cw = (c->cfg.width.kind == ARON_SIZE_GROW || c->cfg.width.kind == ARON_SIZE_PERCENT)
                           ? aron__clamp_dim(0.0f, c->cfg.width)
                           : c->fit_w;
            sum += (double)cw;
        }
        if (node->child_count > 1u) {
            sum += (double)gap * (double)(node->child_count - 1u);
        }
        content_w = (float)sum;
    } else {
        float max_w = 0.0f;
        for (AronLayoutNode *c = node->first_child; c != NULL; c = c->next_sibling) {
            float cw = (c->cfg.width.kind == ARON_SIZE_GROW || c->cfg.width.kind == ARON_SIZE_PERCENT)
                           ? aron__clamp_dim(0.0f, c->cfg.width)
                           : c->fit_w;
            if (cw > max_w) {
                max_w = cw;
            }
        }
        content_w = max_w;
    }

    node->fit_w = aron__clamp_dim(pad_x + content_w, node->cfg.width);
}

static void aron__layout_resolve_main_axis(AronLayoutNode *parent, bool is_row, float inner_main, float gap) {
    size_t n = parent->child_count;
    if (n == 0u) {
        return;
    }

    float total_gap = (n > 1u) ? (gap * (float)(n - 1u)) : 0.0f;
    double avail = (double)aron__nonneg_f(inner_main) - (double)total_gap;
    if (avail < 0.0) {
        avail = 0.0;
    }

    for (AronLayoutNode *c = parent->first_child; c != NULL; c = c->next_sibling) {
        AronSize sz = is_row ? c->cfg.width : c->cfg.height;
        float fit_val = is_row ? c->fit_w : c->fit_h;
        c->scratch_clamp_dir = 0;

        if (sz.kind == ARON_SIZE_FIXED) {
            c->scratch_main = aron__clamp_dim(sz.value, sz);
            c->scratch_weight = 0.0f;
            c->scratch_frozen = true;
        } else if (sz.kind == ARON_SIZE_PERCENT) {
            float pct = aron__clamp01(sz.value);
            c->scratch_main = aron__clamp_dim(aron__nonneg_f(inner_main) * pct, sz);
            c->scratch_weight = 0.0f;
            c->scratch_frozen = true;
        } else if (sz.kind == ARON_SIZE_FIT) {
            c->scratch_main = aron__clamp_dim(fit_val, sz);
            c->scratch_weight = 0.0f;
            c->scratch_frozen = true;
        } else {
            float w = aron__nonneg_f(sz.value);
            if (w > 0.0f) {
                c->scratch_weight = w;
                c->scratch_frozen = false;
                c->scratch_main = aron__clamp_dim(0.0f, sz);
            } else {
                c->scratch_weight = 0.0f;
                c->scratch_frozen = true;
                c->scratch_main = aron__clamp_dim(0.0f, sz);
            }
        }
    }

    for (;;) {
        double frozen_sum = 0.0;
        double weight_sum = 0.0;
        size_t unfrozen = 0u;

        for (AronLayoutNode *c = parent->first_child; c != NULL; c = c->next_sibling) {
            if (c->scratch_frozen) {
                frozen_sum += (double)c->scratch_main;
            } else {
                weight_sum += (double)c->scratch_weight;
                unfrozen++;
            }
        }

        if (unfrozen == 0u) {
            break;
        }

        double rem = avail - frozen_sum;
        if (rem <= 0.0 || weight_sum <= 0.0) {
            for (AronLayoutNode *c = parent->first_child; c != NULL; c = c->next_sibling) {
                if (!c->scratch_frozen) {
                    AronSize sz = is_row ? c->cfg.width : c->cfg.height;
                    c->scratch_main = aron__clamp_dim(0.0f, sz);
                    c->scratch_frozen = true;
                }
            }
            break;
        }

        double total_violation = 0.0;
        bool any_clamped = false;

        for (AronLayoutNode *c = parent->first_child; c != NULL; c = c->next_sibling) {
            if (c->scratch_frozen) {
                continue;
            }
            AronSize sz = is_row ? c->cfg.width : c->cfg.height;
            double share = rem * ((double)c->scratch_weight / weight_sum);
            bool cmin = false;
            bool cmax = false;
            float clamped = aron__clamp_dim_flags((float)share, sz, &cmin, &cmax);
            c->scratch_main = clamped;
            if (cmin) {
                c->scratch_clamp_dir = 1;
                total_violation += ((double)clamped - share);
                any_clamped = true;
            } else if (cmax) {
                c->scratch_clamp_dir = -1;
                total_violation += ((double)clamped - share);
                any_clamped = true;
            } else {
                c->scratch_clamp_dir = 0;
            }
        }

        if (!any_clamped) {
            break;
        }

        bool froze_any = false;
        if (total_violation > 0.0) {
            for (AronLayoutNode *c = parent->first_child; c != NULL; c = c->next_sibling) {
                if (!c->scratch_frozen && c->scratch_clamp_dir > 0) {
                    c->scratch_frozen = true;
                    froze_any = true;
                }
            }
        } else if (total_violation < 0.0) {
            for (AronLayoutNode *c = parent->first_child; c != NULL; c = c->next_sibling) {
                if (!c->scratch_frozen && c->scratch_clamp_dir < 0) {
                    c->scratch_frozen = true;
                    froze_any = true;
                }
            }
        }
        if (!froze_any) {
            for (AronLayoutNode *c = parent->first_child; c != NULL; c = c->next_sibling) {
                if (!c->scratch_frozen && c->scratch_clamp_dir != 0) {
                    c->scratch_frozen = true;
                }
            }
            break;
        }
    }
}

static void aron__pass2_resolve_widths(AronLayoutNode *parent) {
    if (parent->child_count == 0u) {
        return;
    }

    float pad_x = aron__nonneg_f(parent->cfg.padding.left) + aron__nonneg_f(parent->cfg.padding.right);
    float inner_w = aron__nonneg_f(parent->bounds.w - pad_x);
    float gap = aron__nonneg_f(parent->cfg.gap);

    if (parent->cfg.dir == ARON_DIR_ROW) {
        aron__layout_resolve_main_axis(parent, true, inner_w, gap);
        for (AronLayoutNode *c = parent->first_child; c != NULL; c = c->next_sibling) {
            c->bounds.w = c->scratch_main;
        }
    } else {
        for (AronLayoutNode *c = parent->first_child; c != NULL; c = c->next_sibling) {
            AronSize sz = c->cfg.width;
            float w = 0.0f;
            if (sz.kind == ARON_SIZE_FIXED) {
                w = aron__clamp_dim(sz.value, sz);
            } else if (sz.kind == ARON_SIZE_PERCENT) {
                w = aron__clamp_dim(inner_w * aron__clamp01(sz.value), sz);
            } else if (sz.kind == ARON_SIZE_GROW) {
                w = aron__clamp_dim(inner_w, sz);
            } else {
                if (parent->cfg.align == ARON_ALIGN_STRETCH) {
                    w = aron__clamp_dim(inner_w, sz);
                } else if (c->is_text && !c->text_wrap) {
                    w = aron__clamp_dim(c->fit_w, sz);
                } else {
                    float capped = (c->fit_w > inner_w) ? inner_w : c->fit_w;
                    w = aron__clamp_dim(capped, sz);
                }
            }
            c->bounds.w = w;
        }
    }

    for (AronLayoutNode *c = parent->first_child; c != NULL; c = c->next_sibling) {
        aron__pass2_resolve_widths(c);
    }
}

static void aron__pass3_fit_height(AronLayoutNode *node, AronMeasureTextFn measure_fn, void *measure_ctx) {
    if (node->is_text) {
        if (node->cfg.height.kind == ARON_SIZE_FIXED) {
            node->fit_h = aron__clamp_dim(node->cfg.height.value, node->cfg.height);
            return;
        }
        float pad_x = aron__nonneg_f(node->cfg.padding.left) + aron__nonneg_f(node->cfg.padding.right);
        float pad_y = aron__nonneg_f(node->cfg.padding.top) + aron__nonneg_f(node->cfg.padding.bottom);
        float h = 0.0f;
        if (node->text_wrap) {
            float avail_w = aron__nonneg_f(node->bounds.w - pad_x);
            if (avail_w > 0.0f && measure_fn != NULL) {
                AronVec2 m = measure_fn(measure_ctx, node->font_role,
                                        node->text ? node->text : "", avail_w, true);
                h = aron__nonneg_f(m.y);
            } else {
                h = 0.0f;
            }
        } else {
            h = node->measured_unwrapped.y;
        }
        node->fit_h = aron__clamp_dim(pad_y + h, node->cfg.height);
        return;
    }

    for (AronLayoutNode *c = node->first_child; c != NULL; c = c->next_sibling) {
        aron__pass3_fit_height(c, measure_fn, measure_ctx);
    }

    float pad_y = aron__nonneg_f(node->cfg.padding.top) + aron__nonneg_f(node->cfg.padding.bottom);
    float gap = aron__nonneg_f(node->cfg.gap);

    if (node->cfg.height.kind == ARON_SIZE_FIXED) {
        node->fit_h = aron__clamp_dim(node->cfg.height.value, node->cfg.height);
        return;
    }

    float content_h = 0.0f;
    if (node->child_count == 0u) {
        content_h = aron__nonneg_f(node->intrinsic_size.y);
    } else if (node->cfg.dir == ARON_DIR_COL) {
        double sum = 0.0;
        for (AronLayoutNode *c = node->first_child; c != NULL; c = c->next_sibling) {
            float ch = (c->cfg.height.kind == ARON_SIZE_GROW || c->cfg.height.kind == ARON_SIZE_PERCENT)
                           ? aron__clamp_dim(0.0f, c->cfg.height)
                           : c->fit_h;
            sum += (double)ch;
        }
        if (node->child_count > 1u) {
            sum += (double)gap * (double)(node->child_count - 1u);
        }
        content_h = (float)sum;
    } else {
        float max_h = 0.0f;
        for (AronLayoutNode *c = node->first_child; c != NULL; c = c->next_sibling) {
            float ch = (c->cfg.height.kind == ARON_SIZE_GROW || c->cfg.height.kind == ARON_SIZE_PERCENT)
                           ? aron__clamp_dim(0.0f, c->cfg.height)
                           : c->fit_h;
            if (ch > max_h) {
                max_h = ch;
            }
        }
        content_h = max_h;
    }

    node->fit_h = aron__clamp_dim(pad_y + content_h, node->cfg.height);
}

static void aron__pass4_resolve_heights_and_pos(AronLayoutNode *parent) {
    float pad_l = aron__nonneg_f(parent->cfg.padding.left);
    float pad_r = aron__nonneg_f(parent->cfg.padding.right);
    float pad_t = aron__nonneg_f(parent->cfg.padding.top);
    float pad_b = aron__nonneg_f(parent->cfg.padding.bottom);
    float pad_x = pad_l + pad_r;
    float pad_y = pad_t + pad_b;
    float inner_w = aron__nonneg_f(parent->bounds.w - pad_x);
    float inner_h = aron__nonneg_f(parent->bounds.h - pad_y);
    float gap = aron__nonneg_f(parent->cfg.gap);

    if (parent->child_count == 0u) {
        if (parent->is_text) {
            parent->content_width = parent->bounds.w;
            parent->content_height = parent->bounds.h;
        } else {
            parent->content_width = pad_x + aron__nonneg_f(parent->intrinsic_size.x);
            parent->content_height = pad_y + aron__nonneg_f(parent->intrinsic_size.y);
        }
        return;
    }

    bool is_row = (parent->cfg.dir == ARON_DIR_ROW);
    if (!is_row) {
        aron__layout_resolve_main_axis(parent, false, inner_h, gap);
        for (AronLayoutNode *c = parent->first_child; c != NULL; c = c->next_sibling) {
            c->bounds.h = c->scratch_main;
        }
    } else {
        for (AronLayoutNode *c = parent->first_child; c != NULL; c = c->next_sibling) {
            AronSize sz = c->cfg.height;
            float h = 0.0f;
            if (sz.kind == ARON_SIZE_FIXED) {
                h = aron__clamp_dim(sz.value, sz);
            } else if (sz.kind == ARON_SIZE_PERCENT) {
                h = aron__clamp_dim(inner_h * aron__clamp01(sz.value), sz);
            } else if (sz.kind == ARON_SIZE_GROW) {
                h = aron__clamp_dim(inner_h, sz);
            } else {
                if (parent->cfg.align == ARON_ALIGN_STRETCH) {
                    h = aron__clamp_dim(inner_h, sz);
                } else {
                    h = c->fit_h;
                }
            }
            c->bounds.h = h;
        }
    }

    size_t n = parent->child_count;
    float total_gap = (n > 1u) ? (gap * (float)(n - 1u)) : 0.0f;
    double sum_main = 0.0;
    float max_cross = 0.0f;
    for (AronLayoutNode *c = parent->first_child; c != NULL; c = c->next_sibling) {
        float cm = is_row ? c->bounds.w : c->bounds.h;
        float cc = is_row ? c->bounds.h : c->bounds.w;
        sum_main += (double)cm;
        if (cc > max_cross) {
            max_cross = cc;
        }
    }

    if (is_row) {
        parent->content_width = pad_x + (float)sum_main + total_gap;
        parent->content_height = pad_y + max_cross;
    } else {
        parent->content_width = pad_x + max_cross;
        parent->content_height = pad_y + (float)sum_main + total_gap;
    }

    float inner_main = is_row ? inner_w : inner_h;
    float inner_cross = is_row ? inner_h : inner_w;
    float used_main = (float)sum_main + total_gap;
    float free_main = inner_main - used_main;
    if (parent->cfg.scroll_y && free_main < 0.0f) {
        free_main = 0.0f;
    }

    float cursor = 0.0f;
    float step_gap = gap;
    switch (parent->cfg.justify) {
    case ARON_JUSTIFY_CENTER:
        cursor = free_main * 0.5f;
        break;
    case ARON_JUSTIFY_END:
        cursor = free_main;
        break;
    case ARON_JUSTIFY_SPACE_BETWEEN:
        cursor = 0.0f;
        if (n > 1u && free_main > 0.0f) {
            step_gap = gap + (free_main / (float)(n - 1u));
        }
        break;
    case ARON_JUSTIFY_START:
    default:
        cursor = 0.0f;
        break;
    }

    float scroll_dx = parent->cfg.scroll_y ? aron__nonneg_f(parent->scroll_x) : 0.0f;
    float scroll_dy = parent->cfg.scroll_y ? aron__nonneg_f(parent->scroll_y) : 0.0f;
    float origin_x = parent->bounds.x + pad_l - scroll_dx;
    float origin_y = parent->bounds.y + pad_t - scroll_dy;

    for (AronLayoutNode *c = parent->first_child; c != NULL; c = c->next_sibling) {
        float cm = is_row ? c->bounds.w : c->bounds.h;
        float cc = is_row ? c->bounds.h : c->bounds.w;
        float cross_off = 0.0f;
        switch (parent->cfg.align) {
        case ARON_ALIGN_CENTER:
            cross_off = (inner_cross - cc) * 0.5f;
            break;
        case ARON_ALIGN_END:
            cross_off = inner_cross - cc;
            break;
        case ARON_ALIGN_START:
        case ARON_ALIGN_STRETCH:
        default:
            cross_off = 0.0f;
            break;
        }

        if (is_row) {
            c->bounds.x = origin_x + cursor;
            c->bounds.y = origin_y + cross_off;
        } else {
            c->bounds.x = origin_x + cross_off;
            c->bounds.y = origin_y + cursor;
        }
        cursor += cm + step_gap;
    }

    for (AronLayoutNode *c = parent->first_child; c != NULL; c = c->next_sibling) {
        aron__pass4_resolve_heights_and_pos(c);
    }
}

static float aron__resolve_root_dim(AronSize sz, float avail, float fit_val) {
    switch (sz.kind) {
    case ARON_SIZE_FIXED:
        return aron__clamp_dim(sz.value, sz);
    case ARON_SIZE_PERCENT:
        return aron__clamp_dim(aron__nonneg_f(avail) * aron__clamp01(sz.value), sz);
    case ARON_SIZE_GROW:
        return aron__clamp_dim(aron__nonneg_f(avail), sz);
    case ARON_SIZE_FIT:
    default:
        return aron__clamp_dim(fit_val, sz);
    }
}

void aron_layout_solve_at(AronLayoutTree *tree, float root_x, float root_y,
                          float root_w, float root_h,
                          AronMeasureTextFn measure_fn, void *measure_ctx) {
    if (tree == NULL || tree->root == NULL) {
        return;
    }

    AronLayoutNode *root = tree->root;
    aron__pass1_fit_width(root, measure_fn, measure_ctx);

    root->bounds.x = aron__finite_f(root_x) ? root_x : 0.0f;
    root->bounds.y = aron__finite_f(root_y) ? root_y : 0.0f;
    root->bounds.w = aron__resolve_root_dim(root->cfg.width, root_w, root->fit_w);

    aron__pass2_resolve_widths(root);
    aron__pass3_fit_height(root, measure_fn, measure_ctx);

    root->bounds.h = aron__resolve_root_dim(root->cfg.height, root_h, root->fit_h);

    aron__pass4_resolve_heights_and_pos(root);

    if (tree->state_store != NULL) {
        for (AronLayoutNode *n = tree->nodes_head; n != NULL; n = n->next_all) {
            if (n->id != 0u) {
                AronWidgetState *st = aron_state_find(tree->state_store, n->id);
                if (st != NULL) {
                    st->prev_bounds = n->bounds;
                    st->prev_content = (AronVec2){n->content_width, n->content_height};
                }
            }
        }
    }
}

void aron_layout_solve(AronLayoutTree *tree, float root_w, float root_h,
                       AronMeasureTextFn measure_fn, void *measure_ctx) {
    aron_layout_solve_at(tree, 0.0f, 0.0f, root_w, root_h, measure_fn, measure_ctx);
}

AronLayoutNode *aron_layout_find_node(const AronLayoutTree *tree, AronId id) {
    if (tree == NULL || id == 0u) {
        return NULL;
    }
    for (AronLayoutNode *n = tree->nodes_head; n != NULL; n = n->next_all) {
        if (n->id == id) {
            return n;
        }
    }
    return NULL;
}

AronLayoutNode *aron_layout_find_node_by_str(const AronLayoutTree *tree, const char *id_str) {
    if (tree == NULL || id_str == NULL) {
        return NULL;
    }
    for (AronLayoutNode *n = tree->nodes_head; n != NULL; n = n->next_all) {
        if (n->id_str != NULL && strcmp(n->id_str, id_str) == 0) {
            return n;
        }
    }
    return NULL;
}

bool aron_layout_get_rect(const AronLayoutTree *tree, AronId id, AronRect *out_rect) {
    if (tree == NULL || out_rect == NULL) {
        return false;
    }
    AronLayoutNode *n = aron_layout_find_node(tree, id);
    if (n == NULL) {
        return false;
    }
    *out_rect = n->bounds;
    return true;
}
