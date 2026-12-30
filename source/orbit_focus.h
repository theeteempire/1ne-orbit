#ifndef ORBIT_FOCUS_H
#define ORBIT_FOCUS_H
/* Directional selection in logical canvas coordinates. Prefer alignment on
 * the requested axis; never jump backwards or activate a hidden control. */
typedef struct { int x,y,w,h; } OrbitFocusRect;
static inline int orbit_focus_pick(const OrbitFocusRect *r,int n,int from,int dx,int dy) {
    if(n<=0) return -1;
    if(from<0||from>=n) return 0;
    int best=-1;
    long long best_score=0;
    const int cx=2*r[from].x+r[from].w,cy=2*r[from].y+r[from].h;
    for(int i=0;i<n;i++){
        if(i==from) continue;
        int x=2*r[i].x+r[i].w-cx,y=2*r[i].y+r[i].h-cy;
        int along=dx?x*dx:y*dy,across=dx?y:x;
        if(along<=0) continue;
        if(across<0) across=-across;
        long long score=(long long)along*along+3LL*across*across;
        if(best<0||score<best_score){best=i;best_score=score;}
    }
    return best<0?from:best;
}
#endif
