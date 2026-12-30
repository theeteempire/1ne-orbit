#pragma once
#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>
#define GAME_MAX 256
#define GAME_PATH 512
#define GAME_ART_MAX (4u*1024u*1024u)
typedef struct {
 char title[256], path[GAME_PATH], cover[GAME_PATH];
 int type;
 uint64_t title_id, art_offset;
 uint32_t art_size;
} GameEntry;
typedef struct { GameEntry entries[GAME_MAX]; size_t count; bool truncated; } GameLibrary;
bool games_path_valid(const char *path);
int games_scan(GameLibrary *lib,const char *folder);
/* Caller owns the returned bytes. Only bounded image data is loaded. */
unsigned char *games_embedded_art(const GameEntry *entry,size_t *size);

/* NUP title-ID platform. Unknown containers are never guessed. */
int games_platform(const GameEntry* entry);
