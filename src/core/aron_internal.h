#ifndef ARONUI_CORE_ARON_INTERNAL_H
#define ARONUI_CORE_ARON_INTERNAL_H

#include "aronui/aron_types.h"
#include "aronui/aron_theme.h"
#include "aronui/aron_layout.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ---- Arena allocator ---- */

typedef struct AronArenaChunk {
    struct AronArenaChunk *next;
    size_t cap;
    size_t used;
} AronArenaChunk;

typedef struct AronArena {
    AronArenaChunk *head;
    AronArenaChunk *current;
    size_t default_cap;
} AronArena;

void aron_arena_init(AronArena *a, size_t initial_cap);
void *aron_arena_alloc(AronArena *a, size_t size, size_t align);
char *aron_arena_strdup(AronArena *a, const char *s);
void aron_arena_reset(AronArena *a);
void aron_arena_destroy(AronArena *a);

/* ---- Deterministic ID hashing & UTF-8 helpers ---- */

AronId aron_hash_bytes(AronId seed, const void *data, size_t len);
AronId aron_hash_cstr(AronId seed, const char *s);

size_t aron_utf8_next(const char *s, size_t len, size_t byte_pos);
size_t aron_utf8_prev(const char *s, size_t byte_pos);
bool aron_utf8_insert_capped(char *buf, size_t cap, size_t *caret, const char *ins, size_t ins_len);

/* ---- Frame animation interpolation ---- */

float aron_anim_step(float cur, float target, float speed, float dt_sec, bool *active_out);

/* ---- Text measurement callback ---- */

typedef AronVec2 (*AronMeasureTextFn)(void *ctx, AronFontRole role, const char *utf8, float max_w, bool wrap);

typedef enum {
    ARON_TEXT_ALIGN_LEFT   = 0,
    ARON_TEXT_ALIGN_CENTER = 1,
    ARON_TEXT_ALIGN_RIGHT  = 2
} AronTextAlign;

/* ---- Draw command list ---- */

typedef enum {
    ARON_CMD_RECT = 0,
    ARON_CMD_TEXT,
    ARON_CMD_CLIP_PUSH,
    ARON_CMD_CLIP_POP,
    ARON_CMD_IMAGE,
    ARON_CMD_BLUR_REGION_RESERVED,
    ARON_CMD_CUSTOM_PASS_RESERVED
} AronCmdType;

typedef struct AronCmdRect {
    AronRect bounds;
    float radius;       /* Uniform fallback if all radii[0..3] == 0 */
    float radii[4];     /* TL, TR, BR, BL */
    AronColor color;    /* Solid or vertical gradient top */
    AronColor color2;   /* Vertical gradient bottom when has_gradient is true */
    bool has_gradient;
    AronColor border_color;
    float border_width;
    float shadow_size;
    AronColor shadow_color;
} AronCmdRect;

typedef struct AronCmdText {
    AronRect bounds;
    AronFontRole role;
    const char *utf8;
    AronColor color;
    int align;          /* AronTextAlign */
    bool wrap;
} AronCmdText;

typedef struct AronCmdClip {
    AronRect bounds;
    float radius;
} AronCmdClip;

typedef struct AronCmdImage {
    AronImage *img;
    AronRect bounds;
    float radius;
} AronCmdImage;

struct AronImage {
    int width;
    int height;
    uint8_t *pbgra;
    void *gpu_handle;
};

typedef struct AronCmdBlurReserved {
    AronRect bounds;
    float radius;
    float sigma;
} AronCmdBlurReserved;

typedef struct AronCmdCustomReserved {
    AronRect bounds;
    uint32_t pass_id;
    void *user_data;
} AronCmdCustomReserved;

typedef struct AronCmd {
    AronCmdType type;
    union {
        AronCmdRect rect;
        AronCmdText text;
        AronCmdClip clip;
        AronCmdImage image;
        AronCmdBlurReserved blur_reserved;
        AronCmdCustomReserved custom_reserved;
    } data;
} AronCmd;

