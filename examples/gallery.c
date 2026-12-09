#include "gallery.h"

#include <stdio.h>
#include <string.h>

void aron_gallery_state_init(AronGalleryState *st) {
    if (st == NULL) {
        return;
    }
    memset(st, 0, sizeof(*st));
    st->page_anim_t = 1.0f;
    st->theme_choice = (int)ARON_THEME_SYSTEM;
    st->style_choice = (int)ARON_STYLE_FLUENT;
    st->backdrop_choice = (int)ARON_BACKDROP_MICA;
    st->titlebar_choice = (int)ARON_TITLEBAR_STANDARD;
    st->progress_val = 0.68f;
    st->spin_count = 4;
    st->perf_profile = 1;
    st->notify_enabled = true;
    st->auto_sync = true;
    (void)snprintf(st->name_buf, sizeof(st->name_buf), "AronUI Fluent Studio");
    (void)snprintf(st->notes_buf, sizeof(st->notes_buf),
                   "Single native binary (~276 KB).\nPure C11, Direct2D, DirectWrite + Windows 11 Mica/Acrylic.");
    (void)snprintf(st->toast_msg, sizeof(st->toast_msg), "AronUI workspace initialized cleanly.");
}

static void aron__gallery_vrow(AronCtx *ui, int row_idx, void *ud) {
    (void)ud;
    char buf[64];
    (void)snprintf(buf, sizeof(buf), "Telemetry Event #%04d", row_idx + 1);
    aron_label(ui, buf, ARON_FONT_BODY, (AronColor){0});
    aron_spacer_flex(ui, 1.0f);
    aron_badge(ui, (row_idx % 3 == 0) ? "Online" : "Queued",
               (row_idx % 3 == 0) ? ARON_TONE_OK : ARON_TONE_NEUTRAL);
}

static AronThemeStyle aron__idx_to_style(int idx) {
    if (idx == 1) return ARON_STYLE_OCEAN;
    if (idx == 2) return ARON_STYLE_ROSE;
    if (idx == 3) return ARON_STYLE_SLATE;
    return ARON_STYLE_FLUENT;
}

