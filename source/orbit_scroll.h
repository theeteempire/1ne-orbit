#ifndef ORBIT_SCROLL_H
#define ORBIT_SCROLL_H
#include <math.h>
#include <stdbool.h>
#include <stddef.h>
typedef struct {float pos,target,velocity,opacity,pull,pull_vis;int page,layout,viewport,total,selected,pitch;bool dragging,refreshing,refresh_armed;} OrbitScroll;
static inline float os_clamp(float x,float low,float high){return x<low?low:x>high?high:x;}
static inline float os_max(const OrbitScroll*s){return s->total>s->viewport?s->total-s->viewport:0;}
static inline void os_config(OrbitScroll*s,int page,int layout,int total,int viewport,int selected,int pitch){
    if(s->page!=page||s->layout!=layout||s->viewport!=viewport)*s=(OrbitScroll){.page=page,.layout=layout,.viewport=viewport,.total=total,.selected=-1};
    s->pitch=pitch;s->total=total;s->pos=os_clamp(s->pos,0,os_max(s));s->target=os_clamp(s->target,0,os_max(s));
    if(s->selected!=selected&&!s->dragging){
        float at=selected*pitch;s->selected=selected;
        if(at<s->target)s->target=at;
        else if(at+pitch>s->target+viewport)s->target=at+pitch-viewport;
        s->target=os_clamp(s->target,0,os_max(s));s->velocity=0;s->opacity=1;
    }
}
static inline void os_drag(OrbitScroll*s,float delta,float dt){
    s->dragging=true;s->opacity=1;
    /* Only the leading edge can arm refresh; reversing reduces overscroll
       before list movement. Resistance increases as the user pulls further. */
    if(s->pull>0&&delta<0){float consumed=fminf(s->pull,-delta);s->pull-=consumed;delta+=consumed;}
    float raw=s->pos-delta;
    if(raw<0&&!s->refreshing)s->pull=os_clamp(s->pull-raw,0,240);
    else if(raw>0)s->pull=0;
    s->pull_vis=86.f*(1.f-expf(-s->pull/82.f));
    s->refresh_armed=!s->refreshing&&s->pull>=72;
    s->pos=os_clamp(raw,0,os_max(s));s->target=s->pos;
    float v=os_clamp(-delta/fmaxf(dt,1),-2.6f,2.6f);
    s->velocity=s->pull>0?0:s->velocity*.55f+v*.45f;
}
static inline bool os_refresh_release(OrbitScroll*s){
    bool fire=s->dragging&&s->refresh_armed&&!s->refreshing;
    s->pull=0;s->refresh_armed=false;
    if(fire){s->refreshing=true;s->velocity=0;s->target=s->pos;}
    return fire;
}
static inline void os_refresh_finish(OrbitScroll*s){s->refreshing=false;}
static inline const char*os_refresh_label(const OrbitScroll*s){
    if(s->refreshing)return "Refreshing...";
    if(s->refresh_armed)return "Release to refresh";
    return s->pull_vis>=8?"Pull to refresh":NULL;
}
static inline bool os_tick(OrbitScroll*s,float dt,bool touching,bool motion){
    dt=os_clamp(dt,1,35);
    float old=s->pos,alpha=s->opacity,pull=s->pull_vis;
    if(!touching){
        if(s->dragging){s->dragging=false;s->target=os_clamp(s->pos+(motion?s->velocity*180:0),0,os_max(s));if(s->pitch>0)s->target=os_clamp(roundf(s->target/s->pitch)*s->pitch,0,os_max(s));s->velocity=0;s->pull=0;s->refresh_armed=false;}
        float k=motion?1-expf(-dt/100.f):1;
        s->pos+=(s->target-s->pos)*k;
        s->pull_vis+=(0-s->pull_vis)*k;
        if(s->pull_vis<.35f)s->pull_vis=0;
        if(fabsf(s->target-s->pos)<.35f)s->pos=s->target;
        if(fabsf(s->target-s->pos)>.4f)s->opacity=1;
        else s->opacity=fmaxf(0,s->opacity-dt/650);
    }
    return fabsf(old-s->pos)>.05f||fabsf(alpha-s->opacity)>.003f||fabsf(pull-s->pull_vis)>.05f;
}
#endif
