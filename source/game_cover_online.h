#pragma once
#include <stddef.h>
#include "game_library.h"
int game_cover_key_valid(const char *key);
int game_cover_fetch(const GameEntry* game,const char* root,const char* key,char* out,size_t out_size,char* err,size_t err_size);