static void aron__gallery_overview(AronCtx *ui, AronGalleryState *st) {
    const char *tabs[] = {"Summary", "Architecture"};
    (void)aron_tabs(ui, "ov_tabs", tabs, 2, &st->overview_tab);

    /* KPI metric strip */
    ARON_ROW(ui, &(AronBoxCfg){.width = ARON_GROW(1.0f), .gap = 12.0f}) {
        aron_card_accent_begin(ui, "kpi_size", ARON_TONE_ACCENT, NULL);
        aron_spacer(ui, 2.0f);
        aron_label(ui, "EXECUTABLE SIZE", ARON_FONT_CAPTION, (AronColor){0});
        aron_label(ui, "~276 KB", ARON_FONT_TITLE, (AronColor){0});
        aron_badge(ui, "Static /MT", ARON_TONE_ACCENT);
        aron_card_end(ui);

        aron_card_accent_begin(ui, "kpi_deps", ARON_TONE_OK, NULL);
        aron_spacer(ui, 2.0f);
        aron_label(ui, "RUNTIME DEPS", ARON_FONT_CAPTION, (AronColor){0});
        aron_label(ui, "0 DLLs", ARON_FONT_TITLE, (AronColor){0});
        aron_badge(ui, "OS-Native", ARON_TONE_OK);
        aron_card_end(ui);

        aron_card_accent_begin(ui, "kpi_render", ARON_TONE_WARN, NULL);
        aron_spacer(ui, 2.0f);
        aron_label(ui, "RENDER ENGINE", ARON_FONT_CAPTION, (AronColor){0});
        aron_label(ui, "D2D + DWrite", ARON_FONT_TITLE, (AronColor){0});
        aron_badge(ui, "PerMonitorV2", ARON_TONE_WARN);
        aron_card_end(ui);
    }

    ARON_CARD(ui, "ov_hero", NULL) {
        aron_card_header(ui, "Appearance, Backdrops & Title Bars", "Live Preview", ARON_TONE_ACCENT);
        aron_status_banner(ui,
                           st->overview_tab == 0
                               ? "Fluid transitions, keyboard focus rings, crisp vector icons, Mica/Acrylic backdrops, and auto-hiding scrollbars."
                               : "Zero external runtime DLLs. Pure C11 public API over Core, Win32 Platform, and Direct2D/DirectWrite Backend.",
                           st->overview_tab == 0 ? ARON_TONE_ACCENT : ARON_TONE_OK);

        ARON_COL(ui, &(AronBoxCfg){.width = ARON_GROW(1.0f), .gap = 10.0f}) {
            ARON_COL(ui, &(AronBoxCfg){.width = ARON_GROW(1.0f), .gap = 6.0f}) {
                aron_label(ui, "Theme Mode", ARON_FONT_BODY_BOLD, (AronColor){0});
                ARON_ROW(ui, &(AronBoxCfg){.width = ARON_GROW(1.0f), .gap = 14.0f, .align = ARON_ALIGN_CENTER}) {
                    if (aron_radio_button(ui, "th_grp", "Light", 0, &st->theme_choice)) {
                        aron_set_theme_mode(ui, ARON_THEME_LIGHT);
                    }
                    if (aron_radio_button(ui, "th_grp", "Dark", 1, &st->theme_choice)) {
                        aron_set_theme_mode(ui, ARON_THEME_DARK);
                    }
                    if (aron_radio_button(ui, "th_grp", "System", 2, &st->theme_choice)) {
                        aron_set_theme_mode(ui, ARON_THEME_SYSTEM);
                    }
                }
            }

            ARON_COL(ui, &(AronBoxCfg){.width = ARON_GROW(1.0f), .gap = 6.0f}) {
                aron_label(ui, "Style, Backdrop & Title Bar", ARON_FONT_BODY_BOLD, (AronColor){0});
                ARON_ROW(ui, &(AronBoxCfg){.width = ARON_GROW(1.0f), .gap = 8.0f}) {
                    const char *styles[] = {"Fluent", "Ocean Blue", "Rose Accent", "Cool Slate"};
                    if (aron_combobox(ui, "style_combo", styles, 4, &st->style_choice, 0.0f)) {
                        aron_set_theme_style(ui, aron__idx_to_style(st->style_choice));
                    }
                    const char *backdrops[] = {"Solid", "Mica", "Mica Alt", "Acrylic"};
                    if (aron_combobox(ui, "bd_combo", backdrops, 4, &st->backdrop_choice, 0.0f)) {
                        AronBackdropMode mode = ARON_BACKDROP_SOLID;
                        if (st->backdrop_choice == 1) mode = ARON_BACKDROP_MICA;
                        else if (st->backdrop_choice == 2) mode = ARON_BACKDROP_MICA_ALT;
                        else if (st->backdrop_choice == 3) mode = ARON_BACKDROP_ACRYLIC;
                        aron_set_backdrop(ui, mode);
                    }
                    const char *tb_kinds[] = {"Standard", "Compact", "Dialog", "Toolbox"};
                    (void)aron_combobox(ui, "tb_combo", tb_kinds, 4, &st->titlebar_choice, 0.0f);
                }
            }
        }
    }

    ARON_CARD(ui, "ov_prog", NULL) {
        aron_card_header(ui, "Progress & Overlays", "Animated", ARON_TONE_OK);
        aron_progress_bar(ui, st->progress_val, false);
        aron_spacer(ui, 2.0f);
        aron_progress_bar(ui, 0.0f, true);
        ARON_ROW(ui, &(AronBoxCfg){.gap = 8.0f}) {
            if (aron_button(ui, "Open Confirm Modal",
                            &(AronBtnCfg){.kind = ARON_BTN_PRIMARY, .icon = ARON_ICON_LAYERS})) {
                st->modal_open = true;
            }
            if (aron_button(ui, "Show Toast",
                            &(AronBtnCfg){.kind = ARON_BTN_SECONDARY, .icon = ARON_ICON_INFO})) {
                (void)snprintf(st->toast_msg, sizeof(st->toast_msg), "AronUI native render pipeline active.");
                st->toast_open = true;
            }
        }
    }
}

