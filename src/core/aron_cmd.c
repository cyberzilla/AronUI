#include "core/aron_internal.h"

#include <stdalign.h>
#include <string.h>

static bool aron__cmdlist_reserve(AronCmdList *list, size_t min_cap) {
    if (list == NULL || list->arena == NULL) {
        return false;
    }
    if (min_cap <= list->cap) {
        return true;
    }

    size_t new_cap = (list->cap == 0u) ? 64u : list->cap;
    while (new_cap < min_cap) {
        if (new_cap > SIZE_MAX / 2u) {
            new_cap = min_cap;
            break;
        }
        new_cap *= 2u;
    }

    if (new_cap > SIZE_MAX / sizeof(AronCmd)) {
        return false;
    }

    AronCmd *new_items = (AronCmd *)aron_arena_alloc(
        list->arena, new_cap * sizeof(AronCmd), alignof(AronCmd));
    if (new_items == NULL) {
        return false;
    }

    if (list->items != NULL && list->count > 0u) {
        memcpy(new_items, list->items, list->count * sizeof(AronCmd));
    }
    list->items = new_items;
    list->cap = new_cap;
    return true;
}

void aron_cmdlist_init(AronCmdList *list, AronArena *arena) {
    if (list == NULL) {
        return;
    }
    list->arena = arena;
    list->items = NULL;
    list->count = 0u;
    list->cap = 0u;
}

void aron_cmdlist_clear(AronCmdList *list) {
    if (list == NULL) {
        return;
    }
    list->count = 0u;
}

bool aron_cmdlist_push(AronCmdList *list, const AronCmd *cmd) {
    if (list == NULL || cmd == NULL || list->arena == NULL) {
        return false;
    }
    if (list->count > SIZE_MAX - 1u) {
        return false;
    }
    if (!aron__cmdlist_reserve(list, list->count + 1u)) {
        return false;
    }

    AronCmd copy = *cmd;
    if (copy.type == ARON_CMD_TEXT && copy.data.text.utf8 != NULL) {
        char *dup = aron_arena_strdup(list->arena, copy.data.text.utf8);
        if (dup == NULL) {
            return false;
        }
        copy.data.text.utf8 = dup;
    }

    list->items[list->count++] = copy;
    return true;
}

bool aron_cmdlist_append(AronCmdList *dst, const AronCmdList *src) {
    if (dst == NULL || src == NULL || dst->arena == NULL) {
        return false;
    }
    if (src->count == 0u) {
        return true;
    }
    if (src->items == NULL) {
        return false;
    }
    if (dst->count > SIZE_MAX - src->count) {
        return false;
    }

    size_t src_count = src->count;
    if (!aron__cmdlist_reserve(dst, dst->count + src_count)) {
        return false;
    }

    bool copy_strings = (dst->arena != src->arena);
    size_t base_count = dst->count;

    for (size_t i = 0u; i < src_count; ++i) {
        AronCmd item = src->items[i];
        if (copy_strings && item.type == ARON_CMD_TEXT && item.data.text.utf8 != NULL) {
            char *dup = aron_arena_strdup(dst->arena, item.data.text.utf8);
            if (dup == NULL) {
                dst->count = base_count;
                return false;
            }
            item.data.text.utf8 = dup;
        }
        dst->items[base_count + i] = item;
    }

    dst->count = base_count + src_count;
    return true;
}

void aron_cmd_push_rect(AronCmdList *list, const AronCmdRect *rect) {
    if (list == NULL || rect == NULL) {
        return;
    }

    AronCmd cmd = {0};
    cmd.type = ARON_CMD_RECT;
    cmd.data.rect = *rect;

    if (rect->radii[0] <= 0.0f && rect->radii[1] <= 0.0f &&
        rect->radii[2] <= 0.0f && rect->radii[3] <= 0.0f &&
        rect->radius > 0.0f) {
        for (size_t i = 0u; i < 4u; ++i) {
            cmd.data.rect.radii[i] = rect->radius;
        }
    }

    (void)aron_cmdlist_push(list, &cmd);
}

void aron_cmd_push_text(AronCmdList *list, AronFontRole role, const char *utf8,
                        AronRect bounds, AronColor color, int align, bool wrap) {
    if (list == NULL) {
        return;
    }

    AronCmd cmd = {0};
    cmd.type = ARON_CMD_TEXT;
    cmd.data.text.bounds = bounds;
    cmd.data.text.role = role;
    cmd.data.text.utf8 = (utf8 != NULL) ? utf8 : "";
    cmd.data.text.color = color;
    cmd.data.text.align = align;
    cmd.data.text.wrap = wrap;

    (void)aron_cmdlist_push(list, &cmd);
}

void aron_cmd_push_clip(AronCmdList *list, AronRect r, float radius) {
    if (list == NULL) {
        return;
    }

    AronCmd cmd = {0};
    cmd.type = ARON_CMD_CLIP_PUSH;
    cmd.data.clip.bounds = r;
    cmd.data.clip.radius = radius;

    (void)aron_cmdlist_push(list, &cmd);
}

void aron_cmd_pop_clip(AronCmdList *list) {
    if (list == NULL) {
        return;
    }

    AronCmd cmd = {0};
    cmd.type = ARON_CMD_CLIP_POP;

    (void)aron_cmdlist_push(list, &cmd);
}

void aron_cmd_push_image(AronCmdList *list, AronImage *img, AronRect bounds, float radius) {
    if (list == NULL) {
        return;
    }

    AronCmd cmd = {0};
    cmd.type = ARON_CMD_IMAGE;
    cmd.data.image.img = img;
    cmd.data.image.bounds = bounds;
    cmd.data.image.radius = radius;

    (void)aron_cmdlist_push(list, &cmd);
}

void aron_cmd_push_line(AronCmdList *list, float x1, float y1, float x2, float y2,
                        float thickness, AronColor color) {
    if (list == NULL || thickness <= 0.0f || color.a == 0u) {
        return;
    }

    AronCmd cmd = {0};
    cmd.type = ARON_CMD_LINE;
    cmd.data.line.x1 = x1;
    cmd.data.line.y1 = y1;
    cmd.data.line.x2 = x2;
    cmd.data.line.y2 = y2;
    cmd.data.line.thickness = thickness;
    cmd.data.line.color = color;

    (void)aron_cmdlist_push(list, &cmd);
}

void aron_cmd_push_icon(AronCmdList *list, int icon_id, AronRect bounds, AronColor color) {
    if (list == NULL || icon_id <= 0 || color.a == 0u || bounds.w <= 0.0f || bounds.h <= 0.0f) {
        return;
    }

    AronCmd cmd = {0};
    cmd.type = ARON_CMD_ICON;
    cmd.data.icon.icon_id = icon_id;
    cmd.data.icon.bounds = bounds;
    cmd.data.icon.color = color;

    (void)aron_cmdlist_push(list, &cmd);
}
