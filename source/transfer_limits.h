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

/* A speed column is a fixed-range function of one measurement, independent
 * of the other samples or sliding-window peak. Values above range saturate. */
static inline int transfer_chart_height(double bps,bool usb,int height){
    const double ceiling=usb?512000000.:128000000.;
    if(!(bps>0)||height<=0)return 0;
    if(bps>=ceiling)return height;
    return (int)(height*bps/ceiling);
}