static void aron__gallery_inputs(AronCtx *ui, AronGalleryState *st) {
    ARON_CARD(ui, "in_actions", NULL) {
        aron_card_header(ui, "Buttons, Toggles & Sliders", "Interactive", ARON_TONE_ACCENT);
        ARON_ROW(ui, &(AronBoxCfg){.gap = 8.0f, .align = ARON_ALIGN_CENTER}) {
            if (aron_button(ui, "Primary Action",
                            &(AronBtnCfg){.kind = ARON_BTN_PRIMARY, .icon = ARON_ICON_CHECK})) {
                (void)snprintf(st->toast_msg, sizeof(st->toast_msg), "Primary action triggered.");
                st->toast_open = true;
            }
            (void)aron_button(ui, "Style",
                              &(AronBtnCfg){.kind = ARON_BTN_SECONDARY, .icon = ARON_ICON_PALETTE});
            (void)aron_button(ui, "Danger",
                              &(AronBtnCfg){.kind = ARON_BTN_DANGER_OUTLINE, .icon = ARON_ICON_WARN});
            (void)aron_button(ui, "Disabled", &(AronBtnCfg){.disabled = true});
            aron_tooltip(ui, "Disabled controls ignore pointer and keyboard input");
        }
        ARON_ROW(ui, &(AronBoxCfg){.gap = 18.0f, .align = ARON_ALIGN_CENTER}) {
            (void)aron_checkbox(ui, "Notifications", &st->notify_enabled);
            (void)aron_toggle_switch(ui, "Auto Sync", &st->auto_sync);
            (void)aron_number_spin(ui, "spin_workers", 1, 32, 1, &st->spin_count);
        }
        (void)aron_slider(ui, "prog_slider", 0.0f, 1.0f, &st->progress_val);
    }

    ARON_CARD(ui, "in_text", NULL) {
        aron_card_header(ui, "UTF-8 Text Inputs & File Dialog", "DirectWrite", ARON_TONE_NEUTRAL);
        (void)aron_textbox(ui, "tb_name", st->name_buf, sizeof(st->name_buf),
                           &(AronTextBoxCfg){.placeholder = "Project name..."});
        (void)aron_textbox(ui, "tb_pass", st->password_buf, sizeof(st->password_buf),
                           &(AronTextBoxCfg){.placeholder = "Secret key...", .password = true});
        (void)aron_textbox(ui, "tb_notes", st->notes_buf, sizeof(st->notes_buf),
                           &(AronTextBoxCfg){.placeholder = "Multiline notes...", .multiline = true, .height = 84.0f});
        ARON_ROW(ui, &(AronBoxCfg){.gap = 8.0f}) {
            if (aron_button(ui, "Copy Name",
                            &(AronBtnCfg){.kind = ARON_BTN_SECONDARY, .icon = ARON_ICON_COPY})) {
                (void)aron_clipboard_set(ui, st->name_buf);
                (void)snprintf(st->toast_msg, sizeof(st->toast_msg), "Copied project name to clipboard.");
                st->toast_open = true;
            }
            if (aron_button(ui, "Browse File...",
                            &(AronBtnCfg){.kind = ARON_BTN_SECONDARY, .icon = ARON_ICON_FOLDER})) {
                if (aron_dialog_open_file(ui, "All Files", "*.*", st->file_path, sizeof(st->file_path))) {
                    (void)snprintf(st->toast_msg, sizeof(st->toast_msg), "Selected a file cleanly.");
                    st->toast_open = true;
                }
            }
        }
    }
}

static void aron__gallery_lists(AronCtx *ui, AronGalleryState *st) {
    ARON_CARD(ui, "ls_card", NULL) {
        aron_card_header(ui, "Virtualized Data Stream", "10,000 Rows", ARON_TONE_OK);
        const char *presets[] = {"Fluent Cobalt", "Ocean Azure", "Rose Coral", "Slate Graphite"};
        (void)aron_combobox(ui, "preset_combo", presets, 4, &st->accent_preset, 240.0f);
        aron_virtual_list(ui, "gal_vlist", 10000, 34.0f, 0.0f, 290.0f, aron__gallery_vrow, st);
    }
}

