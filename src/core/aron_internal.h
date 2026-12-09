#ifndef ARONUI_CORE_ARON_INTERNAL_H
#define ARONUI_CORE_ARON_INTERNAL_H

#include "aronui/aron_types.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct AronArenaChunk {
    struct AronArenaChunk *next;
    size_t cap;
    size_t used;
} AronArenaChunk;

typedef struct AronArena {
    AronArenaChunk *head;
    AronArenaChunk *current;
    size_t default_cap;
} AronArena;

void aron_arena_init(AronArena *a, size_t initial_cap);
void *aron_arena_alloc(AronArena *a, size_t size, size_t align);
char *aron_arena_strdup(AronArena *a, const char *s);
void aron_arena_reset(AronArena *a);
void aron_arena_destroy(AronArena *a);

AronId aron_hash_bytes(AronId seed, const void *data, size_t len);
AronId aron_hash_cstr(AronId seed, const char *s);

size_t aron_utf8_next(const char *s, size_t len, size_t byte_pos);
size_t aron_utf8_prev(const char *s, size_t byte_pos);
bool aron_utf8_insert_capped(char *buf, size_t cap, size_t *caret, const char *ins, size_t ins_len);

#ifdef __cplusplus
}
#endif

#endif /* ARONUI_CORE_ARON_INTERNAL_H */