typedef struct AronCmdList {
    AronArena *arena;
    AronCmd *items;
    size_t count;
    size_t cap;
} AronCmdList;

void aron_cmdlist_init(AronCmdList *list, AronArena *arena);
void aron_cmdlist_clear(AronCmdList *list);
bool aron_cmdlist_push(AronCmdList *list, const AronCmd *cmd);
bool aron_cmdlist_append(AronCmdList *dst, const AronCmdList *src);

void aron_cmd_push_rect(AronCmdList *list, const AronCmdRect *rect);
void aron_cmd_push_text(AronCmdList *list, AronFontRole role, const char *utf8,
                        AronRect bounds, AronColor color, int align, bool wrap);
void aron_cmd_push_clip(AronCmdList *list, AronRect r, float radius);
void aron_cmd_pop_clip(AronCmdList *list);
void aron_cmd_push_image(AronCmdList *list, AronImage *img, AronRect bounds, float radius);

/* ---- Render backend vtable ---- */

typedef struct AronBackend AronBackend;

typedef struct AronBackendOps {
    AronBackend *(*create_window_target)(void *native_window, int width, int height,
                                         uint32_t dpi, AronBackdropMode backdrop);
    AronBackend *(*create_headless_target)(int width, int height, uint32_t dpi);
    void (*destroy)(AronBackend *backend);

    bool (*resize)(AronBackend *backend, int width, int height, uint32_t dpi);
    bool (*set_backdrop)(AronBackend *backend, AronBackdropMode backdrop);
    bool (*reset_device)(AronBackend *backend);

    bool (*begin_frame)(AronBackend *backend, AronColor clear_color);
    bool (*submit_cmds)(AronBackend *backend, const AronCmd *cmds, size_t count);
    bool (*end_frame)(AronBackend *backend);

    AronVec2 (*measure_text)(AronBackend *backend, AronFontRole role,
                             const char *utf8, float max_w, bool wrap);
    size_t (*hit_test_text_point)(AronBackend *backend, AronFontRole role,
                                  const char *utf8, float max_w, bool wrap,
                                  float px, float py);
    AronRect (*hit_test_text_pos)(AronBackend *backend, AronFontRole role,
                                  const char *utf8, float max_w, bool wrap,
                                  size_t utf8_byte_pos);

    AronImage *(*load_image_file)(AronBackend *backend, const char *path_utf8,
                                  int *out_w, int *out_h);
    AronImage *(*load_image_mem)(AronBackend *backend, const void *bytes, size_t len,
                                 int *out_w, int *out_h);
    void (*destroy_image)(AronBackend *backend, AronImage *img);

    bool (*save_png)(AronBackend *backend, const char *path_utf8);
    AronColor (*sample_pixel)(AronBackend *backend, int px, int py);
} AronBackendOps;

const AronBackendOps *aron_backend_win32_ops(void);

/* ---- Platform windowing & OS vtable ---- */

typedef struct AronPlatformWindow AronPlatformWindow;

typedef enum {
    ARON_PLAT_EVT_NONE = 0,
    ARON_PLAT_EVT_PAINT,
    ARON_PLAT_EVT_RESIZE,
    ARON_PLAT_EVT_DPI_CHANGED,
    ARON_PLAT_EVT_MOUSE_MOVE,
    ARON_PLAT_EVT_MOUSE_BUTTON,
    ARON_PLAT_EVT_MOUSE_WHEEL,
    ARON_PLAT_EVT_KEY,
    ARON_PLAT_EVT_TEXT,
    ARON_PLAT_EVT_FOCUS,
    ARON_PLAT_EVT_THEME_CHANGED,
    ARON_PLAT_EVT_TIMER,
    ARON_PLAT_EVT_INVALIDATE,
    ARON_PLAT_EVT_CLOSE
} AronPlatformEventType;