void aron_gallery_render(AronCtx *ui, void *user_data) {
    AronGalleryState *st = (AronGalleryState *)user_data;
    if (ui == NULL || st == NULL) {
        return;
    }

    st->theme_choice = (int)aron_get_theme_mode(ui);
    st->style_choice = (int)aron_get_theme_style(ui);
    st->backdrop_choice = (int)aron_get_backdrop(ui);

    AronTitleBarKind tb_kind = (AronTitleBarKind)st->titlebar_choice;
    aron_titlebar_begin_cfg(ui, "AronUI", &(AronTitleBarCfg){
        .kind = tb_kind,
        .subtitle = (tb_kind == ARON_TITLEBAR_TOOLBOX) ? "Toolbox" : "C11 Native"
    });
    if (tb_kind == ARON_TITLEBAR_STANDARD || tb_kind == ARON_TITLEBAR_COMPACT) {
        aron_spacer_flex(ui, 1.0f);
        if (aron_button(ui, "Next Style",
                        &(AronBtnCfg){.kind = ARON_BTN_SECONDARY, .icon = ARON_ICON_PALETTE})) {
            st->style_choice = (st->style_choice + 1) % 4;
            aron_set_theme_style(ui, aron__idx_to_style(st->style_choice));
        }
        bool is_dark = aron_get_theme(ui)->dark;
        if (aron_button(ui, is_dark ? "Light" : "Dark",
                        &(AronBtnCfg){.kind = ARON_BTN_SECONDARY,
                                      .icon = is_dark ? ARON_ICON_SUN : ARON_ICON_MOON})) {
            bool next_dark = !is_dark;
            st->theme_choice = next_dark ? 1 : 0;
            aron_set_theme_mode(ui, next_dark ? ARON_THEME_DARK : ARON_THEME_LIGHT);
        }
    }
    aron_titlebar_end(ui);

    ARON_ROW(ui, &(AronBoxCfg){.width = ARON_GROW(1.0f), .height = ARON_GROW(1.0f)}) {
        aron_nav_begin(ui, "gal_nav", 216.0f);
        if (aron_nav_item_icon(ui, ARON_ICON_HOME, "Overview", st->nav_page == 0)) st->nav_page = 0;
        if (aron_nav_item_icon(ui, ARON_ICON_SLIDERS, "Inputs", st->nav_page == 1)) st->nav_page = 1;
        if (aron_nav_item_icon(ui, ARON_ICON_LAYERS, "Lists & Overlays", st->nav_page == 2)) st->nav_page = 2;
        aron_spacer_flex(ui, 1.0f);
        aron_divider(ui);
        ARON_BOX(ui, &(AronBoxCfg){.padding = ARON_PAD_XY(12.0f, 10.0f)}) {
            aron_label(ui, "C11 / Direct2D / Static /MT", ARON_FONT_CAPTION, (AronColor){0});
        }
        aron_nav_end(ui);

        if (st->nav_page != st->last_nav_page) {
            st->last_nav_page = st->nav_page;
            st->page_anim_t = 0.0f;
        }
        if (st->page_anim_t < 1.0f) {
            st->page_anim_t += 0.16f;
            if (st->page_anim_t > 1.0f) st->page_anim_t = 1.0f;
            else aron_invalidate(ui);
        }
        float ease = 1.0f - (1.0f - st->page_anim_t) * (1.0f - st->page_anim_t) * (1.0f - st->page_anim_t);
        float slide_y = (1.0f - ease) * 8.0f;

        aron_scroll_begin(ui, "gal_main_scroll", 0.0f, 0.0f);
        ARON_COL(ui, &(AronBoxCfg){
            .width = ARON_GROW(1.0f),
            .padding = (AronInsets){12.0f + slide_y, 14.0f, 12.0f, 14.0f},
            .gap = 10.0f
        }) {
            if (st->nav_page == 0) {
                aron__gallery_overview(ui, st);
            } else if (st->nav_page == 1) {
                aron__gallery_inputs(ui, st);
            } else {
                aron__gallery_lists(ui, st);
            }
        }
        aron_scroll_end(ui);
    }

    if (aron_modal_begin(ui, "gal_modal", "Standalone Binary Ready", &st->modal_open, 390.0f)) {
        aron_label(ui, "AronUI compiles cleanly into a single ~276 KB Win32/Direct2D executable with Mica/Acrylic translucency and zero external DLLs.",
                   ARON_FONT_BODY, (AronColor){0});
        ARON_ROW(ui, &(AronBoxCfg){.width = ARON_GROW(1.0f), .justify = ARON_JUSTIFY_END, .gap = 8.0f}) {
            if (aron_button(ui, "Close", &(AronBtnCfg){.kind = ARON_BTN_PRIMARY, .icon = ARON_ICON_CHECK})) {
                st->modal_open = false;
            }
        }
        aron_modal_end(ui);
    }

    aron_toast(ui, "gal_toast", st->toast_msg, ARON_TONE_OK, &st->toast_open);
}

#ifndef ARON_GALLERY_NO_MAIN
int main(void) {
    AronGalleryState st;
    aron_gallery_state_init(&st);

    AronAppConfig cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.title = "AronUI Gallery";
    cfg.width = 980;
    cfg.height = 700;
    cfg.min_width = 680;
    cfg.min_height = 500;
    cfg.backdrop = ARON_BACKDROP_MICA;
    cfg.theme = ARON_THEME_SYSTEM;
    cfg.custom_titlebar = true;
    cfg.render = aron_gallery_render;
    cfg.user_data = &st;
    return aron_run(&cfg);
}
#endif
