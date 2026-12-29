#pragma once
#include <string.h>
/* Directions are always relative to the Switch's SD card. */
enum { HISTORY_ALL, HISTORY_TO_SD, HISTORY_TO_PC };
static inline int history_usb_direction(const char *line) {
    if (strstr(line,"<- PC   ") || strstr(line,"USB <-  ")) return HISTORY_TO_SD;
    if (strstr(line,"-> PC   ") || strstr(line,"USB ->  ")) return HISTORY_TO_PC;
    return HISTORY_ALL;
}
static inline int history_wifi_direction(int upload) {
    return upload ? HISTORY_TO_SD : HISTORY_TO_PC;
}
static inline int history_matches(int filter, int direction) {
    return filter == HISTORY_ALL || filter == direction;
}
static inline const char *history_direction_label(int direction) {
    return direction == HISTORY_TO_SD ? "Upload / To SD" :
           direction == HISTORY_TO_PC ? "Download / To PC" : "Event";
}
