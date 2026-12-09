#include "gallery.h"

#include <stdio.h>
#include <string.h>

void aron_gallery_state_init(AronGalleryState *st) {
    if (st == NULL) {
        return;
    }
    memset(st, 0, sizeof(*st));
    st->progress_val = 0.68f;
    st->spin_count = 4;
    st->perf_profile = 1;
    st->notify_enabled = true;
    (void)snprintf(st->name_buf, sizeof(st->name_buf), "AronUI Workspace");
    (void)snprintf(st->notes_buf, sizeof(st->notes_buf),
                   "Single binary UI toolkit.\nClean C11, Direct2D, DirectWrite.");
    (void)snprintf(st->toast_msg, sizeof(st->toast_msg), "Configuration applied cleanly.");
}

static void aron__gallery_vrow(AronCtx *ui, int row_idx, void *ud) {
    (void)ud;
    char buf[64];
    (void)snprintf(buf, sizeof(buf), "Stream Item #%04d", row_idx + 1);
    aron_label(ui, buf, ARON_FONT_BODY, (AronColor){0});
    aron_spacer_flex(ui, 1.0f);
    aron_badge(ui, (row_idx % 3 == 0) ? "Active" : "Idle",
               (row_idx % 3 == 0) ? ARON_TONE_OK : ARON_TONE_NEUTRAL);
}

