#ifndef ARONUI_ARON_WIDGETS_H
#define ARONUI_ARON_WIDGETS_H

#include "aronui/aron_types.h"
#include "aronui/aron_theme.h"
#include "aronui/aron_layout.h"

#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef ARONUI_ARON_CTX_TYPEDEF
#define ARONUI_ARON_CTX_TYPEDEF
typedef struct AronCtx AronCtx;
#endif

#ifndef ARON__CAT
#define ARON__CAT2(a, b) a##b
#define ARON__CAT(a, b) ARON__CAT2(a, b)
#endif

typedef enum {
    ARON_TONE_NEUTRAL = 0,
    ARON_TONE_ACCENT,
    ARON_TONE_OK,
    ARON_TONE_WARN,
    ARON_TONE_ERR
} AronTone;

typedef enum {
    ARON_ICON_NONE = 0,
    ARON_ICON_HOME,
    ARON_ICON_SLIDERS,
    ARON_ICON_LAYERS,
    ARON_ICON_SUN,
    ARON_ICON_MOON,
    ARON_ICON_PALETTE,
    ARON_ICON_COPY,
    ARON_ICON_FOLDER,
    ARON_ICON_SPARKLES,
    ARON_ICON_INFO,
    ARON_ICON_CHECK,
    ARON_ICON_WARN,
    ARON_ICON_ERROR,
    ARON_ICON_CLOSE
} AronIcon;

typedef enum {
    ARON_TITLEBAR_STANDARD = 0,
    ARON_TITLEBAR_COMPACT,
    ARON_TITLEBAR_DIALOG,
    ARON_TITLEBAR_TOOLBOX
} AronTitleBarKind;

typedef struct {
    AronTitleBarKind kind;
    const char *subtitle;
    bool hide_icon;
    bool hide_minimize;
    bool hide_maximize;
} AronTitleBarCfg;

/* ---- Chrome & Structural Containers ---- */

void aron_titlebar_begin(AronCtx *ui, const char *title, const char *subtitle);
void aron_titlebar_begin_cfg(AronCtx *ui, const char *title, const AronTitleBarCfg *opt_cfg);
void aron_titlebar_end(AronCtx *ui);

void aron_card_begin(AronCtx *ui, const char *id, const AronBoxCfg *opt_cfg);
void aron_card_accent_begin(AronCtx *ui, const char *id, AronTone tone, const AronBoxCfg *opt_cfg);
void aron_card_header(AronCtx *ui, const char *title, const char *opt_badge, AronTone badge_tone);
void aron_card_end(AronCtx *ui);

#define ARON_CARD(ui, id_str, ...)                                                                \
    for (int ARON__CAT(_aron_card_, __LINE__) = (aron_card_begin((ui), (id_str), __VA_ARGS__), 0); \
         ARON__CAT(_aron_card_, __LINE__) == 0;                                                   \
         ARON__CAT(_aron_card_, __LINE__) = (aron_card_end((ui)), 1))

void aron_spacer(AronCtx *ui, float px);
void aron_spacer_flex(AronCtx *ui, float weight);
void aron_divider(AronCtx *ui);

/* ---- Display, Icons & Status ---- */

void aron_icon(AronCtx *ui, AronIcon icon, float size, AronColor opt_color);
void aron_label(AronCtx *ui, const char *text, AronFontRole role, AronColor opt_color);
void aron_badge(AronCtx *ui, const char *text, AronTone tone);
void aron_status_banner(AronCtx *ui, const char *text, AronTone tone);
void aron_progress_bar(AronCtx *ui, float value_0_to_1, bool indeterminate);

/* ---- Navigation ---- */

void aron_nav_begin(AronCtx *ui, const char *id, float width);
bool aron_nav_item(AronCtx *ui, const char *label, bool selected);
bool aron_nav_item_icon(AronCtx *ui, AronIcon icon, const char *label, bool selected);
void aron_nav_end(AronCtx *ui);

bool aron_tabs(AronCtx *ui, const char *id, const char **labels, int count, int *selected_idx);

/* ---- Images ---- */

AronImage *aron_image_load_file(AronCtx *ui, const char *path_utf8);
AronImage *aron_image_load_mem(AronCtx *ui, const void *bytes, size_t len);
void aron_image_destroy(AronCtx *ui, AronImage *img);
void aron_image(AronCtx *ui, AronImage *img, float w, float h, float radius);

/* ---- Interactive Input Controls ---- */

typedef enum {
    ARON_BTN_SECONDARY = 0,
    ARON_BTN_PRIMARY,
    ARON_BTN_SUBTLE,
    ARON_BTN_DANGER_OUTLINE
} AronBtnKind;

typedef struct {
    AronBtnKind kind;
    float width;
    float height;
    bool disabled;
    AronIcon icon;
} AronBtnCfg;

bool aron_button(AronCtx *ui, const char *label, const AronBtnCfg *opt_cfg);
bool aron_checkbox(AronCtx *ui, const char *label, bool *checked);
bool aron_toggle_switch(AronCtx *ui, const char *label, bool *on);
bool aron_radio_button(AronCtx *ui, const char *group_id, const char *label,
                       int option_val, int *selected_val);
bool aron_slider(AronCtx *ui, const char *id, float min_v, float max_v, float *val);
bool aron_number_spin(AronCtx *ui, const char *id, int min_v, int max_v, int step, int *val);

typedef struct {
    const char *placeholder;
    float width;
    float height;
    bool multiline;
    bool password;
    bool readonly;
} AronTextBoxCfg;

bool aron_textbox(AronCtx *ui, const char *id, char *buf, size_t cap, const AronTextBoxCfg *opt_cfg);

/* ---- Container & Overlay Widgets ---- */

void aron_scroll_begin(AronCtx *ui, const char *id, float w, float h);
void aron_scroll_end(AronCtx *ui);

typedef void (*AronVirtualRowFn)(AronCtx *ui, int row_idx, void *user_data);

void aron_virtual_list(AronCtx *ui, const char *id, int total_rows, float row_height,
                       float w, float h, AronVirtualRowFn row_fn, void *user_data);

bool aron_combobox(AronCtx *ui, const char *id, const char **items, int count,
                   int *selected_idx, float width);

bool aron_modal_begin(AronCtx *ui, const char *id, const char *title, bool *open, float width);
void aron_modal_end(AronCtx *ui);

void aron_toast(AronCtx *ui, const char *id, const char *msg, AronTone tone, bool *visible);
void aron_tooltip(AronCtx *ui, const char *text);

#ifdef __cplusplus
}
#endif

#endif /* ARONUI_ARON_WIDGETS_H */
