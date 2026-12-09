#include "core/aron_internal.h"

#include <math.h>
#include <stddef.h>

static const float ARON_ANIM_SNAP_EPS = 0.001f;

float aron_anim_step(float cur, float target, float speed, float dt_sec, bool *active_out) {
    if (!isfinite(target)) {
        if (active_out != NULL) {
            *active_out = false;
        }
        return isfinite(cur) ? cur : 0.0f;
    }

    if (!isfinite(cur)) {
        if (active_out != NULL) {
            *active_out = false;
        }
        return target;
    }

    float diff = target - cur;
    if (fabsf(diff) <= ARON_ANIM_SNAP_EPS) {
        if (active_out != NULL) {
            *active_out = false;
        }
        return target;
    }

    if (!isfinite(dt_sec) || dt_sec < 0.0f) {
        if (active_out != NULL) {
            *active_out = false;
        }
        return cur;
    }

    if (dt_sec == 0.0f) {
        if (active_out != NULL) {
            *active_out = true;
        }
        return cur;
    }

    if (!isfinite(speed) || speed <= 0.0f) {
        if (active_out != NULL) {
            *active_out = false;
        }
        return target;
    }

    float exponent = -speed * dt_sec;
    float decay = (exponent < -80.0f) ? 0.0f : expf(exponent);
    float next = cur + diff * (1.0f - decay);

    if (!isfinite(next) || fabsf(target - next) <= ARON_ANIM_SNAP_EPS) {
        if (active_out != NULL) {
            *active_out = false;
        }
        return target;
    }

    if (active_out != NULL) {
        *active_out = true;
    }
    return next;
}