typedef struct AronPlatformEvent {
    AronPlatformEventType type;
    int width;
    int height;
    uint32_t dpi;
    float x;
    float y;
    float delta_x;
    float delta_y;
    int button;         /* 0 = left, 1 = right, 2 = middle */
    bool down;
    bool double_click;
    bool repeat;
    bool focused;
    bool system_dark;
    AronColor system_accent;
    AronKey key;
    uint32_t mods;
    uint32_t timer_id;
    char utf8[16];
} AronPlatformEvent;

typedef struct AronPlatformCallbacks {
    void (*on_event)(void *user_data, const AronPlatformEvent *ev);
    void (*query_titlebar_hit)(void *user_data, AronVec2 logical_pos, bool *out_over_client_ctrl);
} AronPlatformCallbacks;

typedef struct AronPlatformWindowCfg {
    const char *title;
    int width;
    int height;
    int min_width;
    int min_height;
    bool custom_titlebar;
    bool hidden;
    AronBackdropMode backdrop;
    bool dark;
    const AronPlatformCallbacks *callbacks;
    void *user_data;
} AronPlatformWindowCfg;

typedef struct AronPlatformOps {
    AronPlatformWindow *(*create_window)(const AronPlatformWindowCfg *cfg);
    void (*destroy_window)(AronPlatformWindow *win);
    void (*show_window)(AronPlatformWindow *win, bool show);
    void *(*get_native_handle)(AronPlatformWindow *win);

    void (*get_client_size)(AronPlatformWindow *win, int *out_w, int *out_h);
    uint32_t (*get_dpi)(AronPlatformWindow *win);

    bool (*pump_events)(AronPlatformWindow *win, bool *out_should_quit);
    void (*wait_message)(AronPlatformWindow *win);
    void (*set_timer)(AronPlatformWindow *win, uint32_t interval_ms, bool enable);
    void (*post_invalidate)(AronPlatformWindow *win);
    void (*invalidate_now)(AronPlatformWindow *win);
    uint64_t (*now_ms)(void);

    bool (*query_system_dark)(void);
    AronColor (*query_system_accent)(void);
    AronBackdropMode (*sync_dwm_chrome)(AronPlatformWindow *win, bool dark, AronBackdropMode backdrop);

    bool (*clipboard_set_utf8)(AronPlatformWindow *win, const char *utf8);
    bool (*clipboard_get_utf8)(AronPlatformWindow *win, char *out_utf8, size_t cap);

    bool (*dialog_open_file)(AronPlatformWindow *win, const char *filter_desc,
                             const char *filter_pat, char *out_utf8, size_t cap);
    bool (*dialog_save_file)(AronPlatformWindow *win, const char *filter_desc,
                             const char *filter_pat, const char *def_ext,
                             char *out_utf8, size_t cap);

    void (*set_cursor)(AronPlatformWindow *win, AronCursor cursor);
    void (*set_titlebar_rects)(AronPlatformWindow *win, bool custom_titlebar, float titlebar_h,
                               AronRect min_btn, AronRect max_btn, AronRect close_btn);
    void (*minimize_window)(AronPlatformWindow *win);
    void (*toggle_maximize_window)(AronPlatformWindow *win);
    void (*close_window)(AronPlatformWindow *win);
    bool (*is_maximized)(AronPlatformWindow *win);
} AronPlatformOps;

const AronPlatformOps *aron_platform_win32_ops(void);
int aron_win32_calc_nchittest(AronRect win_screen_rect, float cur_x, float cur_y,
                              int resize_px, bool maximized, bool custom_titlebar,
                              float titlebar_h_px, AronRect min_btn, AronRect max_btn,
                              AronRect close_btn, bool over_client_ctrl);

/* ---- Retained widget state store ---- */

