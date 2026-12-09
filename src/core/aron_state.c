#include "core/aron_internal.h"

#include <stdlib.h>
#include <string.h>

enum {
    ARON_STATE_MIN_CAP = 16,
    ARON_STATE_DEFAULT_CAP = 64
};

static size_t aron__state_round_pow2(size_t min_cap) {
    size_t cap = (size_t)ARON_STATE_MIN_CAP;
    while (cap < min_cap) {
        if (cap > SIZE_MAX / 2u) {
            return 0u;
        }
        cap *= 2u;
    }
    return cap;
}

static size_t aron__state_slot_index(AronId id, size_t cap) {
    uint64_t x = id;
    x ^= x >> 30;
    x *= 0xbf58476d1ce4e5b9ULL;
    x ^= x >> 27;
    x *= 0x94d049bb133111ebULL;
    x ^= x >> 31;
    return (size_t)(x & (uint64_t)(cap - 1u));
}

static bool aron__state_rehash(AronStateStore *store, size_t new_cap) {
    if (store == NULL || new_cap == 0u || (new_cap & (new_cap - 1u)) != 0u) {
        return false;
    }
    if (new_cap < store->count || new_cap > SIZE_MAX / sizeof(AronStateSlot)) {
        return false;
    }

    AronStateSlot *new_slots = (AronStateSlot *)calloc(new_cap, sizeof(AronStateSlot));
    if (new_slots == NULL) {
        return false;
    }

    size_t mask = new_cap - 1u;
    for (size_t i = 0u; i < store->cap; ++i) {
        if (store->slots[i].tag == ARON_STATE_SLOT_OCCUPIED) {
            size_t idx = aron__state_slot_index(store->slots[i].state.id, new_cap);
            while (new_slots[idx].tag == ARON_STATE_SLOT_OCCUPIED) {
                idx = (idx + 1u) & mask;
            }
            new_slots[idx] = store->slots[i];
        }
    }

    free(store->slots);
    store->slots = new_slots;
    store->cap = new_cap;
    store->tombstones = 0u;
    return true;
}

void aron_state_store_init(AronStateStore *store, size_t initial_cap) {
    if (store == NULL) {
        return;
    }
    store->slots = NULL;
    store->cap = 0u;
    store->count = 0u;
    store->tombstones = 0u;

    if (initial_cap > 0u) {
        size_t cap = aron__state_round_pow2(initial_cap);
        if (cap > 0u) {
            (void)aron__state_rehash(store, cap);
        }
    }
}

void aron_state_store_destroy(AronStateStore *store) {
    if (store == NULL) {
        return;
    }
    free(store->slots);
    store->slots = NULL;
    store->cap = 0u;
    store->count = 0u;
    store->tombstones = 0u;
}

static size_t aron__state_probe_find(const AronStateStore *store, AronId id) {
    if (store == NULL || store->slots == NULL || store->cap == 0u) {
        return SIZE_MAX;
    }
    size_t mask = store->cap - 1u;
    size_t idx = aron__state_slot_index(id, store->cap);
    for (size_t step = 0u; step < store->cap; ++step) {
        AronStateSlotTag tag = store->slots[idx].tag;
        if (tag == ARON_STATE_SLOT_EMPTY) {
            return SIZE_MAX;
        }
        if (tag == ARON_STATE_SLOT_OCCUPIED && store->slots[idx].state.id == id) {
            return idx;
        }
        idx = (idx + 1u) & mask;
    }
    return SIZE_MAX;
}

AronWidgetState *aron_state_find(AronStateStore *store, AronId id) {
    size_t idx = aron__state_probe_find(store, id);
    if (idx == SIZE_MAX) {
        return NULL;
    }
    return &store->slots[idx].state;
}

