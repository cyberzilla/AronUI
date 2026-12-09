#include "aronui/aron_theme.h"

static void aron__theme_init_metrics(AronTheme *t) {
    t->shadow_sm = 4.0f;
    t->shadow_md = 8.0f;
    t->shadow_lg = 16.0f;

    t->radius_sm = 4.0f;
    t->radius_md = 6.0f;
    t->radius_lg = 10.0f;
    t->radius_pill = 9999.0f;

    t->font_sizes[ARON_FONT_CAPTION]   = 12.0f;
    t->font_sizes[ARON_FONT_BODY]      = 14.0f;
    t->font_sizes[ARON_FONT_BODY_BOLD] = 14.0f;
    t->font_sizes[ARON_FONT_SUBTITLE]  = 16.0f;
    t->font_sizes[ARON_FONT_TITLE]     = 20.0f;
    t->font_sizes[ARON_FONT_MONO]      = 13.0f;
}

AronTheme aron_theme_preset(bool dark) {
    AronTheme t = {0};
    t.dark = dark;
    aron__theme_init_metrics(&t);

    if (!dark) {
        t.canvas         = aron_rgb(243, 243, 243);
        t.layer_card     = aron_rgb(255, 255, 255);
        t.layer_subtle   = aron_rgb(249, 249, 249);
        t.titlebar       = aron_rgb(243, 243, 243);
        t.popup          = aron_rgb(252, 252, 252);
        t.overlay_scrim  = aron_rgba(0, 0, 0, 77);

        t.border_card    = aron_rgba(0, 0, 0, 18);
        t.border_control = aron_rgba(0, 0, 0, 36);
        t.border_focus   = aron_rgb(27, 27, 27);
        t.divider        = aron_rgba(0, 0, 0, 18);

        t.text_primary   = aron_rgb(27, 27, 27);
        t.text_secondary = aron_rgb(95, 95, 95);
        t.text_disabled  = aron_rgb(155, 155, 155);
        t.text_on_accent = aron_rgb(255, 255, 255);

        t.accent         = aron_rgb(0, 103, 192);
        t.accent_hover   = aron_rgb(25, 117, 197);
        t.accent_press   = aron_rgb(49, 131, 202);

        t.control_bg     = aron_rgba(255, 255, 255, 210);
        t.control_hover  = aron_rgba(249, 249, 249, 245);
        t.control_press  = aron_rgba(238, 238, 238, 225);

        t.ok_bg          = aron_rgb(223, 246, 221);
        t.ok_fg          = aron_rgb(15, 123, 15);
        t.ok_border      = aron_rgba(15, 123, 15, 64);

        t.warn_bg        = aron_rgb(255, 244, 206);
        t.warn_fg        = aron_rgb(157, 93, 0);
        t.warn_border    = aron_rgba(157, 93, 0, 64);

        t.err_bg         = aron_rgb(253, 231, 233);
        t.err_fg         = aron_rgb(196, 43, 28);
        t.err_border     = aron_rgba(196, 43, 28, 64);

        t.neu_bg         = aron_rgb(237, 237, 237);
        t.neu_fg         = aron_rgb(95, 95, 95);
        t.neu_border     = aron_rgba(0, 0, 0, 28);

        t.shadow_color   = aron_rgba(0, 0, 0, 36);
    } else {
        t.canvas         = aron_rgb(32, 32, 32);
        t.layer_card     = aron_rgb(43, 43, 43);
        t.layer_subtle   = aron_rgb(50, 50, 50);
        t.titlebar       = aron_rgb(32, 32, 32);
        t.popup          = aron_rgb(44, 44, 44);
        t.overlay_scrim  = aron_rgba(0, 0, 0, 128);

        t.border_card    = aron_rgba(255, 255, 255, 18);
        t.border_control = aron_rgba(255, 255, 255, 28);
        t.border_focus   = aron_rgb(255, 255, 255);
        t.divider        = aron_rgba(255, 255, 255, 20);

        t.text_primary   = aron_rgb(245, 245, 245);
        t.text_secondary = aron_rgb(185, 185, 185);
        t.text_disabled  = aron_rgb(115, 115, 115);
        t.text_on_accent = aron_rgb(0, 0, 0);

        t.accent         = aron_rgb(76, 194, 255);
        t.accent_hover   = aron_rgb(71, 177, 232);
        t.accent_press   = aron_rgb(66, 161, 210);

        t.control_bg     = aron_rgba(255, 255, 255, 15);
        t.control_hover  = aron_rgba(255, 255, 255, 24);
        t.control_press  = aron_rgba(255, 255, 255, 10);

        t.ok_bg          = aron_rgb(25, 58, 30);
        t.ok_fg          = aron_rgb(108, 203, 95);
        t.ok_border      = aron_rgba(108, 203, 95, 72);

        t.warn_bg        = aron_rgb(67, 53, 25);
        t.warn_fg        = aron_rgb(252, 225, 0);
        t.warn_border    = aron_rgba(252, 225, 0, 72);

        t.err_bg         = aron_rgb(68, 39, 38);
        t.err_fg         = aron_rgb(255, 153, 164);
        t.err_border     = aron_rgba(255, 153, 164, 72);

        t.neu_bg         = aron_rgb(56, 56, 56);
        t.neu_fg         = aron_rgb(195, 195, 195);
        t.neu_border     = aron_rgba(255, 255, 255, 28);

        t.shadow_color   = aron_rgba(0, 0, 0, 96);
    }

    return t;
}
