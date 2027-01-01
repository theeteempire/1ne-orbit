#include "engine_request.h"
#include <assert.h>
#include <stdlib.h>
int main(void){
 EngineRequest r={.version=ORBIT_ENGINE_ABI,.mode=ENGINE_DIRECT2};
 strcpy(r.game,"sdmc:/games/Example.nup");strcpy(r.menu,"sdmc:/switch/allnrostore.nro");
 assert(engine_request_valid(&r));assert(engine_request_write("/tmp/orbit-request-test",&r));
 EngineRequest b;assert(engine_request_read("/tmp/orbit-request-test",&b));assert(!memcmp(&r,&b,sizeof r));for(unsigned i=0;i<32;i++){
   r.mode=i%4;assert(engine_request_write("/tmp/orbit-request-test",&r));
   assert(engine_request_read("/tmp/orbit-request-test",&b));assert(b.mode==r.mode);assert(!memcmp(&r,&b,sizeof r));
 }
 remove("/tmp/orbit-request-test");
 strcpy(r.game,"sdmc:/games/../other.nup");assert(!engine_request_valid(&r));
 strcpy(r.game,"sdmc:/games/game.nup");r.loader_mb=64;assert(!engine_request_valid(&r));r.loader_mb=128;
 strcpy(r.language,"en-US");assert(engine_request_valid(&r));memset(r.language,'a',sizeof r.language);assert(!engine_request_valid(&r));
 strcpy(r.language,"en");strcpy(r.dlc[0],"https://example.test/a");assert(!engine_request_valid(&r));r.dlc[0][0]=0;
 r.mode=ENGINE_RESTORE;r.game[0]=0;assert(engine_request_valid(&r));r.mode=ENGINE_AUTO;assert(!engine_request_valid(&r));r.mode=ENGINE_INSPECT;strcpy(r.game,"sdmc:/games");assert(engine_request_valid(&r));r.mode=6;assert(!engine_request_valid(&r));return 0;
}
