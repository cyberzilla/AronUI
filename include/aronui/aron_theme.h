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
    ARON_STYLE_FLUENT = 0,
    ARON_STYLE_OCEAN,
    ARON_STYLE_ROSE,
    ARON_STYLE_SLATE
} AronThemeStyle;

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
    AronColor titlebar_fg;
    AronColor titlebar_hover;
    AronColor popup;
    AronColor overlay_scrim;

    /* Sidebar & Card Header tokens */
    AronColor sidebar_bg;
    AronColor sidebar_border;
    AronColor sidebar_item_border;
    AronColor sidebar_text;
    AronColor sidebar_hover_bg;
    AronColor sidebar_hover_fg;
    AronColor sidebar_active_bg;
    AronColor sidebar_active_fg;
    AronColor sidebar_active_bar;

    AronColor card_header_top;
    AronColor card_header_bot;
    AronColor card_header_border;

    /* Strokes */
    AronColor border_card;
    AronColor border_control;
    AronColor border_focus;
    AronColor divider;

    /* Text */
    AronColor text_primary;
    AronColor text_heading;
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
    float btn_radius;
    float radius_sm;
    float radius_md;
    float radius_lg;
    float radius_pill;

    /* Typography scale */
    float font_sizes[ARON_FONT_COUNT];
} AronTheme;

AronTheme aron_theme_preset(bool dark);
AronTheme aron_theme_preset_style(bool dark, AronThemeStyle style);
void aron_theme_apply_backdrop(AronTheme *theme, AronBackdropMode backdrop);

#ifdef __cplusplus
}
#endif

#endif /* ARONUI_ARON_THEME_H */
