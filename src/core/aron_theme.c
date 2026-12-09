#include "aronui/aron_theme.h"

static void aron__theme_init_metrics(AronTheme *t, AronThemeStyle style) {
    t->shadow_sm = 4.0f;
    t->shadow_md = 8.0f;
    t->shadow_lg = 16.0f;

    t->btn_radius = (style == ARON_STYLE_FLUENT) ? 6.0f : 3.5f;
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

static void aron__theme_fill_fluent(AronTheme *t, bool dark) {
    if (!dark) {
        t->canvas            = aron_rgb(243, 243, 243);
        t->layer_card        = aron_rgb(255, 255, 255);
        t->layer_subtle      = aron_rgb(249, 249, 249);
        t->titlebar          = aron_rgb(243, 243, 243);
        t->titlebar_fg       = aron_rgb(27, 27, 27);
        t->titlebar_hover    = aron_rgba(0, 0, 0, 14);
        t->popup             = aron_rgb(252, 252, 252);
        t->overlay_scrim     = aron_rgba(0, 0, 0, 77);

        t->sidebar_bg        = aron_rgb(249, 249, 249);
        t->sidebar_border    = aron_rgba(0, 0, 0, 18);
        t->sidebar_item_border = (AronColor){0};
        t->sidebar_text      = aron_rgb(95, 95, 95);
        t->sidebar_hover_bg  = aron_rgba(0, 0, 0, 10);
        t->sidebar_hover_fg  = aron_rgb(27, 27, 27);
        t->sidebar_active_bg = aron_rgba(0, 0, 0, 14);
        t->sidebar_active_fg = aron_rgb(27, 27, 27);
        t->sidebar_active_bar = aron_rgb(0, 103, 192);

        t->card_header_top   = aron_rgb(255, 255, 255);
        t->card_header_bot   = aron_rgb(248, 249, 251);
        t->card_header_border = aron_rgba(0, 0, 0, 18);

        t->border_card       = aron_rgba(0, 0, 0, 18);
        t->border_control    = aron_rgba(0, 0, 0, 36);
        t->border_focus      = aron_rgb(0, 103, 192);
        t->divider           = aron_rgba(0, 0, 0, 18);

        t->text_primary      = aron_rgb(27, 27, 27);
        t->text_heading      = aron_rgb(27, 27, 27);
        t->text_secondary    = aron_rgb(95, 95, 95);
        t->text_disabled     = aron_rgb(155, 155, 155);
        t->text_on_accent    = aron_rgb(255, 255, 255);

        t->accent            = aron_rgb(0, 103, 192);
        t->accent_hover      = aron_rgb(25, 117, 197);
        t->accent_press      = aron_rgb(49, 131, 202);

        t->control_bg        = aron_rgba(255, 255, 255, 230);
        t->control_hover     = aron_rgb(245, 247, 250);
        t->control_press     = aron_rgb(235, 238, 242);

        t->ok_bg             = aron_rgb(223, 246, 221);
        t->ok_fg             = aron_rgb(15, 123, 15);
        t->ok_border         = aron_rgba(15, 123, 15, 64);

        t->warn_bg           = aron_rgb(255, 244, 206);
        t->warn_fg           = aron_rgb(157, 93, 0);
        t->warn_border       = aron_rgba(157, 93, 0, 64);

        t->err_bg            = aron_rgb(253, 231, 233);
        t->err_fg            = aron_rgb(196, 43, 28);
        t->err_border        = aron_rgba(196, 43, 28, 64);

        t->neu_bg            = aron_rgb(237, 237, 237);
        t->neu_fg            = aron_rgb(95, 95, 95);
        t->neu_border        = aron_rgba(0, 0, 0, 28);

        t->shadow_color      = aron_rgba(0, 0, 0, 32);
    } else {
        t->canvas            = aron_rgb(32, 32, 32);
        t->layer_card        = aron_rgb(43, 43, 43);
        t->layer_subtle      = aron_rgb(50, 50, 50);
        t->titlebar          = aron_rgb(32, 32, 32);
        t->titlebar_fg       = aron_rgb(245, 245, 245);
        t->titlebar_hover    = aron_rgba(255, 255, 255, 20);
        t->popup             = aron_rgb(44, 44, 44);
        t->overlay_scrim     = aron_rgba(0, 0, 0, 128);

        t->sidebar_bg        = aron_rgb(38, 38, 38);
        t->sidebar_border    = aron_rgba(255, 255, 255, 20);
        t->sidebar_item_border = (AronColor){0};
        t->sidebar_text      = aron_rgb(185, 185, 185);
        t->sidebar_hover_bg  = aron_rgba(255, 255, 255, 14);
        t->sidebar_hover_fg  = aron_rgb(245, 245, 245);
        t->sidebar_active_bg = aron_rgba(255, 255, 255, 20);
        t->sidebar_active_fg = aron_rgb(255, 255, 255);
        t->sidebar_active_bar = aron_rgb(76, 194, 255);

        t->card_header_top   = aron_rgb(50, 50, 50);
        t->card_header_bot   = aron_rgb(43, 43, 43);
        t->card_header_border = aron_rgba(255, 255, 255, 20);

        t->border_card       = aron_rgba(255, 255, 255, 18);
        t->border_control    = aron_rgba(255, 255, 255, 28);
        t->border_focus      = aron_rgb(76, 194, 255);
        t->divider           = aron_rgba(255, 255, 255, 20);

        t->text_primary      = aron_rgb(245, 245, 245);
        t->text_heading      = aron_rgb(245, 245, 245);
        t->text_secondary    = aron_rgb(185, 185, 185);
        t->text_disabled     = aron_rgb(115, 115, 115);
        t->text_on_accent    = aron_rgb(0, 0, 0);

        t->accent            = aron_rgb(76, 194, 255);
        t->accent_hover      = aron_rgb(71, 177, 232);
        t->accent_press      = aron_rgb(66, 161, 210);

        t->control_bg        = aron_rgb(52, 52, 52);
        t->control_hover     = aron_rgb(62, 62, 62);
        t->control_press     = aron_rgb(46, 46, 46);

        t->ok_bg             = aron_rgb(25, 58, 30);
        t->ok_fg             = aron_rgb(108, 203, 95);
        t->ok_border         = aron_rgba(108, 203, 95, 72);

        t->warn_bg           = aron_rgb(67, 53, 25);
        t->warn_fg           = aron_rgb(252, 225, 0);
        t->warn_border       = aron_rgba(252, 225, 0, 72);

        t->err_bg            = aron_rgb(68, 39, 38);
        t->err_fg            = aron_rgb(255, 153, 164);
        t->err_border        = aron_rgba(255, 153, 164, 72);

        t->neu_bg            = aron_rgb(56, 56, 56);
        t->neu_fg            = aron_rgb(195, 195, 195);
        t->neu_border        = aron_rgba(255, 255, 255, 28);

        t->shadow_color      = aron_rgba(0, 0, 0, 96);
    }
}

AronTheme aron_theme_preset_style(bool dark, AronThemeStyle style) {
    AronTheme t = {0};
    t.dark = dark;
    aron__theme_init_metrics(&t, style);

    if (style == ARON_STYLE_FLUENT) {
        aron__theme_fill_fluent(&t, dark);
        return t;
    }

    if (!dark) {
        /* AceLite Classic Light palette (tokens.css) */
        t.canvas             = aron_rgb(245, 247, 250); /* clean Ace backdrop under #FFFFFF cards */
        t.layer_card         = aron_rgb(255, 255, 255); /* --ace-surface */
        t.layer_subtle       = aron_rgb(248, 249, 251); /* --ace-surface-alt */
        t.titlebar           = aron_rgb(67, 142, 185);  /* --ace-navbar-bg (#438eb9) */
        t.titlebar_fg        = aron_rgb(255, 255, 255);
        t.titlebar_hover     = aron_rgba(0, 0, 0, 48);
        t.popup              = aron_rgb(255, 255, 255);
        t.overlay_scrim      = aron_rgba(15, 23, 42, 92);

        t.sidebar_bg         = aron_rgb(242, 242, 242); /* --sb-bg (#f2f2f2) */
        t.sidebar_border     = aron_rgb(204, 204, 204); /* --sb-border (#cccccc) */
        t.sidebar_item_border = aron_rgb(229, 229, 229); /* --sb-item-border (#e5e5e5) */
        t.sidebar_text       = aron_rgb(88, 88, 88);    /* --sb-text (#585858) */
        t.sidebar_hover_bg   = aron_rgb(255, 255, 255);
        t.sidebar_hover_fg   = aron_rgb(43, 125, 188);  /* --sb-hover-color (#2b7dbc) */
        t.sidebar_active_bg  = aron_rgb(255, 255, 255);
        t.sidebar_active_fg  = aron_rgb(43, 125, 188);  /* --sb-active-color (#2b7dbc) */
        t.sidebar_active_bar = aron_rgb(43, 125, 188);

        t.card_header_top    = aron_rgb(255, 255, 255); /* card.css gradient #fff -> #efefef */
        t.card_header_bot    = aron_rgb(239, 239, 239);
        t.card_header_border = aron_rgb(221, 221, 221); /* #dddddd */

        t.border_card        = aron_rgb(229, 229, 229); /* --ace-border (#e5e5e5) */
        t.border_control     = aron_rgb(213, 213, 213); /* --ace-border-strong (#d5d5d5) */
        t.border_focus       = aron_rgb(66, 139, 202);  /* --ace-primary (#428bca) */
        t.divider            = aron_rgb(229, 229, 229);

        t.text_primary       = aron_rgb(57, 57, 57);    /* --ace-text (#393939) */
        t.text_heading       = aron_rgb(38, 121, 181);  /* --ace-text-heading (#2679b5) */
        t.text_secondary     = aron_rgb(119, 119, 119); /* --ace-text-muted (#777777) */
        t.text_disabled      = aron_rgb(165, 173, 184);
        t.text_on_accent     = aron_rgb(255, 255, 255);

        t.accent             = aron_rgb(66, 139, 202);  /* --ace-primary (#428bca) */
        t.accent_hover       = aron_rgb(48, 113, 169);  /* --ace-primary-hover (#3071a9) */
        t.accent_press       = aron_rgb(38, 92, 138);

        t.control_bg         = aron_rgb(241, 245, 249); /* --btn-light (#f1f5f9) */
        t.control_hover      = aron_rgb(226, 232, 240);
        t.control_press      = aron_rgb(213, 222, 234);

        t.ok_bg              = aron_rgb(238, 246, 236); /* --ace-success-soft */
        t.ok_fg              = aron_rgb(44, 122, 56);   /* #2c7a38 */
        t.ok_border          = aron_rgb(188, 227, 194); /* #bce3c2 */

        t.warn_bg            = aron_rgb(254, 246, 232); /* --ace-warning-soft */
        t.warn_fg            = aron_rgb(156, 101, 15);  /* #9c650f */
        t.warn_border        = aron_rgb(240, 215, 167); /* #f0d7a7 */

        t.err_bg             = aron_rgb(252, 236, 235); /* --ace-danger-soft */
        t.err_fg             = aron_rgb(179, 52, 48);   /* #b33430 / #d15b47 */
        t.err_border         = aron_rgb(242, 194, 192); /* #f2c2c0 */

        t.neu_bg             = aron_rgb(234, 237, 241); /* badge-soft-muted */
        t.neu_fg             = aron_rgb(85, 98, 112);
        t.neu_border         = aron_rgb(215, 221, 229);

        t.shadow_color       = aron_rgba(15, 23, 42, 22);
    } else {
        /* AceLite Skin-1 Dark (#222a2d & #2c6aa0) */
        t.canvas             = aron_rgb(24, 30, 33);
        t.layer_card         = aron_rgb(34, 42, 45);    /* #222a2d */
        t.layer_subtle       = aron_rgb(42, 51, 55);
        t.titlebar           = aron_rgb(44, 106, 160);  /* #2c6aa0 */
        t.titlebar_fg        = aron_rgb(255, 255, 255);
        t.titlebar_hover     = aron_rgba(0, 0, 0, 56);
        t.popup              = aron_rgb(36, 45, 48);
        t.overlay_scrim      = aron_rgba(0, 0, 0, 140);

        t.sidebar_bg         = aron_rgb(34, 42, 45);    /* skin-1 #222a2d */
        t.sidebar_border     = aron_rgb(63, 78, 84);    /* #3f4e54 */
        t.sidebar_item_border = aron_rgb(53, 66, 71);
        t.sidebar_text       = aron_rgb(184, 194, 200); /* #b8c2c8 */
        t.sidebar_hover_bg   = aron_rgb(65, 75, 81);    /* #414b51 */
        t.sidebar_hover_fg   = aron_rgb(225, 234, 241);
        t.sidebar_active_bg  = aron_rgb(20, 26, 27);    /* #141a1b */
        t.sidebar_active_fg  = aron_rgb(123, 183, 229); /* #7bb7e5 */
        t.sidebar_active_bar = aron_rgb(98, 156, 201);  /* #629cc9 */

        t.card_header_top    = aron_rgb(45, 55, 59);
        t.card_header_bot    = aron_rgb(34, 42, 45);
        t.card_header_border = aron_rgb(63, 78, 84);

        t.border_card        = aron_rgb(56, 70, 75);
        t.border_control     = aron_rgb(74, 92, 99);
        t.border_focus       = aron_rgb(123, 183, 229);
        t.divider            = aron_rgb(58, 71, 77);

        t.text_primary       = aron_rgb(230, 236, 240);
        t.text_heading       = aron_rgb(123, 183, 229); /* #7bb7e5 */
        t.text_secondary     = aron_rgb(154, 168, 176);
        t.text_disabled      = aron_rgb(104, 118, 126);
        t.text_on_accent     = aron_rgb(255, 255, 255);

        t.accent             = aron_rgb(66, 139, 202);
        t.accent_hover       = aron_rgb(88, 155, 214);
        t.accent_press       = aron_rgb(48, 113, 169);

        t.control_bg         = aron_rgb(48, 59, 64);
        t.control_hover      = aron_rgb(59, 72, 78);
        t.control_press      = aron_rgb(38, 47, 51);

        t.ok_bg              = aron_rgb(26, 54, 34);
        t.ok_fg              = aron_rgb(135, 184, 127); /* --ace-success */
        t.ok_border          = aron_rgb(56, 108, 66);

        t.warn_bg            = aron_rgb(64, 49, 24);
        t.warn_fg            = aron_rgb(255, 183, 82);  /* --ace-warning */
        t.warn_border        = aron_rgb(122, 89, 38);

        t.err_bg             = aron_rgb(68, 34, 33);
        t.err_fg             = aron_rgb(230, 128, 114);
        t.err_border         = aron_rgb(132, 62, 58);

        t.neu_bg             = aron_rgb(48, 59, 64);
        t.neu_fg             = aron_rgb(190, 202, 209);
        t.neu_border         = aron_rgb(72, 88, 95);

        t.shadow_color       = aron_rgba(0, 0, 0, 110);
    }

    if (style == ARON_STYLE_ACE_PLUM) {
        t.titlebar           = aron_rgb(198, 72, 126);  /* skin-2 #c6487e */
        t.titlebar_fg        = aron_rgb(255, 255, 255);
        t.sidebar_bg         = dark ? aron_rgb(57, 57, 57) : aron_rgb(80, 80, 80); /* #505050 / #393939 */
        t.sidebar_border     = aron_rgb(72, 72, 72);
        t.sidebar_item_border = aron_rgb(72, 72, 72);
        t.sidebar_text       = aron_rgb(230, 230, 230);
        t.sidebar_hover_bg   = aron_rgb(189, 76, 129);  /* #bd4c81 */
        t.sidebar_hover_fg   = aron_rgb(255, 255, 255);
        t.sidebar_active_bg  = aron_rgb(36, 36, 36);    /* #242424 */
        t.sidebar_active_fg  = aron_rgb(255, 255, 255);
        t.sidebar_active_bar = aron_rgb(219, 52, 138);  /* #db348a */
        t.accent             = aron_rgb(198, 72, 126);
        t.accent_hover       = aron_rgb(176, 56, 108);
        t.accent_press       = aron_rgb(148, 44, 90);
        t.border_focus       = aron_rgb(219, 52, 138);
        t.text_heading       = dark ? aron_rgb(249, 168, 212) : aron_rgb(168, 48, 102);
    } else if (style == ARON_STYLE_ACE_SILVER) {
        t.titlebar           = aron_rgb(64, 64, 64);    /* skin-3 #404040 */
        t.titlebar_fg        = aron_rgb(255, 255, 255);
        if (!dark) {
            t.sidebar_bg         = aron_rgb(219, 219, 219); /* #dbdbdb */
            t.sidebar_border     = aron_rgb(164, 198, 221); /* #a4c6dd */
            t.sidebar_item_border = aron_rgb(242, 242, 242);
            t.sidebar_text       = aron_rgb(90, 90, 90);
            t.sidebar_hover_bg   = aron_rgb(255, 255, 255);
            t.sidebar_hover_fg   = aron_rgb(51, 123, 183);
            t.sidebar_active_bg  = aron_rgb(238, 248, 255); /* #eef8ff */
            t.sidebar_active_fg  = aron_rgb(77, 150, 203);  /* #4d96cb */
            t.sidebar_active_bar = aron_rgb(77, 150, 203);
        }
    }

    return t;
}

AronTheme aron_theme_preset(bool dark) {
    return aron_theme_preset_style(dark, ARON_STYLE_ACELITE);
}
