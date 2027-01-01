#pragma once
/* UI descriptors only: active view is rendered, never a hidden layout. */
typedef struct { const char *name; int cols,pitch; int horizontal; } OrbitLayout;
#define LAUNCHER_LAYOUT_COUNT 7
#define GAME_LAYOUT_COUNT 8
#define LIBRARY_LAYOUT_COUNT 6
static const OrbitLayout orbit_launcher_layouts[LAUNCHER_LAYOUT_COUNT]={
 {"Orbit Compact",0,211,0},{"Orbit Shelf",1,218,1},{"Orbit Flow",1,218,1},
 {"Orbit Focus",1,58,0},{"Orbit Rows",1,52,0},{"Orbit Poster Wall",4,211,0},{"Orbit Split",1,58,0}
};
static const OrbitLayout orbit_game_layouts[GAME_LAYOUT_COUNT]={
 {"Cover Strip",1,225,1},{"Compact List",1,72,0},{"Poster Grid",5,193,0},
 {"Focus Cover + List",1,64,0},{"Libretto Cards",2,96,0},
 {"3D Box Flow",1,208,1},{"3D Box Shelf",1,208,1},{"3D Box Gallery",5,195,0}
};
static const char* const orbit_library_layouts[LIBRARY_LAYOUT_COUNT]={
 "Orbit Grid 3","Orbit List 6","Orbit Detail Split","Orbit Compact Rows","Orbit Featured + Rail","Orbit Tile Mosaic"
};