AronWidgetState *aron_state_get(AronStateStore *store, AronId id, uint64_t frame_idx, bool *is_new) {
    if (is_new != NULL) {
        *is_new = false;
    }
    if (store == NULL) {
        return NULL;
    }

    size_t first_tomb = SIZE_MAX;
    size_t empty_idx = SIZE_MAX;

    if (store->slots != NULL && store->cap > 0u) {
        size_t mask = store->cap - 1u;
        size_t idx = aron__state_slot_index(id, store->cap);
        for (size_t step = 0u; step < store->cap; ++step) {
            AronStateSlotTag tag = store->slots[idx].tag;
            if (tag == ARON_STATE_SLOT_EMPTY) {
                empty_idx = idx;
                break;
            }
            if (tag == ARON_STATE_SLOT_TOMBSTONE) {
                if (first_tomb == SIZE_MAX) {
                    first_tomb = idx;
                }
            } else if (store->slots[idx].state.id == id) {
                store->slots[idx].state.last_frame = frame_idx;
                if (is_new != NULL) {
                    *is_new = false;
                }
                return &store->slots[idx].state;
            }
            idx = (idx + 1u) & mask;
        }
    }

    /* Missing entry: insert into tombstone if available, else grow/rehash as needed. */
    size_t insert_idx = first_tomb;
    if (insert_idx == SIZE_MAX) {
        if (store->slots == NULL || store->cap == 0u) {
            if (!aron__state_rehash(store, (size_t)ARON_STATE_DEFAULT_CAP)) {
                return NULL;
            }
            empty_idx = SIZE_MAX;
        } else if ((store->count + store->tombstones + 1u) > (store->cap * 7u) / 10u) {
            size_t new_cap = store->cap;
            if (store->count * 2u >= store->cap) {
                if (store->cap > SIZE_MAX / 2u) {
                    return NULL;
                }
                new_cap = store->cap * 2u;
            }
            if (!aron__state_rehash(store, new_cap)) {
                return NULL;
            }
            empty_idx = SIZE_MAX;
        }

        if (empty_idx == SIZE_MAX) {
            size_t mask = store->cap - 1u;
            size_t idx = aron__state_slot_index(id, store->cap);
            for (size_t step = 0u; step < store->cap; ++step) {
                if (store->slots[idx].tag == ARON_STATE_SLOT_EMPTY) {
                    empty_idx = idx;
                    break;
                }
                idx = (idx + 1u) & mask;
            }
        }
        if (empty_idx == SIZE_MAX) {
            return NULL;
        }
        insert_idx = empty_idx;
    } else {
        store->tombstones--;
    }

    memset(&store->slots[insert_idx], 0, sizeof(AronStateSlot));
    store->slots[insert_idx].tag = ARON_STATE_SLOT_OCCUPIED;
    store->slots[insert_idx].state.id = id;
    store->slots[insert_idx].state.last_frame = frame_idx;
    store->count++;
    if (is_new != NULL) {
        *is_new = true;
    }
    return &store->slots[insert_idx].state;
}

void aron_state_gc(AronStateStore *store, uint64_t current_frame, uint64_t max_age) {
    if (store == NULL || store->slots == NULL || store->cap == 0u || store->count == 0u) {
        return;
    }

    for (size_t i = 0u; i < store->cap; ++i) {
        if (store->slots[i].tag == ARON_STATE_SLOT_OCCUPIED) {
            uint64_t last = store->slots[i].state.last_frame;
            if (current_frame > last && (current_frame - last) > max_age) {
                memset(&store->slots[i], 0, sizeof(AronStateSlot));
                store->slots[i].tag = ARON_STATE_SLOT_TOMBSTONE;
                store->count--;
                store->tombstones++;
            }
        }
    }

    if (store->count == 0u && store->tombstones > 0u) {
        memset(store->slots, 0, store->cap * sizeof(AronStateSlot));
        store->tombstones = 0u;
    } else if (store->tombstones > store->cap / 2u) {
        (void)aron__state_rehash(store, store->cap);
    }
}
