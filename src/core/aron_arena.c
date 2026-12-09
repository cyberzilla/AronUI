#include "core/aron_internal.h"

#include <stdlib.h>
#include <string.h>

enum {
    ARON_ARENA_DEFAULT_CAP = 4096
};

static size_t aron__arena_header_size(void) {
    const size_t align = 16u;
    return (sizeof(AronArenaChunk) + (align - 1u)) & ~(align - 1u);
}

static uint8_t *aron__chunk_data(AronArenaChunk *chunk) {
    return (uint8_t *)chunk + aron__arena_header_size();
}

static AronArenaChunk *aron__chunk_create(size_t cap) {
    size_t header = aron__arena_header_size();
    if (cap > SIZE_MAX - header) {
        return NULL;
    }
    AronArenaChunk *chunk = (AronArenaChunk *)malloc(header + cap);
    if (chunk == NULL) {
        return NULL;
    }
    chunk->next = NULL;
    chunk->cap = cap;
    chunk->used = 0;
    return chunk;
}

static void *aron__chunk_try_alloc(AronArenaChunk *chunk, size_t size, size_t align) {
    uint8_t *base = aron__chunk_data(chunk);
    uintptr_t cur = (uintptr_t)(base + chunk->used);
    uintptr_t mask = (uintptr_t)(align - 1u);
    if (cur > UINTPTR_MAX - mask) {
        return NULL;
    }
    uintptr_t aligned = (cur + mask) & ~mask;
    size_t pad = (size_t)(aligned - cur);
    if (pad > chunk->cap - chunk->used) {
        return NULL;
    }
    if (size > chunk->cap - chunk->used - pad) {
        return NULL;
    }
    chunk->used += pad + size;
    return (void *)aligned;
}

void aron_arena_init(AronArena *a, size_t initial_cap) {
    if (a == NULL) {
        return;
    }
    a->head = NULL;
    a->current = NULL;
    a->default_cap = (initial_cap > 0u) ? initial_cap : (size_t)ARON_ARENA_DEFAULT_CAP;
}

void *aron_arena_alloc(AronArena *a, size_t size, size_t align) {
    if (a == NULL || size == 0u) {
        return NULL;
    }
    if (align == 0u) {
        align = sizeof(void *);
    }
    if ((align & (align - 1u)) != 0u) {
        return NULL;
    }
    if (a->default_cap == 0u) {
        a->default_cap = (size_t)ARON_ARENA_DEFAULT_CAP;
    }

    /* Try current chunk and any pre-existing next chunks retained across reset. */
    if (a->current != NULL) {
        AronArenaChunk *c = a->current;
        for (;;) {
            void *ptr = aron__chunk_try_alloc(c, size, align);
            if (ptr != NULL) {
                a->current = c;
                return ptr;
            }
            if (c->next == NULL) {
                a->current = c;
                break;
            }
            c = c->next;
        }
    }

    if (size > SIZE_MAX - (align - 1u)) {
        return NULL;
    }
    size_t needed = size + (align - 1u);
    size_t cap = (a->default_cap > needed) ? a->default_cap : needed;

    AronArenaChunk *chunk = aron__chunk_create(cap);
    if (chunk == NULL) {
        return NULL;
    }

    if (a->head == NULL) {
        a->head = chunk;
    } else if (a->current != NULL) {
        a->current->next = chunk;
    }
    a->current = chunk;

    return aron__chunk_try_alloc(chunk, size, align);
}

char *aron_arena_strdup(AronArena *a, const char *s) {
    if (a == NULL || s == NULL) {
        return NULL;
    }
    size_t len = strlen(s);
    if (len > SIZE_MAX - 1u) {
        return NULL;
    }
    char *copy = (char *)aron_arena_alloc(a, len + 1u, 1u);
    if (copy == NULL) {
        return NULL;
    }
    memcpy(copy, s, len + 1u);
    return copy;
}

void aron_arena_reset(AronArena *a) {
    if (a == NULL) {
        return;
    }
    for (AronArenaChunk *c = a->head; c != NULL; c = c->next) {
        c->used = 0;
    }
    a->current = a->head;
}

void aron_arena_destroy(AronArena *a) {
    if (a == NULL) {
        return;
    }
    AronArenaChunk *c = a->head;
    while (c != NULL) {
        AronArenaChunk *next = c->next;
        free(c);
        c = next;
    }
    a->head = NULL;
    a->current = NULL;
    a->default_cap = 0;
}
