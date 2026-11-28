/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (JD-NEIN) */
/* The panel's materials, drawn once and kept as images (at 2x, sharp when the window is scaled up): the rack's
 * charcoal powder coat (its fine orange-peel grain, a desk lamp's reflection that only shows where the coat is a
 * little smoother, polished where hands rest, a few fingerprints, dust), the rack ears and their screws, the JD's
 * grey rubber buttons and their LEDs, the big VALUE dial, the palette's slider caps (none quite like another), the
 * LCD's yellow-green backlight behind its glass. The lamp stands at the top right. */
#pragma once
#include <juce_graphics/juce_graphics.h>
#include <vector>

namespace jn_art {

constexpr float SCALE = 2.0f;            /* the images' pixels per panel unit */

struct Print { juce::Point<float> at; float size, angle; juce::uint32 seed; };     /* a fingerprint */

/* the powder coat: base colour, the lamp's position (panel units, may lie outside), where hands have polished it,
   the fingerprints; the dust is drawn with it (under every control) */
juce::Image paint(int w, int h, juce::Colour base, juce::uint32 seed, juce::Point<float> lamp,
                  const std::vector<juce::Rectangle<float>> &wear, const std::vector<Print> &prints);
void releaseCaches();                    /* (the last editor closed) */

void screw(juce::Graphics &g, juce::Point<float> c, float r, juce::uint32 seed);       /* a cross-head screw */
void rackEar(juce::Graphics &g, juce::Rectangle<float> r, juce::uint32 seed);          /* its slots, two screws */
void recess(juce::Graphics &g, juce::Rectangle<float> r, float corner, float depth);    /* a cut-out: its shadow */
juce::Image knob(float diameter, juce::uint32 seed);          /* a black knurled knob (VOLUME), without its pointer */
juce::Image dial(float diameter, juce::uint32 seed);          /* the VALUE dial: knurled rim, the finger dimple */
juce::Image cap(juce::uint32 seed);                           /* a slider cap, 44 x 30 units, seen from above */
void sliderSlot(juce::Graphics &g, juce::Rectangle<float> r);
void button(juce::Graphics &g, juce::Rectangle<float> r, bool down, juce::uint32 seed, juce::Colour body);
void led(juce::Graphics &g, juce::Point<float> c, float r, juce::Colour col, float on);
void lcdBackground(juce::Graphics &g, juce::Rectangle<float> r);   /* the backlight, unevenly bright */
void lcdGlass(juce::Graphics &g, juce::Rectangle<float> r, juce::Point<float> lamp);   /* the glass over it */
void stripe(juce::Graphics &g, juce::Rectangle<float> r, juce::Colour c, juce::uint32 seed);   /* a printed band, worn */
void jack(juce::Graphics &g, juce::Point<float> c, float r);          /* the PHONES socket */
void rocker(juce::Graphics &g, juce::Rectangle<float> r, bool on);    /* the POWER switch */

} // namespace jn_art
