// SPDX-License-Identifier: MIT
#pragma once

#include <stdbool.h>
#include <stddef.h>

enum {
    BUTTON_THEME_LIGHT_BLUE = 0,
    BUTTON_THEME_SUNSET,
    BUTTON_THEME_MINT,
    BUTTON_THEME_VIOLET,
    BUTTON_THEME_ROSE,
    BUTTON_THEME_LIME,
    BUTTON_THEME_SILVER,
    BUTTON_THEME_EMBER,
    BUTTON_THEME_SKY,
    BUTTON_THEME_AURORA,
    BUTTON_THEME_POLAR, BUTTON_THEME_GOLD, BUTTON_THEME_LAGOON, BUTTON_THEME_ORCHID, BUTTON_THEME_CORAL,
    BUTTON_THEME_COUNT
};

#define DEFAULT_BUTTON_THEME BUTTON_THEME_LIGHT_BLUE

typedef struct {
    char default_install_path[256];
    char download_proxy[256];
    int button_theme;
    int list_view;
    int gallery_rows, list_rows;
    int file_layout;
    int launcher_layout,launcher_startup,launcher_columns;
    int games_view,library_layout;
    bool local_reports;
    bool games_enabled,launcher_enabled;
    char games_folder[512];
    int featured_rank; /* 0 activity, 1 stars, 2 downloads */
    int navigation_layout; /* 0 = Compact C, 1 = Top A, 2 = Dock B */
    bool ignore_sha;
    bool animations;
    bool wifi_auto, usb_auto, wifi_password;
    /* Last-read navigation state, restored on every launch. */
    char last_package[64];
    int last_category;
    int last_filter;
    int last_sort;
    bool last_sort_reverse;
    int last_selection;
    int last_scroll_page;
} AppSettings;

/// Loads settings.json, creating the default file when absent.
int settings_load(const char* path, AppSettings* settings, char* err, size_t err_size);
int settings_save(const char* path, const AppSettings* settings, char* err, size_t err_size);
int settings_valid_path(const char* path);
int settings_valid_proxy(const char* proxy);
