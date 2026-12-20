/* Freestanding C compilers can emit calls for initialization and struct copies. */
#include <stddef.h>
#include <stdint.h>

void *memset(void *dest, int byte, size_t n) {
    unsigned char *out = dest;
    while (n--) *out++ = (unsigned char)byte;
    return dest;
}

void *memcpy(void *dest, const void *src, size_t n) {
    unsigned char *out = dest;
    const unsigned char *in = src;
    while (n--) *out++ = *in++;
    return dest;
}

void *memmove(void *dest, const void *src, size_t n) {
    if ((uintptr_t)dest <= (uintptr_t)src) return memcpy(dest, src, n);
    unsigned char *out = dest;
    const unsigned char *in = src;
    while (n) {
        --n;
        out[n] = in[n];
    }
    return dest;
}

int memcmp(const void *lhs, const void *rhs, size_t n) {
    const unsigned char *a = lhs, *b = rhs;
    for (size_t i = 0; i < n; ++i)
        if (a[i] != b[i]) return (int)a[i] - (int)b[i];
    return 0;
}
