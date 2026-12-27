#pragma once
#include <stdbool.h>
#include <stdint.h>
/* SD native offsets are signed 64-bit. Reject signs, suffixes and overflow. */
static inline bool transfer_u63(const char* s, uint64_t* out) {
    uint64_t n=0;
    if (!s || !*s || !out) return false;
    for (;*s;++s) {
        if (*s<'0' || *s>'9') return false;
        unsigned d=(unsigned)(*s-'0');
        if (n>((uint64_t)INT64_MAX-d)/10) return false;
        n=n*10+d;
    }
    *out=n;return true;
}
