#pragma once
#include "game_library.h"
#include <stdbool.h>
#include <string.h>
#include <stdint.h>
#include <sys/stat.h>
typedef struct {char source[GAME_PATH];uint64_t size,mtime,offset,art_size;bool valid;} GameArtIdentity;
static inline GameArtIdentity game_art_identity(const char*source, uint64_t offset,uint64_t art_size){
 GameArtIdentity a={0};struct stat st;
 if(!source||strlen(source)>=sizeof a.source||stat(source,&st)||!S_ISREG(st.st_mode))return a;
 strcpy(a.source,source);a.size=(uint64_t)st.st_size;a.mtime=(uint64_t)st.st_mtime;a.offset=offset;a.art_size=art_size;a.valid=true;return a;
}
static inline bool game_art_same(const GameArtIdentity*a,const GameArtIdentity*b){
 return a->valid&&b->valid&&a->size==b->size&&a->mtime==b->mtime&&a->offset==b->offset&&a->art_size==b->art_size&&!strcmp(a->source,b->source);
}