static void aron__gallery_overview(AronCtx *ui, AronGalleryState *st) {
    const char *tabs[] = {"Summary", "Architecture"};
    (void)aron_tabs(ui, "ov_tabs", tabs, 2, &st->overview_tab);

    ARON_CARD(ui, "ov_hero", NULL) {
        ARON_ROW(ui, &(AronBoxCfg){.align = ARON_ALIGN_CENTER, .gap = 10.0f}) {
            aron_label(ui, "AronUI Native C11 Showcase", ARON_FONT_TITLE, (AronColor){0});
            aron_spacer_flex(ui, 1.0f);
            aron_badge(ui, "Win11 Mica/Acrylic", ARON_TONE_ACCENT);
            aron_badge(ui, "/MT Zero DLL", ARON_TONE_OK);
        }
        aron_status_banner(ui,
                           st->overview_tab == 0
                               ? "Zero external runtime DLLs required. Pure C11 ergonomic immediate API."
                               : "Strict Core / Platform / Backend layering enables clean OS ports.",
                           st->overview_tab == 0 ? ARON_TONE_ACCENT : ARON_TONE_OK);
        aron_divider(ui);

        aron_label(ui, "Theme & Backdrop Live Switcher", ARON_FONT_BODY_BOLD, (AronColor){0});
        ARON_ROW(ui, &(AronBoxCfg){.gap = 16.0f, .align = ARON_ALIGN_CENTER}) {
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

        const char *backdrops[] = {"Solid", "Mica", "Mica Alt", "Acrylic"};
        if (aron_combobox(ui, "bd_combo", backdrops, 4, &st->backdrop_choice, 220.0f)) {
            AronBackdropMode mode = ARON_BACKDROP_SOLID;
            if (st->backdrop_choice == 1) mode = ARON_BACKDROP_MICA;
            else if (st->backdrop_choice == 2) mode = ARON_BACKDROP_MICA_ALT;
            else if (st->backdrop_choice == 3) mode = ARON_BACKDROP_ACRYLIC;
            aron_set_backdrop(ui, mode);
        }
    }

    ARON_CARD(ui, "ov_prog", NULL) {
        aron_label(ui, "Render & Telemetry Progress", ARON_FONT_SUBTITLE, (AronColor){0});
        aron_progress_bar(ui, st->progress_val, false);
        aron_spacer(ui, 4.0f);
        aron_progress_bar(ui, 0.0f, true);
        ARON_ROW(ui, &(AronBoxCfg){.gap = 8.0f}) {
            if (aron_button(ui, "Open Confirm Modal", &(AronBtnCfg){.kind = ARON_BTN_PRIMARY})) {
                st->modal_open = true;
            }
            if (aron_button(ui, "Show Toast", &(AronBtnCfg){.kind = ARON_BTN_SECONDARY})) {
                (void)snprintf(st->toast_msg, sizeof(st->toast_msg), "AronUI event loop active.");
                st->toast_open = true;
            }
        }
    }
}

static void aron__gallery_inputs(AronCtx *ui, AronGalleryState *st) {
    ARON_CARD(ui, "in_actions", NULL) {
        aron_label(ui, "Buttons, Toggles & Sliders", ARON_FONT_SUBTITLE, (AronColor){0});
        ARON_ROW(ui, &(AronBoxCfg){.gap = 8.0f, .align = ARON_ALIGN_CENTER}) {
            if (aron_button(ui, "Primary Action", &(AronBtnCfg){.kind = ARON_BTN_PRIMARY})) {
                (void)snprintf(st->toast_msg, sizeof(st->toast_msg), "Primary action clicked.");
                st->toast_open = true;
            }
            (void)aron_button(ui, "Secondary", &(AronBtnCfg){.kind = ARON_BTN_SECONDARY});
            (void)aron_button(ui, "Danger", &(AronBtnCfg){.kind = ARON_BTN_DANGER_OUTLINE});
            (void)aron_button(ui, "Disabled", &(AronBtnCfg){.disabled = true});
            aron_tooltip(ui, "Disabled actions ignore all pointer & key input");
        }
        ARON_ROW(ui, &(AronBoxCfg){.gap = 18.0f, .align = ARON_ALIGN_CENTER}) {
            (void)aron_checkbox(ui, "Notifications", &st->notify_enabled);
            (void)aron_toggle_switch(ui, "Auto Sync", &st->auto_sync);
            (void)aron_number_spin(ui, "spin_workers", 1, 32, 1, &st->spin_count);
        }
        (void)aron_slider(ui, "prog_slider", 0.0f, 1.0f, &st->progress_val);
    }

    ARON_CARD(ui, "in_text", NULL) {
        aron_label(ui, "UTF-8 Text Editing & Clipboard", ARON_FONT_SUBTITLE, (AronColor){0});
        (void)aron_textbox(ui, "tb_name", st->name_buf, sizeof(st->name_buf),
                           &(AronTextBoxCfg){.placeholder = "Project name..."});
        (void)aron_textbox(ui, "tb_pass", st->password_buf, sizeof(st->password_buf),
                           &(AronTextBoxCfg){.placeholder = "Secret token...", .password = true});
        (void)aron_textbox(ui, "tb_notes", st->notes_buf, sizeof(st->notes_buf),
                           &(AronTextBoxCfg){.placeholder = "Multiline notes...", .multiline = true, .height = 84.0f});
        ARON_ROW(ui, &(AronBoxCfg){.gap = 8.0f}) {
            if (aron_button(ui, "Copy Name", &(AronBtnCfg){.kind = ARON_BTN_SUBTLE})) {
                (void)aron_clipboard_set(ui, st->name_buf);
                (void)snprintf(st->toast_msg, sizeof(st->toast_msg), "Copied name to clipboard.");
                st->toast_open = true;
            }
            if (aron_button(ui, "Browse File...", &(AronBtnCfg){.kind = ARON_BTN_SECONDARY})) {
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
        aron_label(ui, "Virtualized 10,000-Row List & Overlay Preset", ARON_FONT_SUBTITLE, (AronColor){0});
        const char *presets[] = {"Fluent Blue", "Emerald Green", "Amber Gold", "Crimson Red"};
        (void)aron_combobox(ui, "preset_combo", presets, 4, &st->accent_preset, 240.0f);
        aron_virtual_list(ui, "gal_vlist", 10000, 34.0f, 0.0f, 280.0f, aron__gallery_vrow, st);
    }
}

void aron_gallery_render(AronCtx *ui, void *user_data) {
    AronGalleryState *st = (AronGalleryState *)user_data;
    if (ui == NULL || st == NULL) {
        return;
    }

    st->theme_choice = (int)aron_get_theme_mode(ui);

    aron_titlebar_begin(ui, "AronUI", "v1.0 C11");
    aron_spacer_flex(ui, 1.0f);
    if (aron_button(ui, aron_get_theme(ui)->dark ? "Light Theme" : "Dark Theme",
                    &(AronBtnCfg){.kind = ARON_BTN_SECONDARY, .height = 26.0f})) {
        bool next_dark = !aron_get_theme(ui)->dark;
        st->theme_choice = next_dark ? 1 : 0;
        aron_set_theme_mode(ui, next_dark ? ARON_THEME_DARK : ARON_THEME_LIGHT);
    }
    aron_titlebar_end(ui);

    ARON_ROW(ui, &(AronBoxCfg){.width = ARON_GROW(1.0f), .height = ARON_GROW(1.0f)}) {
        aron_nav_begin(ui, "gal_nav", 210.0f);
        if (aron_nav_item(ui, "Overview", st->nav_page == 0)) st->nav_page = 0;
        if (aron_nav_item(ui, "Inputs", st->nav_page == 1)) st->nav_page = 1;
        if (aron_nav_item(ui, "Lists & Overlays", st->nav_page == 2)) st->nav_page = 2;
        aron_spacer_flex(ui, 1.0f);
        aron_divider(ui);
        aron_spacer(ui, 6.0f);
        aron_label(ui, "Pure C11 / Static /MT", ARON_FONT_CAPTION, (AronColor){0});
        aron_nav_end(ui);

        aron_scroll_begin(ui, "gal_main_scroll", 0.0f, 0.0f);
        ARON_COL(ui, &(AronBoxCfg){
            .width = ARON_GROW(1.0f),
            .padding = ARON_PAD(18.0f),
            .gap = 14.0f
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

    if (aron_modal_begin(ui, "gal_modal", "Standalone Binary Ready", &st->modal_open, 380.0f)) {
        aron_label(ui, "AronUI compiles cleanly into a single native Win32/D2D executable with zero external DLL dependencies.",
                   ARON_FONT_BODY, (AronColor){0});
        ARON_ROW(ui, &(AronBoxCfg){.width = ARON_GROW(1.0f), .justify = ARON_JUSTIFY_END, .gap = 8.0f}) {
            if (aron_button(ui, "Close", &(AronBtnCfg){.kind = ARON_BTN_PRIMARY})) {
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
    cfg.title = "AronUI Showcase Gallery";
    cfg.width = 960;
    cfg.height = 640;
    cfg.min_width = 640;
    cfg.min_height = 460;
    cfg.backdrop = ARON_BACKDROP_MICA;
    cfg.theme = ARON_THEME_SYSTEM;
    cfg.custom_titlebar = true;
    cfg.render = aron_gallery_render;
    cfg.user_data = &st;
    return aron_run(&cfg);
}
#endif
