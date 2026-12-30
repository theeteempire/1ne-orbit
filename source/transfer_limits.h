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

/* Fixed time-series ring: every committed column preserves its raw height. */
#define WIFI_GRAPH_SLOTS 60
typedef struct {double value[WIFI_GRAPH_SLOTS];unsigned head,count;uint64_t bytes,tick;} WifiGraph;
static inline bool wifi_graph_sample(WifiGraph*g,uint64_t total,uint64_t now,uint64_t hz){
    if(!hz)return false;
    if(!g->tick||total<g->bytes||now<g->tick){g->tick=now;g->bytes=total;return false;}
    if(now-g->tick<hz)return false;
    double bps=(double)(total-g->bytes)*hz/(now-g->tick);
    g->value[g->head]=bps;g->head=(g->head+1)%WIFI_GRAPH_SLOTS;
    if(g->count<WIFI_GRAPH_SLOTS)g->count++;
    g->bytes=total;g->tick=now;return true;
}
static inline double wifi_graph_at(const WifiGraph*g,unsigned index){
    return index<g->count?g->value[(g->head+WIFI_GRAPH_SLOTS-g->count+index)%WIFI_GRAPH_SLOTS]:0;
}
