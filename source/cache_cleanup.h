// SPDX-License-Identifier: MIT
#pragma once
#include <stdint.h>
/* Clean only app-owned generated cache files. Returns 0 on success; a
 * nonzero result leaves the update marker uncommitted so cleanup can retry. */
int cache_cleanup(const char *data_root, const char *version, uint64_t *freed);
