#pragma once
#include <stddef.h>
#include <stdbool.h>
#define GAME_MAX 256
#define GAME_PATH 512
typedef struct { char title[256], path[GAME_PATH], cover[GAME_PATH]; int type; } GameEntry;
typedef struct { GameEntry entries[GAME_MAX]; size_t count; bool truncated; } GameLibrary;
bool games_path_valid(const char *path);
int games_scan(GameLibrary *lib,const char *folder);
