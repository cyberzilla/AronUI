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

/* ---- Chrome & Structural Containers ---- */

void aron_titlebar_begin(AronCtx *ui, const char *title, const char *subtitle);
void aron_titlebar_end(AronCtx *ui);

void aron_card_begin(AronCtx *ui, const char *id, const AronBoxCfg *opt_cfg);
void aron_card_end(AronCtx *ui);

#define ARON_CARD(ui, id_str, ...)                                                                \
    for (int ARON__CAT(_aron_card_, __LINE__) = (aron_card_begin((ui), (id_str), __VA_ARGS__), 0); \
         ARON__CAT(_aron_card_, __LINE__) == 0;                                                   \
         ARON__CAT(_aron_card_, __LINE__) = (aron_card_end((ui)), 1))

void aron_spacer(AronCtx *ui, float px);
void aron_spacer_flex(AronCtx *ui, float weight);
void aron_divider(AronCtx *ui);

/* ---- Display & Status ---- */

void aron_label(AronCtx *ui, const char *text, AronFontRole role, AronColor opt_color);
void aron_badge(AronCtx *ui, const char *text, AronTone tone);
void aron_status_banner(AronCtx *ui, const char *text, AronTone tone);
void aron_progress_bar(AronCtx *ui, float value_0_to_1, bool indeterminate);

/* ---- Navigation ---- */

void aron_nav_begin(AronCtx *ui, const char *id, float width);
bool aron_nav_item(AronCtx *ui, const char *label, bool selected);
void aron_nav_end(AronCtx *ui);

bool aron_tabs(AronCtx *ui, const char *id, const char **labels, int count, int *selected_idx);

/* ---- Images ---- */

AronImage *aron_image_load_file(AronCtx *ui, const char *path_utf8);
AronImage *aron_image_load_mem(AronCtx *ui, const void *bytes, size_t len);
void aron_image_destroy(AronCtx *ui, AronImage *img);
void aron_image(AronCtx *ui, AronImage *img, float w, float h, float radius);

#ifdef __cplusplus
}
#endif

#endif /* ARONUI_ARON_WIDGETS_H */
