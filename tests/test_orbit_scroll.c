#include "orbit_scroll.h"
#include <assert.h>
#include <stdio.h>
int main(void){
 OrbitScroll s={0};
 os_config(&s,7,0,2110,422,0,211);
 os_drag(&s,-95,16);assert(s.pos==95&&s.selected==0&&s.dragging);
 os_config(&s,7,0,2110,422,0,211);assert(s.pos==95);
 for(int i=0;i<120;i++)os_tick(&s,16,false,true);
 assert(s.pos>95&&s.opacity==0&&s.selected==0);
 os_config(&s,7,0,2110,422,9,211);
 for(int i=0;i<100;i++)os_tick(&s,16,false,true);
 assert(s.pos==1688&&s.selected==9);
 os_drag(&s,-1000,16);assert(s.pos==1688);os_tick(&s,16,false,false);
 os_config(&s,6,0,2250,1118,0,225);assert(s.pos==0&&s.selected==0);
 os_drag(&s,-9000,16);assert(s.pos==1132);
 os_config(&s,6,0,225,1118,0,225);assert(s.pos==0&&os_max(&s)==0);
 os_config(&s,7,0,2000,400,0,100);os_drag(&s,40,16);assert(!os_refresh_release(&s));os_drag(&s,80,16);assert(os_refresh_release(&s));assert(!os_refresh_release(&s));
 puts("Orbit pixel scrolling: drag independent of focus, fling, clamp, fade, page reset PASS");
}