typedef struct AronWidgetState {
    AronId id;
    uint64_t last_frame;
    float hover_t;
    float press_t;
    float focus_t;
    float val_t;
    float open_t;
    float scroll_x;
    float scroll_y;
    size_t caret;
    size_t sel_anchor;
    float text_scroll_x;
    AronRect prev_bounds;
    AronVec2 prev_content;
    bool scroll_drag;
    float drag_offset;
} AronWidgetState;

typedef enum {
    ARON_STATE_SLOT_EMPTY = 0,
    ARON_STATE_SLOT_OCCUPIED = 1,
    ARON_STATE_SLOT_TOMBSTONE = 2
} AronStateSlotTag;

typedef struct AronStateSlot {
    AronStateSlotTag tag;
    AronWidgetState state;
} AronStateSlot;

typedef struct AronStateStore {
    AronStateSlot *slots;
    size_t cap;
    size_t count;
    size_t tombstones;
} AronStateStore;

void aron_state_store_init(AronStateStore *store, size_t initial_cap);
void aron_state_store_destroy(AronStateStore *store);
AronWidgetState *aron_state_get(AronStateStore *store, AronId id, uint64_t frame_idx, bool *is_new);
AronWidgetState *aron_state_find(AronStateStore *store, AronId id);
void aron_state_gc(AronStateStore *store, uint64_t current_frame, uint64_t max_age);

/* ---- Two-pass flexbox layout engine ---- */

typedef struct AronLayoutNode {
    AronId id;
    AronBoxCfg cfg;
    const char *id_str;

    bool is_text;
    const char *text;
    AronFontRole font_role;
    int text_align;
    bool text_wrap;
    AronColor text_color;

    AronVec2 intrinsic_size;

    float scroll_x;
    float scroll_y;

    AronRect bounds;
    float content_width;
    float content_height;

    float fit_w;
    float fit_h;
    AronVec2 measured_unwrapped;
    float scratch_main;
    float scratch_weight;
    bool scratch_frozen;
    int scratch_clamp_dir;

    struct AronLayoutNode *parent;
    struct AronLayoutNode *first_child;
    struct AronLayoutNode *last_child;
    struct AronLayoutNode *next_sibling;
    struct AronLayoutNode *next_all;
    size_t child_count;
} AronLayoutNode;

typedef struct AronLayoutTree {
    AronArena *arena;
    AronStateStore *state_store;
    AronLayoutNode *root;
    AronLayoutNode *current;
    AronLayoutNode *nodes_head;
    AronLayoutNode *nodes_tail;
    size_t node_count;
} AronLayoutTree;

void aron_layout_tree_init(AronLayoutTree *tree, AronArena *arena);
void aron_layout_tree_set_state_store(AronLayoutTree *tree, AronStateStore *store);
AronLayoutNode *aron_layout_begin_node(AronLayoutTree *tree, AronId id, const AronBoxCfg *cfg);
AronLayoutNode *aron_layout_add_text_node(AronLayoutTree *tree, AronId id, AronFontRole role,
                                          const char *utf8, AronColor color, int align,
                                          bool wrap, const AronBoxCfg *opt_cfg);
void aron_layout_end_node(AronLayoutTree *tree);
void aron_layout_solve(AronLayoutTree *tree, float root_w, float root_h,
                       AronMeasureTextFn measure_fn, void *measure_ctx);
void aron_layout_solve_at(AronLayoutTree *tree, float root_x, float root_y,
                          float root_w, float root_h,
                          AronMeasureTextFn measure_fn, void *measure_ctx);
AronLayoutNode *aron_layout_find_node(const AronLayoutTree *tree, AronId id);
AronLayoutNode *aron_layout_find_node_by_str(const AronLayoutTree *tree, const char *id_str);
bool aron_layout_get_rect(const AronLayoutTree *tree, AronId id, AronRect *out_rect);

#ifdef __cplusplus
}
#endif

#endif /* ARONUI_CORE_ARON_INTERNAL_H */
