#ifndef ARONUI_ARON_THEME_H
#define ARONUI_ARON_THEME_H

#include "aronui/aron_types.h"

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    ARON_THEME_LIGHT = 0,
    ARON_THEME_DARK,
    ARON_THEME_SYSTEM
} AronThemeMode;

typedef enum {
    ARON_BACKDROP_SOLID = 0,
    ARON_BACKDROP_MICA,
    ARON_BACKDROP_MICA_ALT,
    ARON_BACKDROP_ACRYLIC
} AronBackdropMode;

typedef enum {
    ARON_FONT_CAPTION = 0,
    ARON_FONT_BODY,
    ARON_FONT_BODY_BOLD,
    ARON_FONT_SUBTITLE,
    ARON_FONT_TITLE,
    ARON_FONT_MONO,
    ARON_FONT_COUNT
} AronFontRole;

typedef struct AronTheme {
    bool dark;

    /* Surfaces */
    AronColor canvas;
    AronColor layer_card;
    AronColor layer_subtle;
    AronColor titlebar;
    AronColor popup;
    AronColor overlay_scrim;

    /* Strokes */
    AronColor border_card;
    AronColor border_control;
    AronColor border_focus;
    AronColor divider;

    /* Text */
    AronColor text_primary;
    AronColor text_secondary;
    AronColor text_disabled;
    AronColor text_on_accent;

    /* Accent */
    AronColor accent;
    AronColor accent_hover;
    AronColor accent_press;

    /* Control fills */
    AronColor control_bg;
    AronColor control_hover;
    AronColor control_press;

    /* Semantic status */
    AronColor ok_bg;
    AronColor ok_fg;
    AronColor ok_border;
    AronColor warn_bg;
    AronColor warn_fg;
    AronColor warn_border;
    AronColor err_bg;
    AronColor err_fg;
    AronColor err_border;
    AronColor neu_bg;
    AronColor neu_fg;
    AronColor neu_border;

    /* Elevation & shadows */
    AronColor shadow_color;
    float shadow_sm;
    float shadow_md;
    float shadow_lg;

    /* Corner radii */
    float radius_sm;
    float radius_md;
    float radius_lg;
    float radius_pill;

    /* Typography scale */
    float font_sizes[ARON_FONT_COUNT];
} AronTheme;

AronTheme aron_theme_preset(bool dark);

#ifdef __cplusplus
}
#endif

#endif /* ARONUI_ARON_THEME_H */
