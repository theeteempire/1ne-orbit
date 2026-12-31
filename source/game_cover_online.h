#pragma once
#include <stddef.h>
#include "game_library.h"
int game_cover_key_valid(const char *key);
int game_cover_fetch(const GameEntry* game,const char* root,const char* key,char* out,size_t out_size,char* err,size_t err_size);
int game_cover_box_fetch(const GameEntry*g,const char*root,char*out,size_t out_n,char*err,size_t err_n);
int game_cover_box_preview(const GameEntry*g,const char*root,char*out,size_t out_n,char*err,size_t err_n);
#define GAME_COVER_SUGGESTIONS 4
typedef struct {char title[256],url[1024],preview[GAME_PATH];} CoverSuggestion;
typedef struct {CoverSuggestion items[GAME_COVER_SUGGESTIONS];int count;} CoverSuggestions;
/* Search is user-initiated. Candidate titles may be approximate; no automatic
 * assignment is made. Previews are bounded, temporary files. */
int game_cover_suggest(const GameEntry* game,const char* root,const char* key,CoverSuggestions* set,char*err,size_t err_n);
void game_cover_suggestions_clear(CoverSuggestions*set);
int game_cover_choose(const GameEntry*game,const char*root,const CoverSuggestion*item,char*out,size_t out_n,char*err,size_t err_n);
