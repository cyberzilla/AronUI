#include "aronui/aron_theme.h"

static void aron__theme_init_metrics(AronTheme *t, AronThemeStyle style) {
    t->shadow_sm = 3.0f;
    t->shadow_md = 6.0f;
    t->shadow_lg = 12.0f;

    t->btn_radius = (style == ARON_STYLE_FLUENT) ? 5.0f : 4.0f;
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
        t->canvas              = aron_rgb(245, 246, 248);
        t->layer_card          = aron_rgb(255, 255, 255);
        t->layer_subtle        = aron_rgb(249, 250, 251);
        t->titlebar            = aron_rgb(243, 245, 248);
        t->titlebar_fg         = aron_rgb(28, 30, 34);
        t->titlebar_hover      = aron_rgba(0, 0, 0, 14);
        t->popup               = aron_rgb(253, 253, 254);
        t->overlay_scrim       = aron_rgba(0, 0, 0, 72);

        t->sidebar_bg          = aron_rgb(244, 245, 248);
        t->sidebar_border      = aron_rgba(0, 0, 0, 16);
        t->sidebar_item_border = (AronColor){0};
        t->sidebar_text        = aron_rgb(86, 92, 102);
        t->sidebar_hover_bg    = aron_rgba(0, 0, 0, 10);
        t->sidebar_hover_fg    = aron_rgb(24, 27, 32);
        t->sidebar_active_bg   = aron_rgba(0, 0, 0, 14);
        t->sidebar_active_fg   = aron_rgb(24, 27, 32);
        t->sidebar_active_bar  = aron_rgb(0, 103, 192);

        t->card_header_top     = aron_rgb(252, 253, 254);
        t->card_header_bot     = aron_rgb(246, 248, 250);
        t->card_header_border  = aron_rgba(0, 0, 0, 14);

        t->border_card         = aron_rgba(0, 0, 0, 16);
        t->border_control      = aron_rgba(0, 0, 0, 34);
        t->border_focus        = aron_rgb(0, 103, 192);
        t->divider             = aron_rgba(0, 0, 0, 16);

        t->text_primary        = aron_rgb(27, 29, 33);
        t->text_heading        = aron_rgb(22, 25, 30);
        t->text_secondary      = aron_rgb(95, 102, 114);
        t->text_disabled       = aron_rgb(156, 163, 175);
        t->text_on_accent      = aron_rgb(255, 255, 255);

        t->accent              = aron_rgb(0, 103, 192);
        t->accent_hover        = aron_rgb(22, 116, 198);
        t->accent_press        = aron_rgb(15, 88, 165);

        t->control_bg          = aron_rgb(247, 248, 250);
        t->control_hover       = aron_rgb(238, 241, 246);
        t->control_press       = aron_rgb(227, 231, 238);

        t->ok_bg               = aron_rgb(228, 247, 230);
        t->ok_fg               = aron_rgb(15, 123, 15);
        t->ok_border           = aron_rgba(15, 123, 15, 56);

        t->warn_bg             = aron_rgb(255, 245, 212);
        t->warn_fg             = aron_rgb(157, 93, 0);
        t->warn_border         = aron_rgba(157, 93, 0, 56);

        t->err_bg              = aron_rgb(253, 233, 235);
        t->err_fg              = aron_rgb(196, 43, 28);
        t->err_border          = aron_rgba(196, 43, 28, 56);

        t->neu_bg              = aron_rgb(237, 239, 242);
        t->neu_fg              = aron_rgb(90, 96, 106);
        t->neu_border          = aron_rgba(0, 0, 0, 22);

        t->shadow_color        = aron_rgba(15, 23, 42, 22);
    } else {
        t->canvas              = aron_rgb(28, 30, 34);
        t->layer_card          = aron_rgb(40, 43, 48);
        t->layer_subtle        = aron_rgb(47, 50, 56);
        t->titlebar            = aron_rgb(28, 30, 34);
        t->titlebar_fg         = aron_rgb(245, 246, 248);
        t->titlebar_hover      = aron_rgba(255, 255, 255, 18);
        t->popup               = aron_rgb(42, 45, 51);
        t->overlay_scrim       = aron_rgba(0, 0, 0, 120);

        t->sidebar_bg          = aron_rgb(33, 36, 41);
        t->sidebar_border      = aron_rgba(255, 255, 255, 18);
        t->sidebar_item_border = (AronColor){0};
        t->sidebar_text        = aron_rgb(184, 190, 200);
        t->sidebar_hover_bg    = aron_rgba(255, 255, 255, 12);
        t->sidebar_hover_fg    = aron_rgb(245, 246, 248);
        t->sidebar_active_bg   = aron_rgba(255, 255, 255, 18);
        t->sidebar_active_fg   = aron_rgb(255, 255, 255);
        t->sidebar_active_bar  = aron_rgb(76, 194, 255);

        t->card_header_top     = aron_rgb(46, 50, 56);
        t->card_header_bot     = aron_rgb(40, 43, 48);
        t->card_header_border  = aron_rgba(255, 255, 255, 18);

        t->border_card         = aron_rgba(255, 255, 255, 16);
        t->border_control      = aron_rgba(255, 255, 255, 26);
        t->border_focus        = aron_rgb(76, 194, 255);
        t->divider             = aron_rgba(255, 255, 255, 18);

        t->text_primary        = aron_rgb(242, 244, 247);
        t->text_heading        = aron_rgb(248, 250, 252);
        t->text_secondary      = aron_rgb(176, 182, 192);
        t->text_disabled       = aron_rgb(112, 118, 128);
        t->text_on_accent      = aron_rgb(0, 0, 0);

        t->accent              = aron_rgb(76, 194, 255);
        t->accent_hover        = aron_rgb(98, 204, 255);
        t->accent_press        = aron_rgb(56, 168, 226);

        t->control_bg          = aron_rgb(50, 54, 60);
        t->control_hover       = aron_rgb(60, 64, 72);
        t->control_press       = aron_rgb(43, 46, 52);

        t->ok_bg               = aron_rgb(25, 58, 30);
        t->ok_fg               = aron_rgb(108, 203, 95);
        t->ok_border           = aron_rgba(108, 203, 95, 64);

        t->warn_bg             = aron_rgb(67, 53, 25);
        t->warn_fg             = aron_rgb(252, 225, 0);
        t->warn_border         = aron_rgba(252, 225, 0, 64);

        t->err_bg              = aron_rgb(68, 39, 38);
        t->err_fg              = aron_rgb(255, 153, 164);
        t->err_border          = aron_rgba(255, 153, 164, 64);

        t->neu_bg              = aron_rgb(54, 58, 64);
        t->neu_fg              = aron_rgb(195, 200, 208);
        t->neu_border          = aron_rgba(255, 255, 255, 24);

        t->shadow_color        = aron_rgba(0, 0, 0, 88);
    }
}

