#include "orbit_focus.h"
#include "orbit_navigation.h"
#include <assert.h>
#include <stdio.h>
int main(void){
    int order[]={7,0,1,2,4,10,3};
    for(int i=0;i<7;i++){
        assert(orbit_next_page(order[i],1)==order[(i+1)%7]);
        assert(orbit_next_page(order[i],-1)==order[(i+6)%7]);
    }
    for(int i=0;i<12;i++){
        assert(orbit_filter_move(i,1,0)==(i^1));
        assert(orbit_filter_move(i,0,1)==(i+2)%12);
        assert(orbit_filter_move(i,0,-1)==(i+10)%12);
    }
    const OrbitFocusRect r[]={{14,134,62,55},{14,210,62,55},{124,278,364,82},{501,278,364,82},{878,278,364,82},{124,370,364,82},{501,370,364,82},{878,370,364,82},{426,296,60,46},{898,22,52,48}};
    assert(orbit_focus_pick(r,10,2,1,0)==8);
    assert(orbit_focus_pick(r,10,8,1,0)==3);
    assert(orbit_focus_pick(r,10,3,0,1)==6);
    assert(orbit_focus_pick(r,10,0,0,1)==1);
    assert(orbit_focus_pick(r,10,0,-1,0)==0);
    assert(orbit_focus_pick(r,10,4,0,-1)==9);
    assert(orbit_focus_pick(r,10,-1,1,0)==0);
    assert(orbit_focus_pick(r,0,-1,1,0)==-1);
    puts("PASS: Orbit controller spatial focus");
}
