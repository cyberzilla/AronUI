#include "aronui/aron_types.h"
#include "aronui/aron_theme.h"
#include "aronui/aron_layout.h"
#include "aronui/aronui.h"
#include "aronui/aron_widgets.h"
#include "aronui/aron_test.h"
#include "../examples/gallery.h"

#ifdef _WIN32
#include <direct.h>
#endif
#include "core/aron_internal.h"
#include "backend/win32/aron_dwrite_bridge.h"

#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TEST_CHECK(cond)                                                       \
    do {                                                                       \
        if (!(cond)) {                                                         \
            fprintf(stderr, "FAIL: %s (%s:%d)\n", #cond, __FILE__, __LINE__);  \
            exit(1);                                                           \
        }                                                                      \
    } while (0)

typedef struct {
    uint64_t a;
    uint32_t b;
} TestAligned16;

static void test_types_and_geometry(void) {
    AronColor c1 = aron_rgba(10, 20, 30, 40);
    TEST_CHECK(c1.r == 10 && c1.g == 20 && c1.b == 30 && c1.a == 40);

    AronColor c2 = aron_rgb(200, 100, 50);
    TEST_CHECK(c2.r == 200 && c2.g == 100 && c2.b == 50 && c2.a == 255);

    AronColor cl0 = aron_color_lerp(aron_rgba(0, 100, 200, 0), aron_rgba(100, 200, 100, 255), -0.5f);
    TEST_CHECK(cl0.r == 0 && cl0.g == 100 && cl0.b == 200 && cl0.a == 0);

    AronColor cl1 = aron_color_lerp(aron_rgba(0, 100, 200, 0), aron_rgba(100, 200, 100, 255), 1.5f);
    TEST_CHECK(cl1.r == 100 && cl1.g == 200 && cl1.b == 100 && cl1.a == 255);

    AronColor cl_mid = aron_color_lerp(aron_rgba(0, 0, 0, 0), aron_rgba(100, 200, 50, 254), 0.5f);
    TEST_CHECK(cl_mid.r == 50 && cl_mid.g == 100 && cl_mid.b == 25 && cl_mid.a == 127);

    AronColor cl_nan = aron_color_lerp(aron_rgba(12, 34, 56, 78), aron_rgba(200, 210, 220, 230), NAN);
    TEST_CHECK(cl_nan.r == 12 && cl_nan.g == 34 && cl_nan.b == 56 && cl_nan.a == 78);

    AronRect r = {10.0f, 20.0f, 100.0f, 50.0f};
    TEST_CHECK(aron_rect_contains(r, (AronVec2){10.0f, 20.0f}));
    TEST_CHECK(aron_rect_contains(r, (AronVec2){50.0f, 40.0f}));
    TEST_CHECK(!aron_rect_contains(r, (AronVec2){110.0f, 40.0f}));
    TEST_CHECK(!aron_rect_contains(r, (AronVec2){50.0f, 70.0f}));
    TEST_CHECK(!aron_rect_contains(r, (AronVec2){9.9f, 20.0f}));
    TEST_CHECK(!aron_rect_contains((AronRect){0.0f, 0.0f, 0.0f, 10.0f}, (AronVec2){0.0f, 5.0f}));

    AronRect r2 = {50.0f, 30.0f, 100.0f, 60.0f};
    AronRect inter = aron_rect_intersect(r, r2);
    TEST_CHECK(inter.x == 50.0f && inter.y == 30.0f && inter.w == 60.0f && inter.h == 40.0f);

    AronRect r3 = {200.0f, 200.0f, 10.0f, 10.0f};
    AronRect empty = aron_rect_intersect(r, r3);
    TEST_CHECK(empty.w == 0.0f && empty.h == 0.0f);

    AronRect r_nan = {NAN, 20.0f, 100.0f, 50.0f};
    AronRect empty_nan = aron_rect_intersect(r_nan, r2);
    TEST_CHECK(empty_nan.x == 0.0f && empty_nan.y == 0.0f && empty_nan.w == 0.0f && empty_nan.h == 0.0f);

    AronInsets ins = {1.0f, 2.0f, 3.0f, 4.0f};
    TEST_CHECK(ins.top == 1.0f && ins.right == 2.0f && ins.bottom == 3.0f && ins.left == 4.0f);

    AronImage *img_ptr = NULL;
    (void)img_ptr;

    AronCursor cur = ARON_CURSOR_IBEAM;
    TEST_CHECK(cur == ARON_CURSOR_IBEAM);
    TEST_CHECK(ARON_CURSOR_ARROW != ARON_CURSOR_HAND);
    TEST_CHECK(ARON_CURSOR_SIZE_WE != ARON_CURSOR_SIZE_NS);

    TEST_CHECK(ARON_KEY_NONE == 0);
    TEST_CHECK(ARON_KEY_TAB != ARON_KEY_ENTER);
    TEST_CHECK(ARON_KEY_ESCAPE != ARON_KEY_BACKSPACE);
    TEST_CHECK(ARON_KEY_DELETE != ARON_KEY_LEFT);
    TEST_CHECK(ARON_KEY_RIGHT != ARON_KEY_UP);
    TEST_CHECK(ARON_KEY_DOWN != ARON_KEY_HOME);
    TEST_CHECK(ARON_KEY_END != ARON_KEY_SPACE);
    TEST_CHECK(ARON_KEY_A != ARON_KEY_C && ARON_KEY_V != ARON_KEY_X);
    TEST_CHECK((ARON_MOD_SHIFT | ARON_MOD_CTRL | ARON_MOD_ALT) == 0x7);
}

static void test_arena_hash_and_utf8(void) {
    /* 1. Arena allocation, alignment, chunk growth, reset, strdup, destroy */
    AronArena arena;
    aron_arena_init(&arena, 64);

    TEST_CHECK(aron_arena_alloc(&arena, 0, 8) == NULL);
    TEST_CHECK(aron_arena_alloc(&arena, 16, 3) == NULL);

    void *p1 = aron_arena_alloc(&arena, 1, 1);
    TEST_CHECK(p1 != NULL);

    void *p16 = aron_arena_alloc(&arena, sizeof(TestAligned16), 16);
    TEST_CHECK(p16 != NULL);
    TEST_CHECK(((uintptr_t)p16 % 16u) == 0u);
    memset(p16, 0xAB, sizeof(TestAligned16));

    /* Force multiple chunk growths + an oversized allocation (> initial_cap) */
    for (int i = 0; i < 32; ++i) {
        void *p = aron_arena_alloc(&arena, 32, 8);
        TEST_CHECK(p != NULL);
        TEST_CHECK(((uintptr_t)p % 8u) == 0u);
    }
    void *big = aron_arena_alloc(&arena, 512, 32);
    TEST_CHECK(big != NULL);
    TEST_CHECK(((uintptr_t)big % 32u) == 0u);
    memset(big, 0xCD, 512);

    const char *src = "hello aronui";
    char *dup = aron_arena_strdup(&arena, src);
    TEST_CHECK(dup != NULL);
    TEST_CHECK(dup != src);
    TEST_CHECK(strcmp(dup, src) == 0);
    TEST_CHECK(aron_arena_strdup(&arena, NULL) == NULL);

    char *empty_dup = aron_arena_strdup(&arena, "");
    TEST_CHECK(empty_dup != NULL);
    TEST_CHECK(strcmp(empty_dup, "") == 0);

    /* Reset should reuse existing chunks without leaking across repeated cycles */
    for (int cycle = 0; cycle < 100; ++cycle) {
        aron_arena_reset(&arena);
        void *r1 = aron_arena_alloc(&arena, 48, 16);
        TEST_CHECK(r1 != NULL);
        TEST_CHECK(((uintptr_t)r1 % 16u) == 0u);
        char *rs = aron_arena_strdup(&arena, "frame-string");
        TEST_CHECK(rs != NULL && strcmp(rs, "frame-string") == 0);
    }

    aron_arena_destroy(&arena);
    /* Destroy on zeroed arena should be safe */
    aron_arena_destroy(&arena);

    /* Zero initial_cap should still work cleanly */
    AronArena zero_arena;
    aron_arena_init(&zero_arena, 0);
    char *zs = aron_arena_strdup(&zero_arena, "zero-cap");
    TEST_CHECK(zs != NULL && strcmp(zs, "zero-cap") == 0);
    aron_arena_destroy(&zero_arena);

    /* 2. Hashing determinism & collision separation */
    AronId h1a = aron_hash_cstr(0, "btn#1");
    AronId h1b = aron_hash_cstr(0, "btn#1");
    AronId h2 = aron_hash_cstr(0, "btn#2");
    TEST_CHECK(h1a != 0);
    TEST_CHECK(h1a == h1b);
    TEST_CHECK(h1a != h2);

    AronId scoped1 = aron_hash_cstr(h1a, "label");
    AronId scoped2 = aron_hash_cstr(h2, "label");
    TEST_CHECK(scoped1 != scoped2);

    const char raw1[3] = {'a', '\0', 'b'};
    const char raw2[3] = {'a', '\0', 'c'};
    TEST_CHECK(aron_hash_bytes(0, raw1, sizeof(raw1)) != aron_hash_bytes(0, raw2, sizeof(raw2)));
    TEST_CHECK(aron_hash_bytes(42, NULL, 0) == 42);
    TEST_CHECK(aron_hash_cstr(42, NULL) == 42);

    /* 3. UTF-8 stepping & capped insertion */
    const char *utf8 = "a" "\xC3\xA9" "\xF0\x9F\x9A\x80" "z"; /* "a" + "é" (2B) + "🚀" (4B) + "z" = 8 bytes */
    const size_t ulen = strlen(utf8);
    TEST_CHECK(ulen == 8);

    TEST_CHECK(aron_utf8_next(NULL, 5, 0) == 0);
    TEST_CHECK(aron_utf8_next(utf8, ulen, 0) == 1);
    TEST_CHECK(aron_utf8_next(utf8, ulen, 1) == 3);
    TEST_CHECK(aron_utf8_next(utf8, ulen, 3) == 7);
    TEST_CHECK(aron_utf8_next(utf8, ulen, 7) == 8);
    TEST_CHECK(aron_utf8_next(utf8, ulen, 8) == 8);

    TEST_CHECK(aron_utf8_prev(utf8, 8) == 7);
    TEST_CHECK(aron_utf8_prev(utf8, 7) == 3);
    TEST_CHECK(aron_utf8_prev(utf8, 3) == 1);
    TEST_CHECK(aron_utf8_prev(utf8, 1) == 0);
    TEST_CHECK(aron_utf8_prev(utf8, 0) == 0);

    /* Insert at middle */
    char buf[32] = "az";
    size_t caret = 1;
    TEST_CHECK(aron_utf8_insert_capped(buf, sizeof(buf), &caret, "\xC3\xA9\xF0\x9F\x9A\x80", 6));
    TEST_CHECK(caret == 7);
    TEST_CHECK(strcmp(buf, utf8) == 0);

    /* Capped insertion must never split a 4-byte emoji when buffer reaches cap - 1 */
    char small_buf[5] = "ab"; /* cap = 5 -> max 4 content bytes */
    size_t small_caret = 2;
    TEST_CHECK(!aron_utf8_insert_capped(small_buf, sizeof(small_buf), &small_caret, "\xF0\x9F\x9A\x80", 4));
    TEST_CHECK(small_caret == 2);
    TEST_CHECK(strcmp(small_buf, "ab") == 0);

    /* Fits 1-byte 'x' + refuses trailing 4-byte emoji without splitting */
    char part_buf[5] = "ab";
    size_t part_caret = 1; /* insert between 'a' and 'b' */
    TEST_CHECK(aron_utf8_insert_capped(part_buf, sizeof(part_buf), &part_caret, "x\xF0\x9F\x9A\x80", 5));
    TEST_CHECK(part_caret == 2);
    TEST_CHECK(strcmp(part_buf, "axb") == 0);

    /* Fits exact 2-byte "é" into remaining 2 bytes */
    char exact_buf[5] = "ab";
    size_t exact_caret = 2;
    TEST_CHECK(aron_utf8_insert_capped(exact_buf, sizeof(exact_buf), &exact_caret, "\xC3\xA9z", 3));
    TEST_CHECK(exact_caret == 4);
    TEST_CHECK(strcmp(exact_buf, "ab\xC3\xA9") == 0);

    /* Null, zero-cap, and non-NUL-terminated buffer edge cases */
    TEST_CHECK(!aron_utf8_insert_capped(NULL, 10, &exact_caret, "a", 1));
    char zero_buf[1] = "";
    size_t zcaret = 0;
    TEST_CHECK(!aron_utf8_insert_capped(zero_buf, 0, &zcaret, "a", 1));
    TEST_CHECK(!aron_utf8_insert_capped(zero_buf, 1, &zcaret, "a", 1));

    char unterminated[5] = {'a', 'b', 'c', 'd', 'e'};
    size_t ucaret = 10;
    TEST_CHECK(!aron_utf8_insert_capped(unterminated, sizeof(unterminated), &ucaret, "x", 1));
    TEST_CHECK(ucaret == 4);
    TEST_CHECK(unterminated[4] == '\0');
    TEST_CHECK(strcmp(unterminated, "abcd") == 0);
}

static void test_theme_anim_and_cmdlist(void) {
    /* 1. WinUI 3 Light/Dark theme presets */
    AronTheme light = aron_theme_preset(false);
    AronTheme dark = aron_theme_preset(true);

    TEST_CHECK(!light.dark && dark.dark);
    TEST_CHECK(light.canvas.r != dark.canvas.r || light.canvas.g != dark.canvas.g || light.canvas.b != dark.canvas.b);
    TEST_CHECK(light.text_primary.r != dark.text_primary.r);

    /* Valid contrast: dark text on light canvas, light text on dark canvas */
    TEST_CHECK(light.canvas.r > 200 && light.canvas.g > 200 && light.canvas.b > 200);
    TEST_CHECK(light.text_primary.r < 60 && light.text_primary.g < 60 && light.text_primary.b < 60);
    TEST_CHECK(dark.canvas.r < 60 && dark.canvas.g < 60 && dark.canvas.b < 60);
    TEST_CHECK(dark.text_primary.r > 200 && dark.text_primary.g > 200 && dark.text_primary.b > 200);

    /* Semantic & surface tokens populated */
    TEST_CHECK(light.accent.a == 255 && dark.accent.a == 255);
    TEST_CHECK(light.layer_card.a > 0 && dark.layer_card.a > 0);
    TEST_CHECK(light.ok_fg.g > light.ok_fg.r && light.err_fg.r > light.err_fg.g);
    TEST_CHECK(dark.ok_fg.g > dark.ok_fg.r && dark.err_fg.r > dark.err_fg.g);
    TEST_CHECK(light.neu_fg.a == 255 && dark.neu_fg.a == 255);

    /* Radii & font sizes */
    TEST_CHECK(light.radius_sm == 4.0f && light.radius_md == 6.0f && light.radius_lg == 10.0f && light.radius_pill == 9999.0f);
    TEST_CHECK(dark.radius_sm == 4.0f && dark.radius_md == 6.0f && dark.radius_lg == 10.0f && dark.radius_pill == 9999.0f);
    TEST_CHECK(light.font_sizes[ARON_FONT_CAPTION] == 12.0f);
    TEST_CHECK(light.font_sizes[ARON_FONT_BODY] == 14.0f);
    TEST_CHECK(light.font_sizes[ARON_FONT_BODY_BOLD] == 14.0f);
    TEST_CHECK(light.font_sizes[ARON_FONT_SUBTITLE] == 16.0f);
    TEST_CHECK(light.font_sizes[ARON_FONT_TITLE] == 20.0f);
    TEST_CHECK(light.font_sizes[ARON_FONT_MONO] == 13.0f);

    /* Theme mode & backdrop enums exist */
    TEST_CHECK(ARON_THEME_LIGHT != ARON_THEME_DARK && ARON_THEME_DARK != ARON_THEME_SYSTEM);
    TEST_CHECK(ARON_BACKDROP_SOLID != ARON_BACKDROP_MICA && ARON_BACKDROP_MICA_ALT != ARON_BACKDROP_ACRYLIC);

    /* 2. Animation engine */
    bool active = false;
    float v = aron_anim_step(0.0f, 1.0f, 18.0f, 0.016f, &active);
    TEST_CHECK(active == true);
    TEST_CHECK(v > 0.0f && v < 1.0f);

    float snapped = aron_anim_step(0.9995f, 1.0f, 18.0f, 0.016f, &active);
    TEST_CHECK(snapped == 1.0f);
    TEST_CHECK(active == false);

    float cur = 0.0f;
    for (int i = 0; i < 60; ++i) {
        cur = aron_anim_step(cur, 1.0f, 18.0f, 0.016f, &active);
    }
    TEST_CHECK(cur == 1.0f && active == false);

    /* NaN, negative dt, and NULL active_out guards */
    TEST_CHECK(aron_anim_step(0.4f, 1.0f, 18.0f, -0.016f, &active) == 0.4f && !active);
    TEST_CHECK(aron_anim_step(0.4f, 1.0f, 18.0f, NAN, &active) == 0.4f && !active);
    TEST_CHECK(aron_anim_step(NAN, 1.0f, 18.0f, 0.016f, &active) == 1.0f && !active);
    TEST_CHECK(aron_anim_step(0.4f, NAN, 18.0f, 0.016f, &active) == 0.4f && !active);
    float no_out = aron_anim_step(0.4f, 1.0f, 18.0f, 0.016f, NULL);
    TEST_CHECK(no_out > 0.4f && no_out < 1.0f);

    /* 3. Draw command list + cross-arena append */
    AronArena base_arena;
    AronArena overlay_arena;
    aron_arena_init(&base_arena, 256);
    aron_arena_init(&overlay_arena, 256);

    AronCmdList base_list;
    AronCmdList overlay_list;
    aron_cmdlist_init(&base_list, &base_arena);
    aron_cmdlist_init(&overlay_list, &overlay_arena);

    aron_cmd_push_rect(&base_list, &(AronCmdRect){
        .bounds = {0.0f, 0.0f, 200.0f, 100.0f},
        .radius = light.radius_md,
        .color = light.layer_card,
        .border_color = light.border_card,
        .border_width = 1.0f
    });
    aron_cmd_push_clip(&base_list, (AronRect){4.0f, 4.0f, 192.0f, 92.0f}, light.radius_sm);

    char stack_txt[32] = "Base Label";
    aron_cmd_push_text(&base_list, ARON_FONT_BODY, stack_txt,
                       (AronRect){10.0f, 10.0f, 120.0f, 24.0f},
                       light.text_primary, ARON_TEXT_ALIGN_LEFT, false);
    memset(stack_txt, 'X', sizeof(stack_txt) - 1u);
    aron_cmd_pop_clip(&base_list);

    aron_cmd_push_rect(&overlay_list, &(AronCmdRect){
        .bounds = {20.0f, 20.0f, 160.0f, 40.0f},
        .radii = {6.0f, 6.0f, 0.0f, 0.0f},
        .color = light.popup,
        .color2 = light.layer_subtle,
        .has_gradient = true
    });
    aron_cmd_push_text(&overlay_list, ARON_FONT_TITLE, "Overlay Menu",
                       (AronRect){24.0f, 24.0f, 150.0f, 30.0f},
                       light.text_primary, ARON_TEXT_ALIGN_CENTER, true);

    TEST_CHECK(aron_cmdlist_append(&base_list, &overlay_list));
    aron_arena_destroy(&overlay_arena);

    TEST_CHECK(base_list.count == 6u);
    TEST_CHECK(base_list.items[0].type == ARON_CMD_RECT);
    TEST_CHECK(base_list.items[0].data.rect.radii[0] == 6.0f && base_list.items[0].data.rect.radii[3] == 6.0f);
    TEST_CHECK(base_list.items[1].type == ARON_CMD_CLIP_PUSH);
    TEST_CHECK(base_list.items[2].type == ARON_CMD_TEXT);
    TEST_CHECK(strcmp(base_list.items[2].data.text.utf8, "Base Label") == 0);
    TEST_CHECK(base_list.items[3].type == ARON_CMD_CLIP_POP);
    TEST_CHECK(base_list.items[4].type == ARON_CMD_RECT);
    TEST_CHECK(base_list.items[4].data.rect.has_gradient);
    TEST_CHECK(base_list.items[4].data.rect.radii[0] == 6.0f && base_list.items[4].data.rect.radii[2] == 0.0f);
    TEST_CHECK(base_list.items[5].type == ARON_CMD_TEXT);
    TEST_CHECK(strcmp(base_list.items[5].data.text.utf8, "Overlay Menu") == 0);

    /* Reserved command tags & image command compile cleanly */
    aron_cmd_push_image(&base_list, NULL, (AronRect){0.0f, 0.0f, 32.0f, 32.0f}, 4.0f);
    TEST_CHECK(base_list.count == 7u);
    TEST_CHECK(base_list.items[6].type == ARON_CMD_IMAGE);
    TEST_CHECK(base_list.items[6].data.image.radius == 4.0f);
    TEST_CHECK(ARON_CMD_BLUR_REGION_RESERVED != ARON_CMD_CUSTOM_PASS_RESERVED);

    /* Growth past initial 64-command capacity & clear/reuse */
    for (int i = 0; i < 100; ++i) {
        aron_cmd_push_rect(&base_list, &(AronCmdRect){
            .bounds = {(float)i, 0.0f, 10.0f, 10.0f},
            .radius = -1.0f,
            .color = dark.accent
        });
    }
    TEST_CHECK(base_list.count == 107u);
    TEST_CHECK(base_list.items[106].data.rect.bounds.x == 99.0f);
    TEST_CHECK(base_list.items[106].data.rect.radii[0] == 0.0f);

    aron_cmdlist_clear(&base_list);
    TEST_CHECK(base_list.count == 0u);
    aron_cmd_push_text(&base_list, ARON_FONT_MONO, NULL,
                       (AronRect){0.0f, 0.0f, 50.0f, 20.0f},
                       dark.text_primary, ARON_TEXT_ALIGN_RIGHT, false);
    TEST_CHECK(base_list.count == 1u);
    TEST_CHECK(strcmp(base_list.items[0].data.text.utf8, "") == 0);

    /* Vtable contracts compile cleanly without Windows headers */
    AronBackendOps be_ops = {0};
    AronPlatformOps pl_ops = {0};
    AronMeasureTextFn mfn = NULL;
    (void)be_ops;
    (void)pl_ops;
    (void)mfn;

    aron_arena_destroy(&base_arena);
}

static AronVec2 test_mock_measure_text(void *ctx, AronFontRole role, const char *utf8,
                                       float max_w, bool wrap) {
    (void)ctx;
    (void)role;
    if (utf8 == NULL || utf8[0] == '\0') {
        return (AronVec2){0.0f, 20.0f};
    }
    const float char_w = 10.0f;
    const float line_h = 20.0f;
    float total_w = (float)strlen(utf8) * char_w;
    if (!wrap || !(max_w > 0.0f) || total_w <= max_w) {
        return (AronVec2){total_w, line_h};
    }
    int chars_per_line = (int)(max_w / char_w);
    if (chars_per_line < 1) {
        chars_per_line = 1;
    }
    size_t len = strlen(utf8);
    size_t lines = (len + (size_t)chars_per_line - 1u) / (size_t)chars_per_line;
    return (AronVec2){(float)chars_per_line * char_w, (float)lines * line_h};
}

static bool test_near_f(float a, float b, float eps) {
    return fabsf(a - b) <= eps;
}

static void test_state_gc_and_flexbox_layout(void) {
    /* 1. Retained state store + GC + tombstone/resize resilience */
    AronStateStore store;
    aron_state_store_init(&store, 0);

    AronId id_a = aron_hash_cstr(0, "btn_a");
    AronId id_b = aron_hash_cstr(0, "btn_b");
    AronId id_zero = 0u;

    bool is_new = false;
    AronWidgetState *sa = aron_state_get(&store, id_a, 1u, &is_new);
    TEST_CHECK(sa != NULL && is_new == true);
    TEST_CHECK(sa->id == id_a && sa->last_frame == 1u);
    sa->hover_t = 0.65f;
    sa->prev_bounds = (AronRect){10.0f, 20.0f, 100.0f, 32.0f};

    AronWidgetState *sb = aron_state_get(&store, id_b, 1u, &is_new);
    TEST_CHECK(sb != NULL && is_new == true);
    sb->hover_t = 0.25f;

    AronWidgetState *sz = aron_state_get(&store, id_zero, 1u, &is_new);
    TEST_CHECK(sz != NULL && is_new == true);
    sz->val_t = 0.5f;

    /* Frame 2: id_a seen again, retains hover_t & prev_bounds; id_b unseen */
    AronWidgetState *sa2 = aron_state_get(&store, id_a, 2u, &is_new);
    TEST_CHECK(sa2 != NULL && is_new == false);
    TEST_CHECK(sa2->last_frame == 2u);
    TEST_CHECK(test_near_f(sa2->hover_t, 0.65f, 1e-5f));
    TEST_CHECK(sa2->prev_bounds.x == 10.0f && sa2->prev_bounds.w == 100.0f);

    /* aron_state_find does not mutate last_frame */
    AronWidgetState *sb_find = aron_state_find(&store, id_b);
    TEST_CHECK(sb_find != NULL && sb_find->last_frame == 1u);
    TEST_CHECK(aron_state_find(&store, aron_hash_cstr(0, "missing")) == NULL);

    /* Frame 4 (max_age = 2): id_b (last=1, age=3 > 2) pruned; id_a (last=2, age=2 <= 2) kept */
    aron_state_gc(&store, 4u, 2u);
    TEST_CHECK(aron_state_find(&store, id_b) == NULL);
    TEST_CHECK(aron_state_find(&store, id_zero) == NULL);
    TEST_CHECK(aron_state_find(&store, id_a) != NULL);

    /* Frame 5 (max_age = 2): id_a (last=2, age=3 > 2) is now pruned */
    aron_state_gc(&store, 5u, 2u);
    TEST_CHECK(aron_state_find(&store, id_a) == NULL);

    /* Tombstone churn + rehash stress test across 10 cycles */
    AronId survivor_id = aron_hash_cstr(0, "survivor");
    for (uint64_t cycle = 10u; cycle < 20u; ++cycle) {
        AronWidgetState *surv = aron_state_get(&store, survivor_id, cycle * 5u, &is_new);
        TEST_CHECK(surv != NULL);
        if (cycle == 10u) {
            TEST_CHECK(is_new == true);
            surv->focus_t = 0.9f;
        } else {
            TEST_CHECK(is_new == false);
            TEST_CHECK(test_near_f(surv->focus_t, 0.9f, 1e-5f));
        }
        for (int k = 0; k < 40; ++k) {
            char key[32];
            snprintf(key, sizeof(key), "ephemeral_%llu_%d", (unsigned long long)cycle, k);
            AronWidgetState *tmp = aron_state_get(&store, aron_hash_cstr(0, key), cycle * 5u, NULL);
            TEST_CHECK(tmp != NULL);
            tmp->press_t = 1.0f;
        }
        TEST_CHECK(aron_state_get(&store, survivor_id, cycle * 5u + 2u, &is_new) != NULL && is_new == false);
        aron_state_gc(&store, cycle * 5u + 3u, 2u);
        TEST_CHECK(aron_state_find(&store, survivor_id) != NULL);
    }
    aron_state_gc(&store, 1000u, 2u);
    TEST_CHECK(aron_state_find(&store, survivor_id) == NULL);
    TEST_CHECK(store.count == 0u);
    aron_state_store_destroy(&store);
    aron_state_store_destroy(&store);

    /* 2. Flexbox row: FIXED(400), padding=PAD(10), gap=10, FIXED(80) + GROW(1) + GROW(2) */
    AronArena arena;
    aron_arena_init(&arena, 4096);

    {
        AronLayoutTree tree;
        aron_layout_tree_init(&tree, &arena);

        AronId row_id = aron_hash_cstr(0, "row_root");
        AronId c1_id = aron_hash_cstr(0, "c1");
        AronId c2_id = aron_hash_cstr(0, "c2");
        AronId c3_id = aron_hash_cstr(0, "c3");

        aron_layout_begin_node(&tree, row_id, &(AronBoxCfg){
            .id = "row_root",
            .dir = ARON_DIR_ROW,
            .width = ARON_FIXED(400.0f),
            .height = ARON_FIXED(60.0f),
            .padding = ARON_PAD(10.0f),
            .gap = 10.0f,
            .align = ARON_ALIGN_STRETCH
        });
        aron_layout_begin_node(&tree, c1_id, &(AronBoxCfg){
            .width = ARON_FIXED(80.0f),
            .height = ARON_FIXED(30.0f)
        });
        aron_layout_end_node(&tree);
        aron_layout_begin_node(&tree, c2_id, &(AronBoxCfg){
            .width = ARON_GROW(1.0f),
            .height = ARON_FIT()
        });
        aron_layout_end_node(&tree);
        aron_layout_begin_node(&tree, c3_id, &(AronBoxCfg){
            .width = ARON_GROW(2.0f),
            .height = ARON_PCT(0.5f)
        });
        aron_layout_end_node(&tree);
        aron_layout_end_node(&tree);

        aron_layout_solve(&tree, 800.0f, 600.0f, test_mock_measure_text, NULL);

        AronRect r_row = {0}, r1 = {0}, r2 = {0}, r3 = {0};
        TEST_CHECK(aron_layout_get_rect(&tree, row_id, &r_row));
        TEST_CHECK(aron_layout_get_rect(&tree, c1_id, &r1));
        TEST_CHECK(aron_layout_get_rect(&tree, c2_id, &r2));
        TEST_CHECK(aron_layout_get_rect(&tree, c3_id, &r3));

        TEST_CHECK(test_near_f(r_row.w, 400.0f, 0.01f) && test_near_f(r_row.h, 60.0f, 0.01f));
        TEST_CHECK(test_near_f(r1.x, 10.0f, 0.1f) && test_near_f(r1.w, 80.0f, 0.1f));
        TEST_CHECK(test_near_f(r2.x, 100.0f, 0.1f) && test_near_f(r2.w, 93.333f, 0.1f));
        TEST_CHECK(test_near_f(r3.x, 203.333f, 0.1f) && test_near_f(r3.w, 186.667f, 0.1f));
        TEST_CHECK(test_near_f(r1.h, 30.0f, 0.1f));
        TEST_CHECK(test_near_f(r2.h, 40.0f, 0.1f)); /* STRETCH fills inner_h = 40 */
        TEST_CHECK(test_near_f(r3.h, 20.0f, 0.1f)); /* 50% of 40 = 20 */
    }

    /* 3. Column with FIT height + wrapped text + min/max clamping + scroll_y + content_height */
    {
        aron_arena_reset(&arena);
        AronLayoutTree tree;
        aron_layout_tree_init(&tree, &arena);

        AronId col_id = aron_hash_cstr(0, "fit_col");
        AronId txt_id = aron_hash_cstr(0, "wrap_txt");
        AronId box2_id = aron_hash_cstr(0, "box2");

        /* width=220, padding=PAD(10) -> inner_w=200.
           Text len = 35 chars -> 350px unwrapped -> wraps to 2 lines at 200px = 40px height! */
        const char *msg = "12345678901234567890123456789012345";
        AronLayoutNode *col = aron_layout_begin_node(&tree, col_id, &(AronBoxCfg){
            .id = "fit_col",
            .dir = ARON_DIR_COL,
            .width = ARON_FIXED(220.0f),
            .height = ARON_FIT(),
            .padding = ARON_PAD(10.0f),
            .gap = 8.0f
        });
        TEST_CHECK(col != NULL);
        aron_layout_add_text_node(&tree, txt_id, ARON_FONT_BODY, msg,
                                  aron_rgb(0, 0, 0), ARON_TEXT_ALIGN_LEFT, true, NULL);
        aron_layout_begin_node(&tree, box2_id, &(AronBoxCfg){
            .width = ARON_GROW(1.0f),
            .height = (AronSize){ARON_SIZE_FIT, 0.0f, 25.0f, 50.0f}
        });
        aron_layout_end_node(&tree);
        aron_layout_end_node(&tree);

        aron_layout_solve(&tree, 800.0f, 600.0f, test_mock_measure_text, NULL);

        AronRect rt = {0}, rb2 = {0};
        TEST_CHECK(aron_layout_get_rect(&tree, txt_id, &rt));
        TEST_CHECK(aron_layout_get_rect(&tree, box2_id, &rb2));

        TEST_CHECK(test_near_f(rt.w, 200.0f, 0.1f));
        TEST_CHECK(test_near_f(rt.h, 40.0f, 0.1f));
        TEST_CHECK(test_near_f(rb2.h, 25.0f, 0.1f)); /* clamped up to min=25 */
        /* Total FIT height = 10 + 40 + 8 + 25 + 10 = 93 */
        TEST_CHECK(test_near_f(col->bounds.h, 93.0f, 0.1f));
        TEST_CHECK(test_near_f(col->content_height, 93.0f, 0.1f));

        /* Clamped max FIT height + scroll_y shifting */
        aron_arena_reset(&arena);
        AronLayoutTree stree;
        aron_layout_tree_init(&stree, &arena);

        AronId scol_id = aron_hash_cstr(0, "scroll_col");
        AronId sc1_id = aron_hash_cstr(0, "sc1");
        AronId sc2_id = aron_hash_cstr(0, "sc2");
        AronLayoutNode *scol = aron_layout_begin_node(&stree, scol_id, &(AronBoxCfg){
            .dir = ARON_DIR_COL,
            .width = ARON_FIXED(220.0f),
            .height = (AronSize){ARON_SIZE_FIT, 0.0f, 0.0f, 100.0f},
            .padding = ARON_PAD(10.0f),
            .gap = 10.0f,
            .clip = true,
            .scroll_y = true
        });
        scol->scroll_y = 35.0f;
        aron_layout_begin_node(&stree, sc1_id, &(AronBoxCfg){
            .width = ARON_GROW(1.0f),
            .height = ARON_FIXED(70.0f)
        });
        aron_layout_end_node(&stree);
        aron_layout_begin_node(&stree, sc2_id, &(AronBoxCfg){
            .width = ARON_GROW(1.0f),
            .height = ARON_FIXED(80.0f)
        });
        aron_layout_end_node(&stree);
        aron_layout_end_node(&stree);

        aron_layout_solve(&stree, 800.0f, 600.0f, test_mock_measure_text, NULL);
        AronRect rsc1 = {0}, rsc2 = {0};
        TEST_CHECK(aron_layout_get_rect(&stree, sc1_id, &rsc1));
        TEST_CHECK(aron_layout_get_rect(&stree, sc2_id, &rsc2));
        /* content_height = 10 + 70 + 10 + 80 + 10 = 180; clamped bounds.h = 100 */
        TEST_CHECK(test_near_f(scol->bounds.h, 100.0f, 0.1f));
        TEST_CHECK(test_near_f(scol->content_height, 180.0f, 0.1f));
        TEST_CHECK(test_near_f(rsc1.y, 10.0f - 35.0f, 0.1f));
        TEST_CHECK(test_near_f(rsc2.y, 90.0f - 35.0f, 0.1f));
    }

    /* 4. Edge cases: GROW water-filling with max, GROW sum==0, PERCENT, 0-size, justify/align, solve_at */
    {
        aron_arena_reset(&arena);
        AronLayoutTree etree;
        aron_layout_tree_init(&etree, &arena);

        AronId root_id = aron_hash_cstr(0, "edge_root");
        AronId g_max = aron_hash_cstr(0, "g_max");
        AronId g_rem = aron_hash_cstr(0, "g_rem");
        AronId g_zero = aron_hash_cstr(0, "g_zero");
        AronId p_clamp = aron_hash_cstr(0, "p_clamp");

        aron_layout_begin_node(&etree, root_id, &(AronBoxCfg){
            .dir = ARON_DIR_ROW,
            .width = ARON_FIXED(300.0f),
            .height = ARON_FIXED(100.0f),
            .justify = ARON_JUSTIFY_SPACE_BETWEEN,
            .align = ARON_ALIGN_CENTER
        });
        aron_layout_begin_node(&etree, g_max, &(AronBoxCfg){
            .width = (AronSize){ARON_SIZE_GROW, 1.0f, 0.0f, 50.0f},
            .height = ARON_FIXED(20.0f)
        });
        aron_layout_end_node(&etree);
        aron_layout_begin_node(&etree, g_rem, &(AronBoxCfg){
            .width = ARON_GROW(1.0f),
            .height = ARON_FIXED(40.0f)
        });
        aron_layout_end_node(&etree);
        aron_layout_begin_node(&etree, g_zero, &(AronBoxCfg){
            .width = ARON_GROW(0.0f),
            .height = ARON_FIXED(20.0f)
        });
        aron_layout_end_node(&etree);
        aron_layout_begin_node(&etree, p_clamp, &(AronBoxCfg){
            .width = ARON_PCT(0.2f), /* 60 */
            .height = ARON_PCT(1.5f) /* clamped to 100% = 100 */
        });
        aron_layout_end_node(&etree);
        aron_layout_end_node(&etree);

        aron_layout_solve_at(&etree, 25.0f, 40.0f, 800.0f, 600.0f, NULL, NULL);

        AronRect rgm = {0}, rgr = {0}, rgz = {0}, rpc = {0};
        TEST_CHECK(aron_layout_get_rect(&etree, g_max, &rgm));
        TEST_CHECK(aron_layout_get_rect(&etree, g_rem, &rgr));
        TEST_CHECK(aron_layout_get_rect(&etree, g_zero, &rgz));
        TEST_CHECK(aron_layout_get_rect(&etree, p_clamp, &rpc));

        /* Remaining for GROW = 300 - 60 (pct) = 240 -> g_max caps at 50, g_rem gets 190 */
        TEST_CHECK(test_near_f(rgm.x, 25.0f, 0.1f) && test_near_f(rgm.w, 50.0f, 0.1f));
        TEST_CHECK(test_near_f(rgm.y, 40.0f + 40.0f, 0.1f));
        TEST_CHECK(test_near_f(rgr.w, 190.0f, 0.1f));
        TEST_CHECK(test_near_f(rgz.w, 0.0f, 0.1f));
        TEST_CHECK(test_near_f(rpc.w, 60.0f, 0.1f) && test_near_f(rpc.h, 100.0f, 0.1f));

        /* GROW sum == 0 + zero-size container + NaN resilience */
        aron_arena_reset(&arena);
        AronLayoutTree ztree;
        aron_layout_tree_init(&ztree, &arena);
        AronId zroot_id = aron_hash_cstr(0, "zroot");
        AronId zc1_id = aron_hash_cstr(0, "zc1");
        AronId zc2_id = aron_hash_cstr(0, "zc2");
        aron_layout_begin_node(&ztree, zroot_id, &(AronBoxCfg){
            .dir = ARON_DIR_ROW,
            .width = ARON_FIXED(0.0f),
            .height = ARON_FIXED(0.0f),
            .padding = ARON_PAD(12.0f),
            .gap = 8.0f
        });
        aron_layout_begin_node(&ztree, zc1_id, &(AronBoxCfg){
            .width = ARON_GROW(0.0f),
            .height = ARON_GROW(NAN)
        });
        aron_layout_end_node(&ztree);
        aron_layout_begin_node(&ztree, zc2_id, &(AronBoxCfg){
            .width = ARON_GROW(-2.0f),
            .height = ARON_PCT(NAN)
        });
        aron_layout_end_node(&ztree);
        aron_layout_end_node(&ztree);

        aron_layout_solve(&ztree, 0.0f, 0.0f, test_mock_measure_text, NULL);
        AronRect rzr = {0}, rzc1 = {0}, rzc2 = {0};
        TEST_CHECK(aron_layout_get_rect(&ztree, zroot_id, &rzr));
        TEST_CHECK(aron_layout_get_rect(&ztree, zc1_id, &rzc1));
        TEST_CHECK(aron_layout_get_rect(&ztree, zc2_id, &rzc2));
        TEST_CHECK(rzr.w == 0.0f && rzr.h == 0.0f);
        TEST_CHECK(rzc1.w == 0.0f && rzc1.h == 0.0f);
        TEST_CHECK(rzc2.w == 0.0f && rzc2.h == 0.0f);
    }

    /* 5. Text FIXED height + padded text wrapping + +INF/min>max clamping + state store + deferred overlay root */
    {
        aron_arena_reset(&arena);
        AronLayoutTree ttree;
        aron_layout_tree_init(&ttree, &arena);

        AronId trow_id = aron_hash_cstr(0, "trow");
        AronId t1_id = aron_hash_cstr(0, "t1");
        AronId t2_id = aron_hash_cstr(0, "t2");
        AronId tinf_id = aron_hash_cstr(0, "tinf");

        AronLayoutNode *trow = aron_layout_begin_node(&ttree, trow_id, &(AronBoxCfg){
            .dir = ARON_DIR_ROW,
            .width = ARON_FIXED(300.0f),
            .height = ARON_FIT(),
            .padding = ARON_PAD(5.0f),
            .gap = 10.0f
        });
        /* "Hi" = 20x20 unwrapped; + PAD_XY(8,4) -> fit_w = 36, FIXED height = 48 */
        aron_layout_add_text_node(&ttree, t1_id, ARON_FONT_BODY, "Hi",
                                  aron_rgb(0, 0, 0), ARON_TEXT_ALIGN_LEFT, false, &(AronBoxCfg){
            .width = ARON_FIT(),
            .height = ARON_FIXED(48.0f),
            .padding = ARON_PAD_XY(8.0f, 4.0f)
        });
        /* Remaining width = 300 - 10 - 10 - 36 - 40(tinf) - 10(gap) = 194 -> inner = 194 - 20 = 174
           30 chars = 300px -> at 174px = 17 chars/line -> 2 lines = 40px + 10 pad_y = 50px */
        aron_layout_add_text_node(&ttree, t2_id, ARON_FONT_BODY, "123456789012345678901234567890",
                                  aron_rgb(0, 0, 0), ARON_TEXT_ALIGN_LEFT, true, &(AronBoxCfg){
            .width = ARON_GROW(1.0f),
            .padding = ARON_PAD_XY(10.0f, 5.0f)
        });
        /* +INFINITY clamps to max=40; min>max clamps to min=30 */
        aron_layout_begin_node(&ttree, tinf_id, &(AronBoxCfg){
            .width = (AronSize){ARON_SIZE_FIXED, INFINITY, 10.0f, 40.0f},
            .height = (AronSize){ARON_SIZE_FIXED, 10.0f, 30.0f, 15.0f}
        });
        aron_layout_end_node(&ttree);
        aron_layout_end_node(&ttree);

        aron_layout_solve(&ttree, 800.0f, 600.0f, test_mock_measure_text, NULL);

        AronRect rt1 = {0}, rt2 = {0}, rinf = {0};
        TEST_CHECK(aron_layout_get_rect(&ttree, t1_id, &rt1));
        TEST_CHECK(aron_layout_get_rect(&ttree, t2_id, &rt2));
        TEST_CHECK(aron_layout_get_rect(&ttree, tinf_id, &rinf));
        TEST_CHECK(test_near_f(rt1.w, 36.0f, 0.1f) && test_near_f(rt1.h, 48.0f, 0.1f));
        TEST_CHECK(test_near_f(rt2.w, 194.0f, 0.1f) && test_near_f(rt2.h, 50.0f, 0.1f));
        TEST_CHECK(test_near_f(rinf.w, 40.0f, 0.1f) && test_near_f(rinf.h, 30.0f, 0.1f));
        TEST_CHECK(test_near_f(trow->bounds.h, 60.0f, 0.1f)); /* 5 + 50 + 5 */

        /* Also verify FIXED height on text node drives FIT row height when taller than wrapped text */
        aron_arena_reset(&arena);
        AronLayoutTree trow2_tree;
        aron_layout_tree_init(&trow2_tree, &arena);
        AronLayoutNode *trow2 = aron_layout_begin_node(&trow2_tree, aron_hash_cstr(0, "trow2"), &(AronBoxCfg){
            .dir = ARON_DIR_ROW,
            .width = ARON_FIXED(200.0f),
            .height = ARON_FIT(),
            .padding = ARON_PAD(5.0f)
        });
        aron_layout_add_text_node(&trow2_tree, aron_hash_cstr(0, "short"), ARON_FONT_BODY, "A",
                                  aron_rgb(0, 0, 0), ARON_TEXT_ALIGN_LEFT, false, &(AronBoxCfg){
            .width = ARON_FIT(),
            .height = ARON_FIXED(48.0f)
        });
        aron_layout_end_node(&trow2_tree);
        aron_layout_solve(&trow2_tree, 800.0f, 600.0f, test_mock_measure_text, NULL);
        TEST_CHECK(test_near_f(trow2->bounds.h, 58.0f, 0.1f));

        /* State store integration + string-ID auto-hash + deferred overlay root */
        aron_arena_reset(&arena);
        AronStateStore lstore;
        aron_state_store_init(&lstore, 16u);
        AronId ov_id = aron_hash_cstr(0, "ov_scroll");
        AronWidgetState *ov_st = aron_state_get(&lstore, ov_id, 1u, &is_new);
        TEST_CHECK(ov_st != NULL && is_new == true);
        ov_st->scroll_y = 20.0f;

        AronLayoutTree base_tree;
        aron_layout_tree_init(&base_tree, &arena);
        aron_layout_tree_set_state_store(&base_tree, &lstore);
        aron_layout_begin_node(&base_tree, 0u, &(AronBoxCfg){
            .id = "base_root",
            .dir = ARON_DIR_COL,
            .width = ARON_FIXED(400.0f),
            .height = ARON_FIXED(300.0f),
            .padding = ARON_PAD_XY(40.0f, 50.0f)
        });
        aron_layout_begin_node(&base_tree, 0u, &(AronBoxCfg){
            .id = "anchor_btn",
            .width = ARON_FIXED(120.0f),
            .height = ARON_FIXED(32.0f)
        });
        aron_layout_end_node(&base_tree);
        aron_layout_end_node(&base_tree);

        AronLayoutTree ov_tree;
        aron_layout_tree_init(&ov_tree, &arena);
        aron_layout_tree_set_state_store(&ov_tree, &lstore);
        AronLayoutNode *ov_root = aron_layout_begin_node(&ov_tree, 0u, &(AronBoxCfg){
            .id = "ov_scroll",
            .dir = ARON_DIR_COL,
            .width = ARON_FIXED(160.0f),
            .height = (AronSize){ARON_SIZE_FIT, 0.0f, 0.0f, 90.0f},
            .clip = true,
            .scroll_y = true
        });
        for (int i = 0; i < 3; ++i) {
            char opt_name[16];
            snprintf(opt_name, sizeof(opt_name), "opt_%d", i);
            aron_layout_begin_node(&ov_tree, 0u, &(AronBoxCfg){
                .id = opt_name,
                .width = ARON_GROW(1.0f),
                .height = ARON_FIXED(40.0f)
            });
            aron_layout_end_node(&ov_tree);
        }
        aron_layout_end_node(&ov_tree);

        /* Solve base first, then solve deferred overlay root anchored below anchor_btn */
        aron_layout_solve(&base_tree, 800.0f, 600.0f, test_mock_measure_text, NULL);
        AronLayoutNode *anchor = aron_layout_find_node_by_str(&base_tree, "anchor_btn");
        TEST_CHECK(anchor != NULL);
        TEST_CHECK(test_near_f(anchor->bounds.x, 40.0f, 0.1f) && test_near_f(anchor->bounds.y, 50.0f, 0.1f));

        aron_layout_solve_at(&ov_tree, anchor->bounds.x, anchor->bounds.y + anchor->bounds.h + 4.0f,
                             800.0f, 600.0f, test_mock_measure_text, NULL);

        AronLayoutNode *opt0 = aron_layout_find_node_by_str(&ov_tree, "opt_0");
        AronLayoutNode *opt2 = aron_layout_find_node_by_str(&ov_tree, "opt_2");
        TEST_CHECK(ov_root != NULL && opt0 != NULL && opt2 != NULL);
        TEST_CHECK(ov_root->cfg.clip == true && ov_root->cfg.scroll_y == true);
        TEST_CHECK(test_near_f(ov_root->bounds.x, 40.0f, 0.1f) && test_near_f(ov_root->bounds.y, 86.0f, 0.1f));
        TEST_CHECK(test_near_f(ov_root->bounds.w, 160.0f, 0.1f) && test_near_f(ov_root->bounds.h, 90.0f, 0.1f));
        TEST_CHECK(test_near_f(ov_root->content_height, 120.0f, 0.1f));
        TEST_CHECK(test_near_f(opt0->bounds.y, 86.0f - 20.0f, 0.1f));
        TEST_CHECK(test_near_f(opt2->bounds.y, 166.0f - 20.0f, 0.1f));

        AronWidgetState *ov_st_after = aron_state_find(&lstore, ov_id);
        TEST_CHECK(ov_st_after != NULL);
        TEST_CHECK(test_near_f(ov_st_after->prev_bounds.x, 40.0f, 0.1f));
        TEST_CHECK(test_near_f(ov_st_after->prev_bounds.y, 86.0f, 0.1f));
        TEST_CHECK(test_near_f(ov_st_after->prev_bounds.h, 90.0f, 0.1f));
        TEST_CHECK(test_near_f(ov_st_after->prev_content.y, 120.0f, 0.1f));

        aron_state_store_destroy(&lstore);
    }

    aron_arena_destroy(&arena);
}

static void test_win32_nchittest_and_system_theme_fallback(void) {
    /* Win32 standard HT* values verified by static_assert inside aron_platform_win32.c */
    enum {
        TEST_HTCLIENT = 1,
        TEST_HTCAPTION = 2,
        TEST_HTMINBUTTON = 8,
        TEST_HTMAXBUTTON = 9,
        TEST_HTLEFT = 10,
        TEST_HTRIGHT = 11,
        TEST_HTTOP = 12,
        TEST_HTTOPLEFT = 13,
        TEST_HTTOPRIGHT = 14,
        TEST_HTBOTTOM = 15,
        TEST_HTBOTTOMLEFT = 16,
        TEST_HTBOTTOMRIGHT = 17,
        TEST_HTCLOSE = 20
    };

    AronRect win = {100.0f, 100.0f, 800.0f, 600.0f};
    /* Caption buttons in screen coordinates (right side of 38px titlebar) */
    AronRect min_btn = {762.0f, 100.0f, 46.0f, 38.0f};
    AronRect max_btn = {808.0f, 100.0f, 46.0f, 38.0f};
    AronRect close_btn = {854.0f, 100.0f, 46.0f, 38.0f};

    /* 1. Resize borders & corners when not maximized */
    TEST_CHECK(aron_win32_calc_nchittest(win, 101.0f, 101.0f, 6, false, true, 38.0f,
                                         min_btn, max_btn, close_btn, false) == TEST_HTTOPLEFT);
    TEST_CHECK(aron_win32_calc_nchittest(win, 898.0f, 102.0f, 6, false, true, 38.0f,
                                         min_btn, max_btn, close_btn, false) == TEST_HTTOPRIGHT);
    TEST_CHECK(aron_win32_calc_nchittest(win, 500.0f, 102.0f, 6, false, true, 38.0f,
                                         min_btn, max_btn, close_btn, false) == TEST_HTTOP);
    TEST_CHECK(aron_win32_calc_nchittest(win, 102.0f, 300.0f, 6, false, true, 38.0f,
                                         min_btn, max_btn, close_btn, false) == TEST_HTLEFT);
    TEST_CHECK(aron_win32_calc_nchittest(win, 898.0f, 300.0f, 6, false, true, 38.0f,
                                         min_btn, max_btn, close_btn, false) == TEST_HTRIGHT);
    TEST_CHECK(aron_win32_calc_nchittest(win, 102.0f, 698.0f, 6, false, true, 38.0f,
                                         min_btn, max_btn, close_btn, false) == TEST_HTBOTTOMLEFT);
    TEST_CHECK(aron_win32_calc_nchittest(win, 898.0f, 698.0f, 6, false, true, 38.0f,
                                         min_btn, max_btn, close_btn, false) == TEST_HTBOTTOMRIGHT);
    TEST_CHECK(aron_win32_calc_nchittest(win, 500.0f, 698.0f, 6, false, true, 38.0f,
                                         min_btn, max_btn, close_btn, false) == TEST_HTBOTTOM);

    /* 2. Maximized suppresses outer resize borders (caption/buttons/client remain active) */
    TEST_CHECK(aron_win32_calc_nchittest(win, 500.0f, 102.0f, 6, true, true, 38.0f,
                                         min_btn, max_btn, close_btn, false) == TEST_HTCAPTION);
    TEST_CHECK(aron_win32_calc_nchittest(win, 102.0f, 300.0f, 6, true, true, 38.0f,
                                         min_btn, max_btn, close_btn, false) == TEST_HTCLIENT);

    /* 3. Caption buttons (including HTMAXBUTTON for Windows 11 Snap Layouts) */
    TEST_CHECK(aron_win32_calc_nchittest(win, 780.0f, 118.0f, 6, false, true, 38.0f,
                                         min_btn, max_btn, close_btn, false) == TEST_HTMINBUTTON);
    TEST_CHECK(aron_win32_calc_nchittest(win, 830.0f, 118.0f, 6, false, true, 38.0f,
                                         min_btn, max_btn, close_btn, false) == TEST_HTMAXBUTTON);
    TEST_CHECK(aron_win32_calc_nchittest(win, 875.0f, 118.0f, 6, false, true, 38.0f,
                                         min_btn, max_btn, close_btn, false) == TEST_HTCLOSE);
    /* Top edge over close button when maximized still triggers HTCLOSE (not HTTOP) */
    TEST_CHECK(aron_win32_calc_nchittest(win, 875.0f, 101.0f, 6, true, true, 38.0f,
                                         min_btn, max_btn, close_btn, false) == TEST_HTCLOSE);

    /* 4. Interactive titlebar child controls vs empty caption vs body */
    TEST_CHECK(aron_win32_calc_nchittest(win, 300.0f, 118.0f, 6, false, true, 38.0f,
                                         min_btn, max_btn, close_btn, true) == TEST_HTCLIENT);
    TEST_CHECK(aron_win32_calc_nchittest(win, 300.0f, 118.0f, 6, false, true, 38.0f,
                                         min_btn, max_btn, close_btn, false) == TEST_HTCAPTION);
    TEST_CHECK(aron_win32_calc_nchittest(win, 300.0f, 200.0f, 6, false, true, 38.0f,
                                         min_btn, max_btn, close_btn, false) == TEST_HTCLIENT);

    /* 5. Hidden Win32 window + system theme query + Mica backdrop fallback probe */
    const AronPlatformOps *plat = aron_platform_win32_ops();
    TEST_CHECK(plat != NULL);
    bool sys_dark = plat->query_system_dark();
    AronColor sys_accent = plat->query_system_accent();
    TEST_CHECK(sys_accent.a == 255u);

    AronPlatformWindow *w = plat->create_window(&(AronPlatformWindowCfg){
        .title = "AronUI Hidden Test Window",
        .width = 640,
        .height = 480,
        .min_width = 320,
        .min_height = 240,
        .custom_titlebar = true,
        .hidden = true,
        .backdrop = ARON_BACKDROP_MICA,
        .dark = sys_dark
    });
    TEST_CHECK(w != NULL);
    TEST_CHECK(plat->get_native_handle(w) != NULL);
    TEST_CHECK(plat->get_dpi(w) >= 96u);

    int cw = 0, ch = 0;
    plat->get_client_size(w, &cw, &ch);
    TEST_CHECK(cw > 0 && ch > 0);

    AronBackdropMode actual_bd = plat->sync_dwm_chrome(w, true, ARON_BACKDROP_MICA);
    TEST_CHECK(actual_bd == ARON_BACKDROP_MICA || actual_bd == ARON_BACKDROP_SOLID);
    TEST_CHECK(plat->sync_dwm_chrome(w, false, ARON_BACKDROP_SOLID) == ARON_BACKDROP_SOLID);

    plat->set_titlebar_rects(w, true, 38.0f, min_btn, max_btn, close_btn);
    plat->post_invalidate(w);
    bool should_quit = false;
    TEST_CHECK(plat->pump_events(w, &should_quit));
    TEST_CHECK(!should_quit);

    plat->destroy_window(w);
}

static void test_dwrite_utf8_metrics_and_warp_backend_png(void) {
    /* 1. DirectWrite measurement & UTF-8 <-> UTF-16 roundtrip hit-testing */
    AronDwCtx *dw = aron_dw_create();
    TEST_CHECK(dw != NULL);

    AronVec2 m_short = aron_dw_measure_text(dw, ARON_FONT_BODY, "Hi", 0.0f, false);
    AronVec2 m_long = aron_dw_measure_text(dw, ARON_FONT_BODY, "Hello AronUI World!", 0.0f, false);
    TEST_CHECK(m_short.x > 0.0f && m_short.y > 0.0f);
    TEST_CHECK(m_long.x > m_short.x);

    const char *para = "AronUI renders crisp DirectWrite typography cleanly across multiple wrapped lines.";
    AronVec2 m_wide = aron_dw_measure_text(dw, ARON_FONT_BODY, para, 400.0f, true);
    AronVec2 m_narrow = aron_dw_measure_text(dw, ARON_FONT_BODY, para, 90.0f, true);
    TEST_CHECK(m_narrow.y > m_wide.y);

    const char *emoji_str = "Halo \xF0\x9F\x9A\x80 Dunia"; /* "Halo 🚀 Dunia" */
    /* Byte 5..9 is 4-byte rocket emoji; byte 9 is ' ' */
    AronRect c0 = aron_dw_hit_test_pos(dw, ARON_FONT_BODY, emoji_str, 400.0f, false, 0u);
    AronRect c5 = aron_dw_hit_test_pos(dw, ARON_FONT_BODY, emoji_str, 400.0f, false, 5u);
    AronRect c9 = aron_dw_hit_test_pos(dw, ARON_FONT_BODY, emoji_str, 400.0f, false, 9u);
    TEST_CHECK(c5.x > c0.x && c9.x > c5.x && c9.h > 0.0f);

    size_t ht0 = aron_dw_hit_test_point(dw, ARON_FONT_BODY, emoji_str, 400.0f, false, c0.x, c0.y + c0.h * 0.5f);
    size_t ht5 = aron_dw_hit_test_point(dw, ARON_FONT_BODY, emoji_str, 400.0f, false, c5.x + 0.1f, c5.y + c5.h * 0.5f);
    size_t ht9 = aron_dw_hit_test_point(dw, ARON_FONT_BODY, emoji_str, 400.0f, false, c9.x + 0.1f, c9.y + c9.h * 0.5f);
    TEST_CHECK(ht0 == 0u);
    TEST_CHECK(ht5 == 5u);
    TEST_CHECK(ht9 == 9u);

    /* Ensure midpoint hit inside emoji never splits the 4-byte UTF-8 sequence */
    float mid_emoji_x = (c5.x + c9.x) * 0.5f;
    size_t ht_mid = aron_dw_hit_test_point(dw, ARON_FONT_BODY, emoji_str, 400.0f, false, mid_emoji_x, c5.y + c5.h * 0.5f);
    TEST_CHECK(ht_mid == 5u || ht_mid == 9u);

    aron_dw_destroy(dw);

    /* 2. Headless WARP backend: clear, rounded teal rect, text, pixel sample, PNG export, reset_device */
    const AronBackendOps *bops = aron_backend_win32_ops();
    TEST_CHECK(bops != NULL);

    AronBackend *bk = bops->create_headless_target(320, 200, 96u);
    TEST_CHECK(bk != NULL);

    AronArena arena;
    aron_arena_init(&arena, 2048);
    AronCmdList cmds;
    aron_cmdlist_init(&cmds, &arena);

    AronColor bg = aron_rgb(18, 22, 28);
    AronColor teal = aron_rgba(15, 118, 110, 255);
    AronCmdRect rcmd = {0};
    rcmd.bounds = (AronRect){40.0f, 40.0f, 240.0f, 120.0f};
    rcmd.color = teal;
    rcmd.radius = 12.0f;
    rcmd.shadow_size = 10.0f;
    rcmd.shadow_color = aron_rgba(0, 0, 0, 90);
    aron_cmd_push_rect(&cmds, &rcmd);
    aron_cmd_push_text(&cmds, ARON_FONT_TITLE, "AronUI",
                       (AronRect){56.0f, 52.0f, 200.0f, 40.0f},
                       aron_rgb(255, 255, 255), ARON_TEXT_ALIGN_LEFT, false);

    TEST_CHECK(bops->begin_frame(bk, bg));
    TEST_CHECK(bops->submit_cmds(bk, cmds.items, cmds.count));
    TEST_CHECK(bops->end_frame(bk));

    /* Outside rect should match dark clear color */
    AronColor px_out = bops->sample_pixel(bk, 10, 10);
    TEST_CHECK(px_out.r <= 24 && px_out.g <= 28 && px_out.b <= 34);

    /* Inside lower teal body (below text) should match teal fill */
    AronColor px_in = bops->sample_pixel(bk, 160, 130);
    TEST_CHECK(abs((int)px_in.r - 15) <= 4 && abs((int)px_in.g - 118) <= 4 && abs((int)px_in.b - 110) <= 4);

    const char *png_path = "task5_warp_test.png";
    TEST_CHECK(bops->save_png(bk, png_path));
    FILE *fp = fopen(png_path, "rb");
    TEST_CHECK(fp != NULL);
    unsigned char hdr[8] = {0};
    size_t nread = fread(hdr, 1, 8, fp);
    fclose(fp);
    remove(png_path);
    TEST_CHECK(nread == 8u && hdr[0] == 0x89u && hdr[1] == 'P' && hdr[2] == 'N' && hdr[3] == 'G');

    /* Simulated device reset recovers and renders next frame cleanly */
    TEST_CHECK(bops->reset_device(bk));
    TEST_CHECK(bops->begin_frame(bk, bg));
    TEST_CHECK(bops->submit_cmds(bk, cmds.items, cmds.count));
    TEST_CHECK(bops->end_frame(bk));
    AronColor px_after = bops->sample_pixel(bk, 160, 130);
    TEST_CHECK(abs((int)px_after.g - 118) <= 4);

    aron_arena_destroy(&arena);
    bops->destroy(bk);
}

typedef struct {
    int render_calls;
    bool pathological_toggle;
    bool show_overlay;
    int base_clicks;
    int overlay_clicks;
    bool saw_15x_dpi;
} TestTask6State;

static void test_task6_box_ui(AronCtx *ui, void *ud) {
    TestTask6State *st = (TestTask6State *)ud;
    st->render_calls++;
    if (aron_get_dpi_scale(ui) > 1.49f) {
        st->saw_15x_dpi = true;
    }

    const AronTheme *th = aron_get_theme(ui);
    ARON_COL(ui, &(AronBoxCfg){
        .id = "t6_root",
        .width = ARON_GROW(1.0f),
        .height = ARON_GROW(1.0f),
        .padding = ARON_PAD(16.0f),
        .gap = 12.0f
    }) {
        aron_begin_box(ui, &(AronBoxCfg){
            .id = "hero_box",
            .width = ARON_FIXED(200.0f),
            .height = ARON_FIXED(80.0f),
            .bg = th->accent,
            .radius = th->radius_lg
        });
        aron_end_box(ui);

        /* Base interactive region */
        aron_begin_box(ui, &(AronBoxCfg){
            .id = "base_target",
            .width = ARON_FIXED(180.0f),
            .height = ARON_FIXED(50.0f),
            .bg = th->control_bg,
            .radius = th->radius_md
        });
        aron_end_box(ui);

        AronId base_id = aron_hash_cstr(0u, "base_target");
        AronWidgetState *bs = aron_state_get(&ui->state_store, base_id, ui->frame_index, NULL);
        if (bs != NULL && aron_ctx_clicked(ui, base_id, bs->prev_bounds, false)) {
            st->base_clicks++;
        }
    }

    if (st->show_overlay) {
        aron_ctx_begin_overlay(ui, aron_hash_cstr(0u, "t6_overlay"), 16.0f, 16.0f, true, th->overlay_scrim);
        aron_begin_box(ui, &(AronBoxCfg){
            .id = "ov_panel",
            .width = ARON_FIXED(240.0f),
            .height = ARON_FIXED(160.0f),
            .bg = th->popup,
            .radius = th->radius_lg
        });
        aron_end_box(ui);
        AronId ov_id = aron_hash_cstr(0u, "ov_panel");
        AronWidgetState *os = aron_state_get(&ui->state_store, ov_id, ui->frame_index, NULL);
        if (os != NULL && aron_ctx_clicked(ui, ov_id, os->prev_bounds, true)) {
            st->overlay_clicks++;
        }
        aron_ctx_end_overlay(ui);
    }
}

static void test_task6_pathological_ui(AronCtx *ui, void *ud) {
    TestTask6State *st = (TestTask6State *)ud;
    st->render_calls++;
    st->pathological_toggle = !st->pathological_toggle;
    aron_invalidate(ui);
    aron_begin_box(ui, &(AronBoxCfg){
        .id = "osc_box",
        .width = ARON_FIXED(st->pathological_toggle ? 120.0f : 180.0f),
        .height = ARON_FIXED(40.0f),
        .bg = aron_rgb(40, 120, 200)
    });
    aron_end_box(ui);
}

static void test_ctx_relayout_guard_and_headless_tester(void) {
    /* 1. Headless AronTester + logical rect + DPI scaling + pixel sample */
    TestTask6State st;
    memset(&st, 0, sizeof(st));
    AronTester *t = aron_tester_create(400, 300, 96u, test_task6_box_ui, &st);
    TEST_CHECK(t != NULL);
    aron_tester_render(t);

    AronRect hero = {0};
    TEST_CHECK(aron_tester_get_rect(t, "hero_box", &hero));
    TEST_CHECK(test_near_f(hero.x, 16.0f, 0.1f) && test_near_f(hero.y, 16.0f, 0.1f));
    TEST_CHECK(test_near_f(hero.w, 200.0f, 0.1f) && test_near_f(hero.h, 80.0f, 0.1f));

    /* Sample hero center pixel at 96 DPI */
    AronColor p96 = aron_tester_sample_pixel(t, 116, 56);
    TEST_CHECK(p96.a == 255u && p96.b > 80u);

    /* Change DPI to 144 (1.5x): logical coordinates remain identical while physical pixel scales 1.5x */
    aron_tester_set_dpi(t, 144u);
    aron_tester_render(t);
    TEST_CHECK(st.saw_15x_dpi);
    AronRect hero_144 = {0};
    TEST_CHECK(aron_tester_get_rect(t, "hero_box", &hero_144));
    TEST_CHECK(test_near_f(hero_144.x, 16.0f, 0.1f) && test_near_f(hero_144.w, 200.0f, 0.1f));
    /* At 1.5x DPI, logical (20, 20) -> physical (30, 30) inside hero_box (24..324, 24..144) */
    AronColor p144 = aron_tester_sample_pixel(t, 30, 30);
    TEST_CHECK(abs((int)p144.r - (int)p96.r) <= 4 && abs((int)p144.g - (int)p96.g) <= 4);

    /* 2. Base click works when un-occluded, then overlay blocks base and receives click */
    aron_tester_set_dpi(t, 96u);
    aron_tester_render(t);
    aron_tester_mouse_click(t, 80.0f, 125.0f);
    TEST_CHECK(st.base_clicks == 1);

    st.show_overlay = true;
    aron_tester_render(t); /* settle overlay bounds into prev_bounds & prev_overlay_rects */
    aron_tester_mouse_click(t, 80.0f, 125.0f);
    TEST_CHECK(st.overlay_clicks == 1);
    TEST_CHECK(st.base_clicks == 1);

    aron_tester_destroy(t);

    /* 3. Relayout convergence guard: pathological UI runs <= 2 render passes per frame */
    TestTask6State pst;
    memset(&pst, 0, sizeof(pst));
    AronTester *pt = aron_tester_create(320, 200, 96u, test_task6_pathological_ui, &pst);
    TEST_CHECK(pt != NULL);
    aron_tester_render(pt);
    TEST_CHECK(pst.render_calls >= 1 && pst.render_calls <= 2);
    aron_tester_destroy(pt);
}

typedef struct {
    int nav_idx;
    int tab_idx;
    int tb_btn_clicks;
    bool saw_titlebar_rects;
    bool saw_titlebar_client_ctrl;
} TestTask7State;

static void test_task7_ui(AronCtx *ui, void *ud) {
    TestTask7State *st = (TestTask7State *)ud;

    aron_titlebar_begin(ui, "AronUI Demo", "v1.0");
    /* Interactive titlebar child control */
    aron_begin_box(ui, &(AronBoxCfg){
        .id = "tb_action",
        .width = ARON_FIXED(64.0f),
        .height = ARON_FIXED(24.0f),
        .bg = aron_get_theme(ui)->control_bg,
        .radius = 4.0f
    });
    aron_end_box(ui);
    AronId tb_act_id = aron_ctx_make_id(ui, "tb_action");
    AronWidgetState *tb_st = aron_state_get(&ui->state_store, tb_act_id, ui->frame_index, NULL);
    if (tb_st != NULL) {
        aron_ctx_register_titlebar_client_rect(ui, tb_st->prev_bounds);
        if (aron_ctx_clicked(ui, tb_act_id, tb_st->prev_bounds, false)) {
            st->tb_btn_clicks++;
        }
    }
    aron_titlebar_end(ui);

    if (ui->has_titlebar && ui->titlebar_min_btn.w > 0.0f &&
        ui->titlebar_max_btn.w > 0.0f && ui->titlebar_close_btn.w > 0.0f) {
        st->saw_titlebar_rects = true;
    }
    if (ui->titlebar_ctrl_count > 0 && ui->titlebar_ctrls[0].w > 0.0f) {
        st->saw_titlebar_client_ctrl = true;
    }

    ARON_ROW(ui, &(AronBoxCfg){
        .id = "t7_body",
        .width = ARON_GROW(1.0f),
        .height = ARON_GROW(1.0f)
    }) {
        aron_nav_begin(ui, "main_nav", 180.0f);
        if (aron_nav_item(ui, "Overview", st->nav_idx == 0)) st->nav_idx = 0;
        if (aron_nav_item(ui, "Settings", st->nav_idx == 1)) st->nav_idx = 1;
        if (aron_nav_item(ui, "About", st->nav_idx == 2)) st->nav_idx = 2;
        aron_nav_end(ui);

        ARON_COL(ui, &(AronBoxCfg){
            .id = "t7_content",
            .width = ARON_GROW(1.0f),
            .height = ARON_GROW(1.0f),
            .padding = ARON_PAD(16.0f),
            .gap = 12.0f
        }) {
            const char *tab_labels[] = {"General", "Appearance", "Advanced"};
            (void)aron_tabs(ui, "t7_tabs", tab_labels, 3, &st->tab_idx);

            ARON_CARD(ui, "t7_card", NULL) {
                aron_label(ui, "Status Overview", ARON_FONT_SUBTITLE, (AronColor){0});
                aron_badge(ui, "Ready", ARON_TONE_OK);
                aron_status_banner(ui, "All Windows 11 systems nominal.", ARON_TONE_ACCENT);
                aron_divider(ui);
                aron_spacer(ui, 4.0f);
                aron_progress_bar(ui, 0.72f, false);
            }
        }
    }
}

static void test_chrome_nav_tabs_and_display_widgets(void) {
    TestTask7State st;
    memset(&st, 0, sizeof(st));
    AronTester *t = aron_tester_create(760, 480, 96u, test_task7_ui, &st);
    TEST_CHECK(t != NULL);

    aron_tester_render(t);
    aron_tester_render(t); /* settle prev_bounds for titlebar child rect */
    TEST_CHECK(st.saw_titlebar_rects);
    TEST_CHECK(st.saw_titlebar_client_ctrl);

    /* Verify titlebar interactive child reports HTCLIENT via platform hit-test */
    AronRect tb_act = {0};
    TEST_CHECK(aron_tester_get_rect(t, "tb_action", &tb_act));
    bool over_ctrl = false;
    AronCtx *ctx = aron_tester_ctx(t);
    for (int i = 0; i < ctx->titlebar_ctrl_count; ++i) {
        if (aron_rect_contains(ctx->titlebar_ctrls[i],
                               (AronVec2){tb_act.x + tb_act.w * 0.5f, tb_act.y + tb_act.h * 0.5f})) {
            over_ctrl = true;
        }
    }
    TEST_CHECK(over_ctrl);
    TEST_CHECK(aron_win32_calc_nchittest(
                   (AronRect){0.0f, 0.0f, 760.0f, 480.0f},
                   tb_act.x + tb_act.w * 0.5f, tb_act.y + tb_act.h * 0.5f,
                   6, false, true, ctx->titlebar_h,
                   ctx->titlebar_min_btn, ctx->titlebar_max_btn, ctx->titlebar_close_btn,
                   over_ctrl) == 1 /* HTCLIENT */);

    /* Click second NavItem ("Settings") */
    AronRect nav1 = {0};
    TEST_CHECK(aron_tester_get_rect(t, "Settings", &nav1));
    aron_tester_mouse_click(t, nav1.x + nav1.w * 0.5f, nav1.y + nav1.h * 0.5f);
    TEST_CHECK(st.nav_idx == 1);

    /* Click third Tab ("Advanced") */
    AronRect tab2 = {0};
    TEST_CHECK(aron_tester_get_rect(t, "Advanced", &tab2));
    aron_tester_mouse_click(t, tab2.x + tab2.w * 0.5f, tab2.y + tab2.h * 0.5f);
    TEST_CHECK(st.tab_idx == 2);

    aron_tester_destroy(t);
}

static bool test_is_valid_utf8(const char *s, size_t max_len) {
    if (s == NULL) return false;
    size_t i = 0u;
    while (i < max_len && s[i] != '\0') {
        uint8_t c = (uint8_t)s[i];
        size_t need = 0u;
        uint32_t cp = 0u;
        if (c < 0x80u) {
            i++;
            continue;
        } else if ((c & 0xE0u) == 0xC0u) {
            need = 1u;
            cp = c & 0x1Fu;
        } else if ((c & 0xF0u) == 0xE0u) {
            need = 2u;
            cp = c & 0x0Fu;
        } else if ((c & 0xF8u) == 0xF0u) {
            need = 3u;
            cp = c & 0x07u;
        } else {
            return false;
        }
        if (i + need >= max_len) return false;
        for (size_t k = 1u; k <= need; ++k) {
            uint8_t cc = (uint8_t)s[i + k];
            if ((cc & 0xC0u) != 0x80u) return false;
            cp = (cp << 6) | (cc & 0x3Fu);
        }
        if ((need == 1u && cp < 0x80u) || (need == 2u && (cp < 0x800u || (cp >= 0xD800u && cp <= 0xDFFFu))) ||
            (need == 3u && (cp < 0x10000u || cp > 0x10FFFFu))) {
            return false;
        }
        i += need + 1u;
    }
    return (i < max_len && s[i] == '\0');
}

typedef struct {
    int btn_clicks;
    int disabled_clicks;
    bool cb_val;
    bool tog_val;
    int radio_val;
    float slider_val;
    int spin_val;
    char text_buf[64];
    char small_buf[9];
    bool text_changed;
} TestTask8State;

static void test_task8_ui(AronCtx *ui, void *ud) {
    TestTask8State *st = (TestTask8State *)ud;
    ARON_COL(ui, &(AronBoxCfg){
        .id = "t8_root",
        .width = ARON_GROW(1.0f),
        .height = ARON_GROW(1.0f),
        .padding = ARON_PAD(16.0f),
        .gap = 8.0f
    }) {
        if (aron_button(ui, "Apply Changes", &(AronBtnCfg){.kind = ARON_BTN_PRIMARY})) {
            st->btn_clicks++;
        }
        if (aron_button(ui, "Locked Action", &(AronBtnCfg){.kind = ARON_BTN_SECONDARY, .disabled = true})) {
            st->disabled_clicks++;
        }
        (void)aron_checkbox(ui, "Enable Sync", &st->cb_val);
        (void)aron_toggle_switch(ui, "Auto Theme", &st->tog_val);
        ARON_ROW(ui, &(AronBoxCfg){.gap = 12.0f}) {
            (void)aron_radio_button(ui, "perf_mode", "Eco", 0, &st->radio_val);
            (void)aron_radio_button(ui, "perf_mode", "Turbo", 1, &st->radio_val);
        }
        (void)aron_slider(ui, "opacity_slider", 0.0f, 100.0f, &st->slider_val);
        (void)aron_number_spin(ui, "worker_spin", 0, 10, 2, &st->spin_val);
        if (aron_textbox(ui, "main_input", st->text_buf, sizeof(st->text_buf),
                         &(AronTextBoxCfg){.placeholder = "Type UTF-8...", .width = 320.0f})) {
            st->text_changed = true;
        }
        (void)aron_textbox(ui, "small_input", st->small_buf, sizeof(st->small_buf),
                         &(AronTextBoxCfg){.width = 200.0f});
    }
}

static void test_inputs_and_textbox_utf8_editing(void) {
    TestTask8State st;
    memset(&st, 0, sizeof(st));
    st.slider_val = 25.0f;
    st.spin_val = 4;

    AronTester *t = aron_tester_create(720, 560, 96u, test_task8_ui, &st);
    TEST_CHECK(t != NULL);
    aron_tester_render(t);

    /* Button click & disabled ignore */
    AronRect rb = {0}, rd = {0};
    TEST_CHECK(aron_tester_get_rect(t, "Apply Changes", &rb));
    TEST_CHECK(aron_tester_get_rect(t, "Locked Action", &rd));
    aron_tester_mouse_click(t, rb.x + rb.w * 0.5f, rb.y + rb.h * 0.5f);
    aron_tester_mouse_click(t, rd.x + rd.w * 0.5f, rd.y + rd.h * 0.5f);
    TEST_CHECK(st.btn_clicks == 1);
    TEST_CHECK(st.disabled_clicks == 0);

    /* CheckBox, ToggleSwitch, RadioButton */
    AronRect rcb = {0}, rtog = {0}, rrad = {0};
    TEST_CHECK(aron_tester_get_rect(t, "Enable Sync", &rcb));
    TEST_CHECK(aron_tester_get_rect(t, "Auto Theme", &rtog));
    TEST_CHECK(aron_tester_get_rect(t, "Turbo", &rrad));
    aron_tester_mouse_click(t, rcb.x + rcb.w * 0.5f, rcb.y + rcb.h * 0.5f);
    aron_tester_mouse_click(t, rtog.x + rtog.w * 0.5f, rtog.y + rtog.h * 0.5f);
    aron_tester_mouse_click(t, rrad.x + rrad.w * 0.5f, rrad.y + rrad.h * 0.5f);
    TEST_CHECK(st.cb_val == true);
    TEST_CHECK(st.tog_val == true);
    TEST_CHECK(st.radio_val == 1);

    /* Slider drag clamped [0, 100] */
    AronRect rsl = {0};
    TEST_CHECK(aron_tester_get_rect(t, "opacity_slider", &rsl));
    aron_tester_mouse_down(t, rsl.x + rsl.w * 0.8f, rsl.y + rsl.h * 0.5f);
    aron_tester_mouse_move(t, rsl.x + rsl.w + 40.0f, rsl.y + rsl.h * 0.5f);
    aron_tester_mouse_up(t, rsl.x + rsl.w + 40.0f, rsl.y + rsl.h * 0.5f);
    TEST_CHECK(st.slider_val >= 99.9f && st.slider_val <= 100.0f);

    /* NumberSpin click up (+) then down (-) */
    AronRect rsp = {0};
    TEST_CHECK(aron_tester_get_rect(t, "worker_spin", &rsp));
    aron_tester_mouse_click(t, rsp.x + rsp.w - 12.0f, rsp.y + rsp.h * 0.5f);
    TEST_CHECK(st.spin_val == 6);
    aron_tester_mouse_click(t, rsp.x + 12.0f, rsp.y + rsp.h * 0.5f);
    TEST_CHECK(st.spin_val == 4);

    /* TextBox UTF-8 editing: focus, type "Kunci 🚀!", Left, Backspace deletes whole 4-byte 🚀 */
    AronRect rtb = {0};
    TEST_CHECK(aron_tester_get_rect(t, "main_input", &rtb));
    aron_tester_mouse_click(t, rtb.x + 12.0f, rtb.y + rtb.h * 0.5f);
    aron_tester_text(t, "Kunci \xF0\x9F\x9A\x80!");
    TEST_CHECK(strcmp(st.text_buf, "Kunci \xF0\x9F\x9A\x80!") == 0);

    aron_tester_key(t, ARON_KEY_LEFT, 0u, true);
    aron_tester_key(t, ARON_KEY_LEFT, 0u, false);
    aron_tester_key(t, ARON_KEY_BACKSPACE, 0u, true);
    aron_tester_key(t, ARON_KEY_BACKSPACE, 0u, false);
    TEST_CHECK(strcmp(st.text_buf, "Kunci !") == 0);
    TEST_CHECK(test_is_valid_utf8(st.text_buf, sizeof(st.text_buf)));

    /* Ctrl+A selects all, typing replaces cleanly */
    aron_tester_key(t, ARON_KEY_A, ARON_MOD_CTRL, true);
    aron_tester_key(t, ARON_KEY_A, 0u, false);
    aron_tester_text(t, "Baru");
    TEST_CHECK(strcmp(st.text_buf, "Baru") == 0);

    /* Small buffer UTF-8 boundary cap check (9 bytes = max 8 bytes + NUL; "abcdef" + 🚀 won't split codepoint) */
    AronRect rsm = {0};
    TEST_CHECK(aron_tester_get_rect(t, "small_input", &rsm));
    aron_tester_mouse_click(t, rsm.x + 12.0f, rsm.y + rsm.h * 0.5f);
    aron_tester_text(t, "abcdef\xF0\x9F\x9A\x80");
    TEST_CHECK(test_is_valid_utf8(st.small_buf, sizeof(st.small_buf)));
    TEST_CHECK(strcmp(st.small_buf, "abcdef") == 0);

    aron_tester_destroy(t);
}

typedef struct {
    int vlist_calls;
    int vlist_min_row;
    int vlist_max_row;
    int behind_clicks;
    int hidden_scroll_clicks;
    int combo_idx;
    bool modal_open;
    bool toast_open;
} TestTask9State;

static void test_vlist_row_cb(AronCtx *ui, int row_idx, void *ud) {
    TestTask9State *st = (TestTask9State *)ud;
    st->vlist_calls++;
    if (st->vlist_calls == 1 || row_idx < st->vlist_min_row) st->vlist_min_row = row_idx;
    if (st->vlist_calls == 1 || row_idx > st->vlist_max_row) st->vlist_max_row = row_idx;
    aron_label(ui, "Row Item", ARON_FONT_BODY, (AronColor){0});
}

static void test_task9_ui(AronCtx *ui, void *ud) {
    TestTask9State *st = (TestTask9State *)ud;
    st->vlist_calls = 0;
    st->vlist_min_row = 0;
    st->vlist_max_row = -1;

    ARON_ROW(ui, &(AronBoxCfg){
        .id = "t9_root",
        .width = ARON_GROW(1.0f),
        .height = ARON_GROW(1.0f),
        .padding = ARON_PAD(16.0f),
        .gap = 16.0f
    }) {
        ARON_COL(ui, &(AronBoxCfg){.width = ARON_FIXED(260.0f), .gap = 12.0f}) {
            const char *flavors[] = {"Vanilla", "Matcha", "Espresso", "Caramel"};
            (void)aron_combobox(ui, "flavor_combo", flavors, 4, &st->combo_idx, 220.0f);

            if (aron_button(ui, "Behind Combo", &(AronBtnCfg){.width = 220.0f})) {
                st->behind_clicks++;
            }
            aron_tooltip(ui, "Should not fire behind overlay");

            aron_scroll_begin(ui, "clip_scroll", 220.0f, 120.0f);
            for (int i = 0; i < 8; ++i) {
                char bname[32];
                (void)snprintf(bname, sizeof(bname), "ScrollBtn_%d", i);
                if (aron_button(ui, bname, &(AronBtnCfg){.width = 180.0f, .height = 30.0f})) {
                    if (i == 6) st->hidden_scroll_clicks++;
                }
            }
            aron_scroll_end(ui);
        }

        aron_virtual_list(ui, "big_vlist", 10000, 32.0f, 260.0f, 200.0f, test_vlist_row_cb, st);
    }

    if (aron_modal_begin(ui, "t9_modal", "Confirm Action", &st->modal_open, 340.0f)) {
        aron_label(ui, "Proceed with changes?", ARON_FONT_BODY, (AronColor){0});
        aron_modal_end(ui);
    }

    aron_toast(ui, "t9_toast", "Saved cleanly", ARON_TONE_OK, &st->toast_open);
}

static void test_scroll_virtual_list_combo_modal_toast(void) {
    TestTask9State st;
    memset(&st, 0, sizeof(st));
    st.toast_open = true;

    AronTester *t = aron_tester_create(800, 600, 96u, test_task9_ui, &st);
    TEST_CHECK(t != NULL);
    aron_tester_render(t);
    aron_tester_render(t);

    /* 1. VirtualList virtualization check (< 30 row callbacks out of 10,000 rows) */
    TEST_CHECK(st.vlist_calls > 0 && st.vlist_calls < 30);
    TEST_CHECK(st.vlist_min_row == 0);

    AronRect rv = {0};
    TEST_CHECK(aron_tester_get_rect(t, "big_vlist", &rv));
    aron_tester_mouse_wheel(t, rv.x + rv.w * 0.5f, rv.y + rv.h * 0.5f, -5.0f);
    TEST_CHECK(st.vlist_calls > 0 && st.vlist_calls < 30);
    TEST_CHECK(st.vlist_min_row > 0);

    /* 1b. Manual VirtualList scrollbar thumb drag: zero initial jump, full 0..9999 range */
    int row_before_drag = st.vlist_min_row;
    float sb_x = rv.x + rv.w - 6.0f;
    float sb_grab_y = rv.y + 12.0f;
    aron_tester_mouse_down(t, sb_x, sb_grab_y);
    TEST_CHECK(st.vlist_min_row == row_before_drag);
    aron_tester_mouse_move(t, sb_x, rv.y + rv.h - 4.0f);
    TEST_CHECK(st.vlist_max_row == 9999);
    aron_tester_mouse_move(t, sb_x, rv.y + 4.0f);
    TEST_CHECK(st.vlist_min_row == 0);
    aron_tester_mouse_up(t, sb_x, rv.y + 4.0f);

    /* 2. ScrollView clip bounds hit-blocking */
    AronRect r_hidden = {0};
    TEST_CHECK(aron_tester_get_rect(t, "ScrollBtn_6", &r_hidden));
    aron_tester_mouse_click(t, r_hidden.x + r_hidden.w * 0.5f, r_hidden.y + r_hidden.h * 0.5f);
    TEST_CHECK(st.hidden_scroll_clicks == 0);

    /* 3. ComboBox overlay isolation: click opens, click header toggles closed, option updates, outside dismisses */
    AronRect rc = {0};
    TEST_CHECK(aron_tester_get_rect(t, "flavor_combo", &rc));
    aron_tester_mouse_click(t, rc.x + rc.w * 0.5f, rc.y + rc.h * 0.5f);

    AronRect r_matcha = {0};
    TEST_CHECK(aron_tester_get_rect(t, "Matcha", &r_matcha));
    aron_tester_mouse_click(t, r_matcha.x + r_matcha.w * 0.5f, r_matcha.y + r_matcha.h * 0.5f);
    TEST_CHECK(st.combo_idx == 1);
    TEST_CHECK(st.behind_clicks == 0);

    /* Reopen ComboBox, click header directly -> closes cleanly without changing selection */
    aron_tester_mouse_click(t, rc.x + rc.w * 0.5f, rc.y + rc.h * 0.5f);
    AronRect r_m2 = {0};
    TEST_CHECK(aron_tester_get_rect(t, "Espresso", &r_m2));
    aron_tester_mouse_click(t, rc.x + rc.w * 0.5f, rc.y + rc.h * 0.5f);
    TEST_CHECK(!aron_tester_get_rect(t, "Espresso", &r_m2));
    TEST_CHECK(st.combo_idx == 1);
    TEST_CHECK(st.behind_clicks == 0);

    /* Reopen ComboBox, click outside right over "Behind Combo" -> dismisses WITHOUT clicking it */
    aron_tester_mouse_click(t, rc.x + rc.w * 0.5f, rc.y + rc.h * 0.5f);
    TEST_CHECK(aron_tester_get_rect(t, "Espresso", &r_m2));
    AronRect r_behind = {0};
    TEST_CHECK(aron_tester_get_rect(t, "Behind Combo", &r_behind));
    aron_tester_mouse_click(t, r_behind.x + r_behind.w * 0.5f, r_behind.y + r_behind.h * 0.5f);
    TEST_CHECK(!aron_tester_get_rect(t, "Espresso", &r_m2));
    TEST_CHECK(st.behind_clicks == 0);

    /* 4. Modal scrim blocking & Escape dismissal */
    st.modal_open = true;
    aron_tester_render(t);
    aron_tester_render(t);
    aron_tester_mouse_click(t, r_behind.x + r_behind.w * 0.5f, r_behind.y + r_behind.h * 0.5f);
    TEST_CHECK(st.behind_clicks == 0);
    aron_tester_key(t, ARON_KEY_ESCAPE, 0u, true);
    aron_tester_key(t, ARON_KEY_ESCAPE, 0u, false);
    TEST_CHECK(st.modal_open == false);

    aron_tester_destroy(t);
}

static void test_gallery_snapshot_light_and_dark(void) {
#ifdef _WIN32
    (void)_mkdir("test_artifacts");
#endif
    AronGalleryState st;
    aron_gallery_state_init(&st);

    AronTester *t = aron_tester_create(960, 640, 96u, aron_gallery_render, &st);
    TEST_CHECK(t != NULL);
    aron_tester_render(t);
    aron_tester_render(t);

    AronColor light_px = aron_tester_sample_pixel(t, 320, 300);
    TEST_CHECK(aron_tester_save_png(t, "test_artifacts/gallery_light.png"));

    /* Navigate tabs and sidebar pages */
    AronCtx *gctx = aron_tester_ctx(t);
    AronRect nav_inputs = {0};
    TEST_CHECK(aron_tester_get_rect(t, "Inputs", &nav_inputs));
    aron_tester_mouse_click(t, nav_inputs.x + nav_inputs.w * 0.5f, nav_inputs.y + nav_inputs.h * 0.5f);
    TEST_CHECK(st.nav_page == 1);
    /* Clicking with mouse clears focus-visible outline */
    TEST_CHECK(gctx->focused_id != 0u);
    TEST_CHECK(!aron_ctx_show_focus_ring(gctx, gctx->focused_id));

    /* Settle page transition animation & verify NumberSpin center readout pixels */
    for (int f = 0; f < 10; ++f) {
        aron_tester_render(t);
    }
    AronRect spin_rc = {0};
    TEST_CHECK(aron_tester_get_rect(t, "spin_workers", &spin_rc));
    TEST_CHECK(aron_tester_save_png(t, "test_artifacts/gallery_inputs.png"));
    bool found_spin_glyph = false;
    int sx0 = (int)(spin_rc.x + 34.0f);
    int sx1 = (int)(spin_rc.x + spin_rc.w - 34.0f);
    int sy0 = (int)(spin_rc.y + 6.0f);
    int sy1 = (int)(spin_rc.y + spin_rc.h - 6.0f);
    for (int py = sy0; py <= sy1 && !found_spin_glyph; ++py) {
        for (int px = sx0; px <= sx1; ++px) {
            AronColor c = aron_tester_sample_pixel(t, px, py);
            if (c.r < 120u && c.g < 120u && c.b < 120u) {
                found_spin_glyph = true;
                break;
            }
        }
    }
    TEST_CHECK(found_spin_glyph);

    /* Tab shows subtle keyboard focus-visible ring, subsequent click hides it */
    aron_tester_key(t, ARON_KEY_TAB, 0u, true);
    aron_tester_key(t, ARON_KEY_TAB, 0u, false);
    TEST_CHECK(aron_ctx_show_focus_ring(gctx, gctx->focused_id));
    aron_tester_mouse_click(t, nav_inputs.x + nav_inputs.w * 0.5f, nav_inputs.y + nav_inputs.h * 0.5f);
    TEST_CHECK(!aron_ctx_show_focus_ring(gctx, gctx->focused_id));

    AronRect nav_lists = {0};
    TEST_CHECK(aron_tester_get_rect(t, "Lists & Overlays", &nav_lists));
    aron_tester_mouse_click(t, nav_lists.x + nav_lists.w * 0.5f, nav_lists.y + nav_lists.h * 0.5f);
    TEST_CHECK(st.nav_page == 2);

    AronRect nav_over = {0};
    TEST_CHECK(aron_tester_get_rect(t, "Overview", &nav_over));
    aron_tester_mouse_click(t, nav_over.x + nav_over.w * 0.5f, nav_over.y + nav_over.h * 0.5f);
    TEST_CHECK(st.nav_page == 0);
    for (int f = 0; f < 10; ++f) {
        aron_tester_render(t);
    }

    AronRect tab_metrics = {0};
    TEST_CHECK(aron_tester_get_rect(t, "Architecture", &tab_metrics));
    aron_tester_mouse_click(t, tab_metrics.x + tab_metrics.w * 0.5f, tab_metrics.y + tab_metrics.h * 0.5f);
    TEST_CHECK(st.overview_tab == 1);

    /* Verify TitleBar variants: Standard(40), Compact(32), Dialog(36 close-only), Toolbox(28 close-only) */
    TEST_CHECK(gctx->titlebar_h == 40.0f && gctx->titlebar_min_btn.w > 0.0f && gctx->titlebar_max_btn.w > 0.0f);
    st.titlebar_choice = 1;
    aron_tester_render(t);
    TEST_CHECK(gctx->titlebar_h == 32.0f && gctx->titlebar_min_btn.w > 0.0f && gctx->titlebar_max_btn.w > 0.0f);
    st.titlebar_choice = 2;
    aron_tester_render(t);
    TEST_CHECK(gctx->titlebar_h == 36.0f && gctx->titlebar_min_btn.w == 0.0f &&
               gctx->titlebar_max_btn.w == 0.0f && gctx->titlebar_close_btn.w > 0.0f);
    st.titlebar_choice = 3;
    aron_tester_render(t);
    TEST_CHECK(gctx->titlebar_h == 28.0f && gctx->titlebar_min_btn.w == 0.0f &&
               gctx->titlebar_max_btn.w == 0.0f && gctx->titlebar_close_btn.w > 0.0f);
    st.titlebar_choice = 0;

    /* Verify Backdrop token translucency & Visual Styles (Fluent, Ocean, Rose, Slate) */
    aron_set_backdrop(gctx, ARON_BACKDROP_MICA);
    aron_tester_render(t);
    TEST_CHECK(aron_get_theme(gctx)->canvas.a == 0u && aron_get_theme(gctx)->titlebar.a < 255u);
    aron_set_backdrop(gctx, ARON_BACKDROP_SOLID);
    aron_tester_render(t);
    TEST_CHECK(aron_get_theme(gctx)->canvas.a == 255u);

    aron_set_theme_style(gctx, ARON_STYLE_OCEAN);
    aron_tester_render(t);
    AronColor nav_ocean = aron_tester_sample_pixel(t, 360, 22);
    TEST_CHECK(nav_ocean.b > nav_ocean.r);

    aron_set_theme_mode(gctx, ARON_THEME_DARK);
    aron_set_theme_style(gctx, ARON_STYLE_FLUENT);
    for (int f = 0; f < 10; ++f) {
        aron_tester_render(t);
    }
    AronColor dark_px = aron_tester_sample_pixel(t, 320, 300);
    TEST_CHECK(light_px.r != dark_px.r || light_px.g != dark_px.g || light_px.b != dark_px.b);
    TEST_CHECK(aron_tester_save_png(t, "test_artifacts/gallery_dark.png"));

    aron_set_theme_style(gctx, ARON_STYLE_ROSE);
    TEST_CHECK(aron_get_theme_style(gctx) == ARON_STYLE_ROSE);
    aron_tester_render(t);
    AronColor nav_rose = aron_tester_sample_pixel(t, 360, 22);
    TEST_CHECK(nav_rose.r > nav_rose.b);

    aron_set_theme_style(gctx, ARON_STYLE_FLUENT);
    aron_set_backdrop(gctx, ARON_BACKDROP_ACRYLIC);
    aron_tester_render(t);
    TEST_CHECK(aron_get_theme(gctx)->canvas.a == 0u && aron_get_theme(gctx)->sidebar_bg.a < 100u);
    aron_set_backdrop(gctx, ARON_BACKDROP_SOLID);

    st.modal_open = true;
    st.toast_open = true;
    aron_set_theme_mode(gctx, ARON_THEME_LIGHT);
    aron_set_theme_style(gctx, ARON_STYLE_FLUENT);
    for (int f = 0; f < 10; ++f) {
        aron_tester_render(t);
    }
    TEST_CHECK(aron_tester_save_png(t, "test_artifacts/gallery_overlay.png"));
    st.modal_open = false;
    st.toast_open = false;

    aron_tester_set_dpi(t, 144u);
    aron_tester_render(t);
    AronColor dark_144 = aron_tester_sample_pixel(t, 480, 420);
    TEST_CHECK(dark_144.a > 0u);

    aron_tester_destroy(t);

    /* Narrow window (680px min width): verify Appearance controls stay strictly inside card bounds */
    AronGalleryState nst;
    aron_gallery_state_init(&nst);
    nst.style_choice = (int)ARON_STYLE_OCEAN;
    AronTester *nt = aron_tester_create(680, 540, 96u, aron_gallery_render, &nst);
    TEST_CHECK(nt != NULL);
    aron_set_theme_style(aron_tester_ctx(nt), ARON_STYLE_OCEAN);
    for (int f = 0; f < 4; ++f) {
        aron_tester_render(nt);
    }
    AronRect card_rc = {0}, combo_rc = {0};
    TEST_CHECK(aron_tester_get_rect(nt, "ov_hero", &card_rc));
    TEST_CHECK(aron_tester_get_rect(nt, "tb_combo", &combo_rc));
    TEST_CHECK(combo_rc.x >= card_rc.x && (combo_rc.x + combo_rc.w) <= (card_rc.x + card_rc.w));
    TEST_CHECK(aron_tester_save_png(nt, "test_artifacts/gallery_narrow.png"));
    aron_tester_destroy(nt);
}

int main(void) {
    test_types_and_geometry();
    test_arena_hash_and_utf8();
    test_theme_anim_and_cmdlist();
    test_state_gc_and_flexbox_layout();
    test_win32_nchittest_and_system_theme_fallback();
    test_dwrite_utf8_metrics_and_warp_backend_png();
    test_ctx_relayout_guard_and_headless_tester();
    test_chrome_nav_tabs_and_display_widgets();
    test_inputs_and_textbox_utf8_editing();
    test_scroll_virtual_list_combo_modal_toast();
    test_gallery_snapshot_light_and_dark();
    printf("All Task 1-10 tests passed.\n");
    return 0;
}
