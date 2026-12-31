#ifndef ORBIT_SCROLL_H
#define ORBIT_SCROLL_H
#include <math.h>
#include <stdbool.h>
typedef struct {float pos, target, velocity, opacity, pull; int page,layout,viewport,total,selected; bool dragging;} OrbitScroll;
static inline float os_clamp(float x,float low,float high){return x<low?low:x>high?high:x;}
static inline float os_max(const OrbitScroll*s){return s->total>s->viewport?s->total-s->viewport:0;}
static inline void os_config(OrbitScroll*s,int page,int layout,int total,int viewport,int selected,int pitch){
    if(s->page!=page||s->layout!=layout||s->viewport!=viewport){
        *s=(OrbitScroll){.page=page,.layout=layout,.viewport=viewport,.total=total,.selected=-1};
    }
    s->total=total;
    s->pos=os_clamp(s->pos,0,os_max(s));s->target=os_clamp(s->target,0,os_max(s));
    if(s->selected!=selected&&!s->dragging){
        float at=selected*pitch;s->selected=selected;
        if(at<s->target)s->target=at;
        else if(at+pitch>s->target+viewport)s->target=at+pitch-viewport;
        s->target=os_clamp(s->target,0,os_max(s));s->velocity=0;s->opacity=1;
    }
}
static inline void os_drag(OrbitScroll*s,float delta,float dt){
    s->dragging=true;s->opacity=1;
    float raw=s->pos-delta;
    if(raw<0)s->pull=os_clamp(s->pull-raw,0,120);
    else if(raw>os_max(s))s->pull=os_clamp(s->pull+raw-os_max(s),0,120);
    else s->pull=0;
    s->pos=os_clamp(raw,0,os_max(s));s->target=s->pos;
    float v=os_clamp(-delta/fmaxf(dt,1),-2.6f,2.6f);
    s->velocity=s->velocity*.55f+v*.45f;
}
static inline bool os_refresh_release(OrbitScroll*s){bool refresh=s->dragging&&s->pull>=72;s->pull=0;if(refresh){s->velocity=0;s->target=s->pos;}return refresh;}
static inline bool os_tick(OrbitScroll*s,float dt,bool touching,bool motion){
    dt=os_clamp(dt,1,35);
    float old=s->pos,alpha=s->opacity;
    if(!touching){
        if(s->dragging){s->dragging=false;s->target=os_clamp(s->pos+(motion?s->velocity*115:0),0,os_max(s));s->velocity=0;}
        float k=motion?1-expf(-dt/65.f):1;
        s->pos+=(s->target-s->pos)*k;
        if(fabsf(s->target-s->pos)<.35f)s->pos=s->target;
        if(fabsf(s->target-s->pos)>.4f)s->opacity=1;
        else s->opacity=fmaxf(0,s->opacity-dt/650);
    }
    return fabsf(old-s->pos)>.05f||fabsf(alpha-s->opacity)>.003f;
}
#endif
