// SPDX-License-Identifier: MIT
#pragma once
#include "manifest.h"
#include <stdbool.h>
#include <stddef.h>

typedef struct {
    const char *name, *repo, *version, *asset, *url, *sha256;
    const char *main_file;
    unsigned long long size, unpacked;
    size_t files;
    bool switch_only;
} BundleSpec;

/* Only reviewed immutable releases are executable by the full-package route.
 * Catalog local_only remains set so older clients cannot extract them directly. */
const BundleSpec *bundle_for(const HbPackage *p);
/* Apply an already verified/extracted tree to SD. Existing differing files
 * (including boot/runtime files) cause a preflight conflict, not an overwrite.
 * On normal I/O failure remove only files/dirs created by this invocation. */
typedef void (*BundleProgress)(size_t current, size_t total, const char *relative, void *user);
int bundle_apply(const BundleSpec *spec, const char *stage, const char *root,
                 char *error, size_t error_size, BundleProgress progress, void *user);
