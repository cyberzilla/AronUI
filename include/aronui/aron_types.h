#ifndef ARONUI_ARON_TYPES_H
#define ARONUI_ARON_TYPES_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint8_t r;
    uint8_t g;
    uint8_t b;
    uint8_t a;
} AronColor;

typedef struct {
    float x;
    float y;
} AronVec2;

typedef struct {
    float x;
    float y;
    float w;
    float h;
} AronRect;

typedef struct {
    float top;
    float right;
    float bottom;
    float left;
} AronInsets;

typedef uint64_t AronId;

typedef struct AronImage AronImage;

typedef enum {
    ARON_CURSOR_ARROW = 0,
    ARON_CURSOR_HAND,
    ARON_CURSOR_IBEAM,
    ARON_CURSOR_SIZE_WE,
    ARON_CURSOR_SIZE_NS
} AronCursor;

typedef enum {
    ARON_KEY_NONE = 0,
    ARON_KEY_TAB,
    ARON_KEY_ENTER,
    ARON_KEY_ESCAPE,
    ARON_KEY_BACKSPACE,
    ARON_KEY_DELETE,
    ARON_KEY_LEFT,
    ARON_KEY_RIGHT,
    ARON_KEY_UP,
    ARON_KEY_DOWN,
    ARON_KEY_HOME,
    ARON_KEY_END,
    ARON_KEY_SPACE,
    ARON_KEY_A,
    ARON_KEY_C,
    ARON_KEY_V,
    ARON_KEY_X
} AronKey;

enum {
    ARON_MOD_SHIFT = 1 << 0,
    ARON_MOD_CTRL  = 1 << 1,
    ARON_MOD_ALT   = 1 << 2
};

static inline AronColor aron_rgba(uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    AronColor c = {r, g, b, a};
    return c;
}

static inline AronColor aron_rgb(uint8_t r, uint8_t g, uint8_t b) {
    return aron_rgba(r, g, b, 255u);
}

static inline uint8_t aron__lerp_u8(uint8_t a, uint8_t b, float t) {
    float v = (float)a + ((float)b - (float)a) * t + 0.5f;
    if (v < 0.0f) {
        v = 0.0f;
    } else if (v > 255.0f) {
        v = 255.0f;
    }
    return (uint8_t)v;
}

static inline AronColor aron_color_lerp(AronColor a, AronColor b, float t) {
    if (!(t > 0.0f)) {
        t = 0.0f;
    } else if (t > 1.0f) {
        t = 1.0f;
    }
    return aron_rgba(
        aron__lerp_u8(a.r, b.r, t),
        aron__lerp_u8(a.g, b.g, t),
        aron__lerp_u8(a.b, b.b, t),
        aron__lerp_u8(a.a, b.a, t)
    );
}

static inline bool aron_rect_contains(AronRect r, AronVec2 pt) {
    if (r.w <= 0.0f || r.h <= 0.0f) {
        return false;
    }
    return pt.x >= r.x && pt.x < (r.x + r.w) &&
           pt.y >= r.y && pt.y < (r.y + r.h);
}

static inline bool aron__is_nan_f(float v) {
    return !(v >= 0.0f || v < 0.0f);
}

static inline AronRect aron_rect_intersect(AronRect a, AronRect b) {
    if (aron__is_nan_f(a.x) || aron__is_nan_f(a.y) ||
        aron__is_nan_f(b.x) || aron__is_nan_f(b.y) ||
        !(a.w > 0.0f && a.h > 0.0f && b.w > 0.0f && b.h > 0.0f)) {
        AronRect empty = {0.0f, 0.0f, 0.0f, 0.0f};
        return empty;
    }

    float ax1 = a.x + a.w;
    float ay1 = a.y + a.h;
    float bx1 = b.x + b.w;
    float by1 = b.y + b.h;

    float x0 = (a.x > b.x) ? a.x : b.x;
    float y0 = (a.y > b.y) ? a.y : b.y;
    float x1 = (ax1 < bx1) ? ax1 : bx1;
    float y1 = (ay1 < by1) ? ay1 : by1;

    if (!(x1 > x0 && y1 > y0)) {
        AronRect empty = {0.0f, 0.0f, 0.0f, 0.0f};
        return empty;
    }
    AronRect out = {x0, y0, x1 - x0, y1 - y0};
    return out;
}

#ifdef __cplusplus
}
#endif

#endif /* ARONUI_ARON_TYPES_H */
