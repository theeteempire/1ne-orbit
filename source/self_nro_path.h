#pragma once
#include <stdbool.h>
#include <strings.h>
static inline bool self_nro_path_matches(const char*path,const char*running){
 if(!path||!*path)return false;
 return (running&&*running&&!strcasecmp(path,running))||
   !strcasecmp(path,"sdmc:/switch/allnrostore/allnrostore.nro")||
   !strcasecmp(path,"sdmc:/switch/sw2store/sw2store.nro")||
   !strcasecmp(path,"sdmc:/switch/allnrostore.nro")||
   !strcasecmp(path,"sdmc:/switch/sw2store.nro");
}
