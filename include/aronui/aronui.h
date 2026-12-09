#ifndef ARONUI_ARONUI_H
#define ARONUI_ARONUI_H

#include "aronui/aron_types.h"
#include "aronui/aron_theme.h"
#include "aronui/aron_layout.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef ARONUI_ARON_CTX_TYPEDEF
#define ARONUI_ARON_CTX_TYPEDEF
typedef struct AronCtx AronCtx;
#endif
typedef struct AronWindow AronWindow;

typedef void (*AronRenderFn)(AronCtx *ui, void *user_data);

typedef struct AronAppConfig {
    const char *title;
    int width;
    int height;
    int min_width;
    int min_height;
    AronBackdropMode backdrop;
    AronThemeMode theme;
    AronRenderFn render;
    void *user_data;
    bool custom_titlebar;
} AronAppConfig;

int aron_run(const AronAppConfig *cfg);

AronWindow *aron_window_create(const AronAppConfig *cfg);
int aron_window_run(AronWindow *win);
void aron_window_destroy(AronWindow *win);

void aron_invalidate(AronCtx *ui);
void aron_post_invalidate(AronWindow *win);

void aron_push_id(AronCtx *ui, const char *str_id);
void aron_push_id_int(AronCtx *ui, int idx);
void aron_pop_id(AronCtx *ui);

const AronTheme *aron_get_theme(const AronCtx *ui);
void aron_set_theme_mode(AronCtx *ui, AronThemeMode mode);
AronThemeMode aron_get_theme_mode(const AronCtx *ui);
void aron_set_theme_style(AronCtx *ui, AronThemeStyle style);
AronThemeStyle aron_get_theme_style(const AronCtx *ui);
void aron_set_backdrop(AronCtx *ui, AronBackdropMode mode);
AronBackdropMode aron_get_backdrop(const AronCtx *ui);
float aron_get_dpi_scale(const AronCtx *ui);
float aron_get_width(const AronCtx *ui);
float aron_get_height(const AronCtx *ui);

void aron_begin_box(AronCtx *ui, const AronBoxCfg *cfg);
void aron_begin_row(AronCtx *ui, const AronBoxCfg *cfg);
void aron_begin_col(AronCtx *ui, const AronBoxCfg *cfg);
void aron_end_box(AronCtx *ui);

bool aron_clipboard_set(AronCtx *ui, const char *utf8);
bool aron_clipboard_get(AronCtx *ui, char *out, size_t cap);

bool aron_dialog_open_file(AronCtx *ui, const char *filter_desc,
                           const char *filter_pat, char *out_utf8, size_t cap);
bool aron_dialog_save_file(AronCtx *ui, const char *filter_desc,
                           const char *filter_pat, const char *def_ext,
                           char *out_utf8, size_t cap);

#define ARON__CAT2(a, b) a##b
#define ARON__CAT(a, b) ARON__CAT2(a, b)

#define ARON_BOX(ui, ...)                                                             \
    for (int ARON__CAT(_aron_box_, __LINE__) = (aron_begin_box((ui), __VA_ARGS__), 0); \
         ARON__CAT(_aron_box_, __LINE__) == 0;                                        \
         ARON__CAT(_aron_box_, __LINE__) = (aron_end_box((ui)), 1))

#define ARON_ROW(ui, ...)                                                             \
    for (int ARON__CAT(_aron_row_, __LINE__) = (aron_begin_row((ui), __VA_ARGS__), 0); \
         ARON__CAT(_aron_row_, __LINE__) == 0;                                        \
         ARON__CAT(_aron_row_, __LINE__) = (aron_end_box((ui)), 1))

#define ARON_COL(ui, ...)                                                             \
    for (int ARON__CAT(_aron_col_, __LINE__) = (aron_begin_col((ui), __VA_ARGS__), 0); \
         ARON__CAT(_aron_col_, __LINE__) == 0;                                        \
         ARON__CAT(_aron_col_, __LINE__) = (aron_end_box((ui)), 1))

#ifdef __cplusplus
}
#endif

#include "aronui/aron_widgets.h"

#endif /* ARONUI_ARONUI_H */
