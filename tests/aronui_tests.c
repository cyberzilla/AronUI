#include "aronui/aron_types.h"
#include "aronui/aron_theme.h"
#include "core/aron_internal.h"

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
                       light.text_primary, ARON_ALIGN_LEFT, false);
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
                       light.text_primary, ARON_ALIGN_CENTER, true);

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
                       dark.text_primary, ARON_ALIGN_RIGHT, false);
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

int main(void) {
    test_types_and_geometry();
    test_arena_hash_and_utf8();
    test_theme_anim_and_cmdlist();
    printf("All Task 1-2 tests passed.\n");
    return 0;
}
