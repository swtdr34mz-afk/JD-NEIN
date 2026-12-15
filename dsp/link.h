/* TONE LINK (like the JD-08's link): several tones selected, an edit on one of them goes to all of them.
   The link is a bit mask of tones (bit t = tone t); with fewer than two tones it does nothing. The tone switch (TP_ON)
   is never linked: each tone keeps its own on/off. */
#pragma once
#include "jdn.h"

/* the parameters that follow parameter i (a tone's), written into out; returns how many */
static inline int jn_link_targets(int mask, int i, int out[JN_NTONE])
{
    int n = 0, bits = 0;
    for (int t = 0; t < JN_NTONE; t++) bits += (mask >> t) & 1;
    if (bits < 2 || i < 0 || i >= TP(JN_NTONE, 0)) return 0;
    const int t0 = i / TP_COUNT, p = i % TP_COUNT;
    if (p == TP_ON || !((mask >> t0) & 1)) return 0;
    for (int t = 0; t < JN_NTONE; t++)
        if (t != t0 && ((mask >> t) & 1)) out[n++] = TP(t, p);
    return n;
}