AronTheme aron_theme_preset_style(bool dark, AronThemeStyle style) {
    AronTheme t = {0};
    t.dark = dark;
    aron__theme_init_metrics(&t, style);
    aron__theme_fill_fluent(&t, dark);

    if (style == ARON_STYLE_OCEAN) {
        t.titlebar           = dark ? aron_rgb(36, 92, 142) : aron_rgb(55, 128, 178);
        t.titlebar_fg        = aron_rgb(255, 255, 255);
        t.titlebar_hover     = aron_rgba(0, 0, 0, 42);
        if (!dark) {
            t.sidebar_bg         = aron_rgb(241, 244, 248);
            t.sidebar_active_bg  = aron_rgb(255, 255, 255);
            t.sidebar_active_fg  = aron_rgb(37, 114, 176);
            t.sidebar_active_bar = aron_rgb(43, 125, 188);
            t.accent             = aron_rgb(50, 125, 188);
            t.accent_hover       = aron_rgb(39, 106, 164);
            t.text_heading       = aron_rgb(34, 108, 168);
        } else {
            t.sidebar_bg         = aron_rgb(30, 38, 42);
            t.sidebar_active_bg  = aron_rgb(20, 26, 29);
            t.sidebar_active_fg  = aron_rgb(115, 185, 238);
            t.sidebar_active_bar = aron_rgb(92, 164, 224);
            t.accent             = aron_rgb(66, 148, 214);
            t.accent_hover       = aron_rgb(86, 166, 228);
            t.text_on_accent     = aron_rgb(255, 255, 255);
            t.text_heading       = aron_rgb(122, 186, 236);
        }
    } else if (style == ARON_STYLE_ROSE) {
        t.titlebar           = dark ? aron_rgb(148, 48, 92) : aron_rgb(184, 62, 114);
        t.titlebar_fg        = aron_rgb(255, 255, 255);
        t.titlebar_hover     = aron_rgba(0, 0, 0, 44);
        t.accent             = dark ? aron_rgb(228, 110, 162) : aron_rgb(184, 62, 114);
        t.accent_hover       = dark ? aron_rgb(240, 134, 180) : aron_rgb(160, 48, 96);
        t.accent_press       = aron_rgb(138, 40, 82);
        t.sidebar_active_bar = t.accent;
        t.sidebar_active_fg  = dark ? aron_rgb(248, 170, 206) : aron_rgb(162, 46, 98);
        t.border_focus       = t.accent;
        t.text_heading       = t.sidebar_active_fg;
        t.text_on_accent     = dark ? aron_rgb(24, 14, 20) : aron_rgb(255, 255, 255);
    } else if (style == ARON_STYLE_SLATE) {
        t.titlebar           = dark ? aron_rgb(38, 42, 48) : aron_rgb(56, 62, 70);
        t.titlebar_fg        = aron_rgb(255, 255, 255);
        t.titlebar_hover     = aron_rgba(255, 255, 255, 34);
        if (!dark) {
            t.sidebar_bg         = aron_rgb(232, 235, 240);
            t.sidebar_active_bg  = aron_rgb(255, 255, 255);
            t.sidebar_active_fg  = aron_rgb(42, 48, 56);
            t.sidebar_active_bar = aron_rgb(58, 66, 78);
            t.accent             = aron_rgb(58, 66, 78);
            t.accent_hover       = aron_rgb(42, 48, 56);
            t.text_heading       = aron_rgb(42, 48, 56);
        } else {
            t.accent             = aron_rgb(148, 163, 184);
            t.accent_hover       = aron_rgb(176, 190, 208);
            t.sidebar_active_bar = t.accent;
            t.sidebar_active_fg  = aron_rgb(240, 244, 248);
        }
    }

    return t;
}

