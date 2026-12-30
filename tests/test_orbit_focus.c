#include "orbit_focus.h"
#include <assert.h>
#include <stdio.h>
int main(void){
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
