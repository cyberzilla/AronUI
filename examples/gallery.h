#ifndef ARONUI_EXAMPLES_GALLERY_H
#define ARONUI_EXAMPLES_GALLERY_H

#include "aronui/aronui.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct AronGalleryState {
    int nav_page;
    int last_nav_page;
    float page_anim_t;
    int overview_tab;
    int theme_choice;
    int style_choice;
    int backdrop_choice;
    int titlebar_choice;
    bool notify_enabled;
    bool auto_sync;
    int perf_profile;
    float progress_val;
    int spin_count;
    int accent_preset;
    bool modal_open;
    bool toast_open;
    char toast_msg[128];
    char name_buf[128];
    char password_buf[64];
    char notes_buf[512];
    char file_path[260];
} AronGalleryState;

void aron_gallery_state_init(AronGalleryState *st);
void aron_gallery_render(AronCtx *ui, void *user_data);

#ifdef __cplusplus
}
#endif

#endif /* ARONUI_EXAMPLES_GALLERY_H */
