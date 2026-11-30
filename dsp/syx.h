/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (JD-NEIN) */
/* Reading a JD-990's patches from its System Exclusive data (a .syx file, as a librarian or a MIDI recorder saves
 * the bulk dump): the Roland DT1 messages for the JD-990 (model 57H) put together by their addresses, and every patch
 * found in them - the patch temporary area, the seven performance parts' temporary patches, the 64 internal and the
 * 64 card patches - turned into JD-NEIN's parameters. The waves become JD-NEIN's nearest ones (JD-NEIN makes its
 * own instead of playing the JD's samples), so an imported patch comes close to the original, not identical. */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "jdn.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    char name[17];                         /* the patch's name, as the JD shows it (trailing spaces cut) */
    char where[8];                         /* where it lay: "TEMP", "PART 3", "I-11", "C-88" */
    float v[JN_NPARAM];                    /* every JD-NEIN parameter */
} jn_syx_patch_t;

/* the patches in data (n bytes of SysEx, any number of messages); at most max of them into out; the count found.
   (Messages for other instruments, broken ones and ones with a wrong checksum are passed over.) */
int jn_syx_read(const uint8_t *data, size_t n, jn_syx_patch_t *out, int max);

/* one JD-990 patch (its 486 bytes, as at its address) into JD-NEIN's parameters */
void jn_syx_patch(const uint8_t *p, float *v);

#ifdef __cplusplus
}
#endif
