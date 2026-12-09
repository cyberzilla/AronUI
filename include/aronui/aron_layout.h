#ifndef ARONUI_ARON_LAYOUT_H
#define ARONUI_ARON_LAYOUT_H

#include "aronui/aron_types.h"

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    ARON_DIR_COL = 0,
    ARON_DIR_ROW = 1
} AronDir;

typedef enum {
    ARON_SIZE_FIT = 0,
    ARON_SIZE_GROW = 1,
    ARON_SIZE_FIXED = 2,
    ARON_SIZE_PERCENT = 3
} AronSizeKind;

typedef struct AronSize {
    AronSizeKind kind;
    float value;
    float min;
    float max; /* <= 0.0f means unbounded */
} AronSize;

typedef enum {
    ARON_ALIGN_START = 0,
    ARON_ALIGN_CENTER,
    ARON_ALIGN_END,
    ARON_ALIGN_STRETCH
} AronAlign;

typedef enum {
    ARON_JUSTIFY_START = 0,
    ARON_JUSTIFY_CENTER,
    ARON_JUSTIFY_END,
    ARON_JUSTIFY_SPACE_BETWEEN
} AronJustify;

typedef struct AronBoxCfg {
    AronDir dir;
    AronSize width;
    AronSize height;
    AronInsets padding;
    float gap;
    AronAlign align;
    AronJustify justify;
    AronColor bg;
    AronColor border;
    float border_width;
    float radius;
    bool clip;
    bool scroll_y;
    bool shadow;
    const char *id;
} AronBoxCfg;

static inline AronSize aron_size_fit(void) {
    AronSize s = {ARON_SIZE_FIT, 0.0f, 0.0f, 0.0f};
    return s;
}

static inline AronSize aron_size_grow(float weight) {
    AronSize s = {ARON_SIZE_GROW, weight, 0.0f, 0.0f};
    return s;
}

static inline AronSize aron_size_fixed(float px) {
    AronSize s = {ARON_SIZE_FIXED, px, 0.0f, 0.0f};
    return s;
}

/* Fraction of parent inner space in [0.0f, 1.0f], e.g. 0.5f = 50%. */
static inline AronSize aron_size_pct(float pct) {
    AronSize s = {ARON_SIZE_PERCENT, pct, 0.0f, 0.0f};
    return s;
}

static inline AronInsets aron_pad_all(float all) {
    AronInsets p = {all, all, all, all};
    return p;
}

static inline AronInsets aron_pad_xy(float x, float y) {
    AronInsets p = {y, x, y, x};
    return p;
}

#define ARON_FIT()        aron_size_fit()
#define ARON_GROW(w)      aron_size_grow((w))
#define ARON_FIXED(px)    aron_size_fixed((px))
#define ARON_PCT(p)       aron_size_pct((p))
#define ARON_PAD(all)     aron_pad_all((all))
#define ARON_PAD_XY(x, y) aron_pad_xy((x), (y))

#ifdef __cplusplus
}
#endif

#endif /* ARONUI_ARON_LAYOUT_H */
