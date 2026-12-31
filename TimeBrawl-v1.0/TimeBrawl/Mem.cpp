// Small memset and memcpy. The C library's versions are fast but big
// (about 350 bytes together); these copy a word at a time when they can,
// which is plenty for clearing the screen and copying packets.
#include <stdint.h>
#include <stddef.h>

extern "C" __attribute__((optimize("no-tree-loop-distribute-patterns"))) void *memset(void *d, int c, size_t n) {
    uint8_t *p = (uint8_t *)d;
    if (!(((uintptr_t)p | n) & 3)) {
        uint32_t w = (uint8_t)c * 0x01010101u;
        for (uint32_t *q = (uint32_t *)p; n; n -= 4) *q++ = w;
        return d;
    }
    while (n--) *p++ = (uint8_t)c;
    return d;
}

extern "C" __attribute__((optimize("no-tree-loop-distribute-patterns"))) void *memcpy(void *d, const void *s, size_t n) {
    uint8_t *p = (uint8_t *)d;
    const uint8_t *q = (const uint8_t *)s;
    if (!(((uintptr_t)p | (uintptr_t)q | n) & 3)) {
        uint32_t *a = (uint32_t *)p;
        const uint32_t *b = (const uint32_t *)q;
        for (; n; n -= 4) *a++ = *b++;
        return d;
    }
    while (n--) *p++ = *q++;
    return d;
}