void aron_theme_apply_backdrop(AronTheme *theme, AronBackdropMode backdrop) {
    if (theme == NULL || backdrop == ARON_BACKDROP_SOLID) {
        return;
    }
    bool acrylic = (backdrop == ARON_BACKDROP_ACRYLIC);
    int rb_diff = (int)theme->titlebar.r - (int)theme->titlebar.b;
    if (rb_diff < 0) rb_diff = -rb_diff;
    bool neutral_tb = (rb_diff < 24);

    uint8_t tb_a = acrylic ? (neutral_tb ? 104u : 192u) : (neutral_tb ? 168u : 220u);
    uint8_t sb_a = acrylic ? 76u : 155u;
    uint8_t card_a = acrylic ? (theme->dark ? 155u : 178u) : (theme->dark ? 215u : 230u);
    uint8_t sub_a = acrylic ? (theme->dark ? 120u : 142u) : (theme->dark ? 185u : 206u);
    uint8_t ctrl_a = acrylic ? (theme->dark ? 165u : 190u) : (theme->dark ? 215u : 230u);

    theme->titlebar.a = tb_a;
    theme->sidebar_bg.a = sb_a;
    theme->layer_card.a = card_a;
    theme->layer_subtle.a = sub_a;
    theme->control_bg.a = ctrl_a;
    theme->canvas.a = 0u; /* Allow OS Mica/Acrylic material to shine cleanly behind content */
}

AronTheme aron_theme_preset(bool dark) {
    return aron_theme_preset_style(dark, ARON_STYLE_FLUENT);
}
