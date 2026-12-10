/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (JD-NEIN) */
#pragma once
#include "jdn.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct { int p; float v; } jn_set_t;            /* a parameter and its value; p -1 ends a list */
typedef struct { const char *name, *category; const jn_set_t *set; } jn_preset_t;
extern const jn_preset_t JN_PRESETS[];
extern const int JN_NPRESETS;                 /* INIT PATCH + three SIGNATURE sounds */
extern const jn_preset_t JN_LEGACY[];                /* the old bank (Legacy folder, MPC, tests) */
extern const int JN_NLEGACY;
void jn_legacy_values(int i, float *out);
void jn_preset_values(int i, float *out);               /* every parameter's value in factory patch i (JN_NPARAM) */

#ifdef __cplusplus
}
#endif
