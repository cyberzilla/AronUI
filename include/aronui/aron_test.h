#ifndef ARONUI_ARON_TEST_H
#define ARONUI_ARON_TEST_H

#include "aronui/aronui.h"

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct AronTester AronTester;

AronTester *aron_tester_create(int w, int h, uint32_t dpi, AronRenderFn render, void *user_data);
void aron_tester_destroy(AronTester *t);
void aron_tester_render(AronTester *t);

void aron_tester_mouse_move(AronTester *t, float x, float y);
void aron_tester_mouse_click(AronTester *t, float x, float y);
void aron_tester_mouse_down(AronTester *t, float x, float y);
void aron_tester_mouse_up(AronTester *t, float x, float y);
void aron_tester_mouse_wheel(AronTester *t, float x, float y, float delta);
void aron_tester_key(AronTester *t, AronKey key, uint32_t mods, bool down);
void aron_tester_text(AronTester *t, const char *utf8);
void aron_tester_step_ms(AronTester *t, float ms);
void aron_tester_set_dpi(AronTester *t, uint32_t dpi);

AronCtx *aron_tester_ctx(AronTester *t);
bool aron_tester_get_rect(AronTester *t, const char *id_label, AronRect *out_rect);
AronColor aron_tester_sample_pixel(AronTester *t, int px, int py);
bool aron_tester_save_png(AronTester *t, const char *path_utf8);

#ifdef __cplusplus
}
#endif

#endif /* ARONUI_ARON_TEST_H */
