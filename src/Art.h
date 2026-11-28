/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (JD-NEIN) */
/* The panel's materials, drawn once and kept as images - at the resolution the screen needs (the window's size times
 * the display's own scale: up to 3 pixels a unit): the rack's charcoal powder coat (its orange-peel grain lit pixel by
 * pixel by a desk lamp standing over the top right: its light falls off across the panel, its reflection shows only
 * where the coat is smoother, fingerprints show in it as oil does; polished where hands rest, dust), the rack ears and
 * their screws, the JD's grey rubber buttons and their LEDs, the big VALUE dial, the palette's slider caps (moulded
 * plastic, a dished top with its grip and painted line, lit by the same lamp; none quite like another), the LCD's
 * yellow-green backlight behind its glass. */
#pragma once
#include <juce_graphics/juce_graphics.h>
#include <vector>
#include <atomic>

namespace jn_art {


struct Print { juce::Point<float> at; float size, angle; juce::uint32 seed; };     /* a fingerprint */
/* the lamp and the eye, in panel units (z: above the panel) */
struct Light { float lx, ly, lz, vx, vy, vz; };
extern const Light LAMP;                 /* (the whole panel's: the palette's coat is lit with y moved by its top) */

/* the powder coat: base colour, the lamp's position (panel units, may lie outside), where hands have polished it,
   the fingerprints; the dust is drawn with it (under every control) */
juce::Image paint(int w, int h, float scale, juce::Colour base, juce::uint32 seed, Light light,
                  const std::vector<juce::Rectangle<float>> &wear, const std::vector<Print> &prints,
                  const std::atomic<bool> *abort = nullptr);
void releaseCaches();                    /* (the last editor closed) */

void screw(juce::Graphics &g, juce::Point<float> c, float r, juce::uint32 seed);       /* a cross-head screw */
void rackEar(juce::Graphics &g, juce::Rectangle<float> r, juce::uint32 seed);          /* its slots, two screws */
void recess(juce::Graphics &g, juce::Rectangle<float> r, float corner, float depth);    /* a cut-out: its shadow */
juce::Image knob(float diameter, juce::uint32 seed, float scale);   /* a black knurled knob (VOLUME), without its pointer */
juce::Image dial(float diameter, juce::uint32 seed, float scale);   /* the VALUE dial (its dimple: drawn as it turns) */
/* a slider cap seen from above and a little from the front, 52 x 44 units (its shadow with it): the cap's centre
   at (26, 20); lit from where it stands (cx, cy: its place on the panel) */
juce::Image cap(juce::uint32 seed, float scale, float cx, float cy);
constexpr float CAP_W = 52, CAP_H = 44, CAP_CX = 26, CAP_CY = 20;
void sliderSlot(juce::Graphics &g, juce::Rectangle<float> r);
void button(juce::Graphics &g, juce::Rectangle<float> r, bool down, juce::uint32 seed, juce::Colour body);
void led(juce::Graphics &g, juce::Point<float> c, float r, juce::Colour col, float on);
void lcdBackground(juce::Graphics &g, juce::Rectangle<float> r);   /* the backlight, unevenly bright */
void lcdGlass(juce::Graphics &g, juce::Rectangle<float> r, juce::Point<float> lamp);   /* the glass over it */
void stripe(juce::Graphics &g, juce::Rectangle<float> r, juce::Colour c, juce::uint32 seed);   /* a printed band, worn */
void jack(juce::Graphics &g, juce::Point<float> c, float r);          /* the PHONES socket */
void rocker(juce::Graphics &g, juce::Rectangle<float> r, bool on);    /* the POWER switch */

} // namespace jn_art
