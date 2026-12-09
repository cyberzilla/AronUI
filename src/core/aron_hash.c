#include "core/aron_internal.h"

#include <string.h>

static const uint64_t ARON_FNV_OFFSET = 14695981039346656037ULL;
static const uint64_t ARON_FNV_PRIME  = 1099511628211ULL;

AronId aron_hash_bytes(AronId seed, const void *data, size_t len) {
    uint64_t h = (seed != 0u) ? seed : ARON_FNV_OFFSET;
    if (data == NULL || len == 0u) {
        return h;
    }
    const uint8_t *p = (const uint8_t *)data;
    for (size_t i = 0; i < len; ++i) {
        h ^= (uint64_t)p[i];
        h *= ARON_FNV_PRIME;
    }
    return h;
}

AronId aron_hash_cstr(AronId seed, const char *s) {
    if (s == NULL) {
        return aron_hash_bytes(seed, NULL, 0u);
    }
    return aron_hash_bytes(seed, s, strlen(s));
}

static size_t aron__utf8_expected_cont(uint8_t lead) {
    if ((lead & 0x80u) == 0x00u) {
        return 0u;
    }
    if ((lead & 0xE0u) == 0xC0u) {
        return 1u;
    }
    if ((lead & 0xF0u) == 0xE0u) {
        return 2u;
    }
    if ((lead & 0xF8u) == 0xF0u) {
        return 3u;
    }
    /* Unexpected continuation byte or invalid prefix: advance past up to 3 continuations. */
    return 3u;
}

size_t aron_utf8_next(const char *s, size_t len, size_t byte_pos) {
    if (s == NULL) {
        return 0u;
    }
    if (byte_pos >= len) {
        return len;
    }
    uint8_t lead = (uint8_t)s[byte_pos];
    size_t max_cont = aron__utf8_expected_cont(lead);
    size_t pos = byte_pos + 1u;
    size_t cont = 0u;
    while (pos < len && cont < max_cont && (((uint8_t)s[pos] & 0xC0u) == 0x80u)) {
        pos++;
        cont++;
    }
    return pos;
}

size_t aron_utf8_prev(const char *s, size_t byte_pos) {
    if (s == NULL || byte_pos == 0u) {
        return 0u;
    }
    size_t pos = byte_pos - 1u;
    while (pos > 0u && (((uint8_t)s[pos] & 0xC0u) == 0x80u) && ((byte_pos - pos) < 4u)) {
        pos--;
    }
    return pos;
}

bool aron_utf8_insert_capped(char *buf, size_t cap, size_t *caret, const char *ins, size_t ins_len) {
    if (buf == NULL || cap == 0u || caret == NULL || ins == NULL || ins_len == 0u) {
        return false;
    }

    const char *nul = (const char *)memchr(buf, '\0', cap);
    size_t cur_len;
    if (nul != NULL) {
        cur_len = (size_t)(nul - buf);
    } else {
        cur_len = cap - 1u;
        buf[cur_len] = '\0';
    }

    if (*caret > cur_len) {
        *caret = cur_len;
    }

    size_t avail = (cap - 1u) - cur_len;
    if (avail == 0u) {
        return false;
    }

    size_t accepted = 0u;
    while (accepted < ins_len) {
        size_t next = aron_utf8_next(ins, ins_len, accepted);
        size_t cp_len = next - accepted;
        if (cp_len == 0u || cp_len > (avail - accepted)) {
            break;
        }
        accepted = next;
    }

    if (accepted == 0u) {
        return false;
    }

    size_t tail_len = cur_len - *caret;
    memmove(buf + *caret + accepted, buf + *caret, tail_len);
    memcpy(buf + *caret, ins, accepted);
    buf[cur_len + accepted] = '\0';
    *caret += accepted;
    return true;
}
