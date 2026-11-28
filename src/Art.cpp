/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (JD-NEIN) */
#include "Art.h"
#include <cmath>
#include <map>

using juce::Colour;
using juce::Image;

namespace {
constexpr float PI = 3.14159265f;

inline juce::uint32 hash2(int x, int y, juce::uint32 seed)
{
    juce::uint32 h = (juce::uint32)x * 374761393u + (juce::uint32)y * 668265263u + seed * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}
inline float hf(juce::uint32 h) { return (float)(h & 0xffffff) / 16777216.0f; }
float vnoise(float x, float y, juce::uint32 seed)
{
    int xi = (int)std::floor(x), yi = (int)std::floor(y);
    float fx = x - (float)xi, fy = y - (float)yi;
    fx = fx * fx * (3.0f - 2.0f * fx); fy = fy * fy * (3.0f - 2.0f * fy);
    float a = hf(hash2(xi, yi, seed)), b = hf(hash2(xi + 1, yi, seed)), c = hf(hash2(xi, yi + 1, seed)), d = hf(hash2(xi + 1, yi + 1, seed));
    return a + (b - a) * fx + (c - a) * fy + (a - b - c + d) * fx * fy;
}
inline float smooth(float a, float b, float x) { float t = juce::jlimit(0.0f, 1.0f, (x - a) / (b - a)); return t * t * (3 - 2 * t); }
inline juce::uint8 c8(float v) { return (juce::uint8)juce::jlimit(0, 255, (int)std::lround(v)); }

struct Rng {
    juce::uint32 s;
    explicit Rng(juce::uint32 seed) : s(seed | 1u) {}
    float next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float)(s >> 8) / 16777216.0f; }
    float bi() { return next() * 2.0f - 1.0f; }
};

std::map<juce::uint64, Image> &cache() { static std::map<juce::uint64, Image> c; return c; }
} // namespace

namespace jn_art {

void releaseCaches() { cache().clear(); }

/* -------------------------------------------------------------------------------- the coat --- */
Image paint(int w, int h, Colour base, juce::uint32 seed, juce::Point<float> lamp,
            const std::vector<juce::Rectangle<float>> &wear, const std::vector<Print> &prints)
{
    const int W = (int)((float)w * SCALE), H = (int)((float)h * SCALE);
    Image img(Image::RGB, W, H, false);
    /* the grain's height: orange peel, two sizes */
    std::vector<float> ht((size_t)W * (size_t)H);
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            float fx = (float)x / SCALE, fy = (float)y / SCALE;
            float n = 0.62f * vnoise(fx * 1.3f, fy * 1.3f, seed) + 0.38f * vnoise(fx * 3.1f, fy * 3.1f, seed + 11);
            ht[(size_t)y * (size_t)W + (size_t)x] = n;
        }
    juce::Image::BitmapData bd(img, juce::Image::BitmapData::writeOnly);
    const float br = base.getFloatRed() * 255, bg = base.getFloatGreen() * 255, bb = base.getFloatBlue() * 255;
    /* the lamp's reflection: where the panel mirrors it (toward the lamp, a broad soft patch) */
    const float rx = juce::jlimit(0.0f, (float)w, lamp.x), ry = juce::jlimit(0.0f, (float)h * 0.4f, lamp.y + 260.0f);
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            float fx = (float)x / SCALE, fy = (float)y / SCALE;
            size_t i = (size_t)y * (size_t)W + (size_t)x;
            float hx = ht[i + (x + 1 < W ? 1 : 0)] - ht[i], hy = ht[i + (y + 1 < H ? (size_t)W : 0)] - ht[i];
            /* how much hands polished it here (the grain flattened, a little sheen) */
            float pol = 0;
            for (auto &r : wear) {
                float dx = std::max({ r.getX() - fx, 0.0f, fx - r.getRight() }), dy = std::max({ r.getY() - fy, 0.0f, fy - r.getBottom() });
                float d = std::sqrt(dx * dx + dy * dy);
                pol = std::max(pol, 1.0f - smooth(0.0f, 40.0f, d));
            }
            pol *= 0.5f * vnoise(fx * 0.05f, fy * 0.05f, seed + 5) + 0.25f * vnoise(fx * 0.2f, fy * 0.2f, seed + 6);
            float grain = 1.0f - 0.6f * pol;
            float shade = (-hx * 0.8f + hy * 0.55f) * 9.0f * grain;     /* (light from the top right) */
            float slow = (vnoise(fx * 0.006f, fy * 0.006f, seed + 3) - 0.5f) * 0.06f;
            /* the lamp: a broad patch, but its mirror only shows where the coat is smoother */
            float ldx = (fx - rx) / 620.0f, ldy = (fy - ry) / 330.0f;
            float lampv = std::exp(-(ldx * ldx + ldy * ldy) * 1.6f);
            float smoothness = smooth(0.3f, 0.85f, 0.55f * vnoise(fx * 0.035f, fy * 0.05f, seed + 21) + 0.45f * vnoise(fx * 0.11f, fy * 0.11f, seed + 22));
            float sheen = lampv * (0.018f + 0.075f * smoothness) * (0.8f + 0.2f * ht[i]) + pol * 0.018f + lampv * pol * 0.06f;
            /* fingerprints: a whorl of ridges, a little oil on the coat */
            for (auto &p : prints) {
                float dx = fx - p.at.x, dy = fy - p.at.y;
                float ca = std::cos(p.angle), sa = std::sin(p.angle);
                float u = (dx * ca + dy * sa) / p.size, v = (-dx * sa + dy * ca) / (p.size * 1.3f);
                float rr = u * u + v * v;
                if (rr > 1.2f) continue;
                float m = (1.0f - smooth(0.55f, 1.15f, rr)) * (0.6f + 0.4f * vnoise(fx * 0.4f, fy * 0.4f, p.seed));
                float rad = std::sqrt(u * u * 1.0f + v * v * 0.8f) * p.size;
                float ridge = 0.5f + 0.5f * std::sin(rad * 12.0f + 1.2f * vnoise(fx * 0.6f, fy * 0.6f, p.seed + 1) + std::atan2(v, u) * 0.3f);
                sheen += m * ridge * (0.035f + 0.16f * lampv);
                shade -= m * 0.02f;
            }
            float k = 1.0f + slow + shade * 0.06f + (ht[i] - 0.5f) * 0.05f * grain;
            float lr = 255.0f * sheen * 0.95f, lg = 255.0f * sheen * 0.92f, lb = 255.0f * sheen * 0.86f;   /* (a warm lamp) */
            bd.setPixelColour(x, y, Colour(c8(br * k + lr), c8(bg * k + lg), c8(bb * k + lb)));
        }
    }
    /* dust: specks, lint, a hair or two; under the controls (they are drawn later) */
    {
        juce::Graphics g(img);
        g.addTransform(juce::AffineTransform::scale(SCALE));
        Rng r(seed * 31u + 7u);
        int n = w * h / 2600;
        for (int k = 0; k < n; k++) {
            float x = r.next() * (float)w, y = r.next() * (float)h, s = 0.25f + r.next() * r.next() * 1.1f;
            g.setColour(Colour::greyLevel(0.62f + 0.3f * r.next()).withAlpha(0.18f + 0.35f * r.next()));
            g.fillEllipse(x, y, s, s * (0.7f + 0.5f * r.next()));
        }
        for (int k = 0; k < n / 40; k++) {
            float x = r.next() * (float)w, y = r.next() * (float)h, a = r.next() * 2 * PI, len = 3.0f + r.next() * 9.0f;
            juce::Path p;
            p.startNewSubPath(x, y);
            p.quadraticTo(x + std::cos(a) * len * 0.5f + r.bi() * 2, y + std::sin(a) * len * 0.5f + r.bi() * 2,
                          x + std::cos(a + r.bi() * 0.6f) * len, y + std::sin(a + r.bi() * 0.6f) * len);
            g.setColour(Colour::greyLevel(0.7f).withAlpha(0.16f + 0.14f * r.next()));
            g.strokePath(p, juce::PathStrokeType(0.25f + 0.2f * r.next()));
        }
    }
    return img;
}

/* ----------------------------------------------------------------------- hardware details --- */
void screw(juce::Graphics &g, juce::Point<float> c, float r, juce::uint32 seed)
{
    Rng rn(seed);
    g.setColour(Colour(0x90000000)); g.fillEllipse(c.x - r - 0.6f, c.y - r + 0.9f, r * 2 + 1.2f, r * 2 + 1.2f);
    juce::ColourGradient body(Colour(0xffc9cbcd), c.x + r * 0.5f, c.y - r * 0.6f, Colour(0xff4a4c50), c.x - r * 0.6f, c.y + r * 0.8f, true);
    g.setGradientFill(body); g.fillEllipse(c.x - r, c.y - r, r * 2, r * 2);
    g.setColour(Colour(0x50000000)); g.drawEllipse(c.x - r, c.y - r, r * 2, r * 2, 0.6f);
    float a = rn.next() * PI;
    for (int k = 0; k < 2; k++) {
        float aa = a + (float)k * PI * 0.5f, sx = std::cos(aa) * r * 0.62f, sy = std::sin(aa) * r * 0.62f;
        g.setColour(Colour(0xd0141416)); g.drawLine(c.x - sx, c.y - sy, c.x + sx, c.y + sy, r * 0.28f);
        g.setColour(Colour(0x40ffffff)); g.drawLine(c.x - sx + 0.3f, c.y - sy + 0.4f, c.x + sx + 0.3f, c.y + sy + 0.4f, r * 0.08f);
    }
    /* a scratch or a bit of tarnish */
    if (rn.next() > 0.4f) {
        g.setColour(Colour(0x30ffffff));
        float a2 = rn.next() * 2 * PI;
        g.drawLine(c.x + std::cos(a2) * r * 0.3f, c.y + std::sin(a2) * r * 0.3f, c.x + std::cos(a2) * r * 0.9f, c.y + std::sin(a2) * r * 0.9f, 0.3f);
    }
}

void rackEar(juce::Graphics &g, juce::Rectangle<float> r, juce::uint32 seed)
{
    /* the bend where the ear turns back: a shadow line; the slots and their screws */
    g.setColour(Colour(0x60000000)); g.fillRect(r.getRight() - 2.0f, r.getY(), 2.0f, r.getHeight());
    g.setColour(Colour(0x16ffffff)); g.fillRect(r.getX(), r.getY(), 1.2f, r.getHeight());
    for (int k = 0; k < 2; k++) {
        float cy = r.getY() + r.getHeight() * (k ? 0.82f : 0.18f);
        juce::Rectangle<float> slot(r.getCentreX() - 17.0f, cy - 6.5f, 34.0f, 13.0f);
        recess(g, slot, 6.5f, 3.0f);
        g.setColour(Colour(0xff050506)); g.fillRoundedRectangle(slot.reduced(1.2f), 5.5f);
        Rng rn(seed + (juce::uint32)k * 77u);
        screw(g, { slot.getCentreX() + rn.bi() * 6.0f, cy + rn.bi() * 0.8f }, 9.5f, seed * 3u + (juce::uint32)k);
    }
}

void recess(juce::Graphics &g, juce::Rectangle<float> r, float corner, float depth)
{
    for (int i = 0; i < 6; i++) {
        float t = (float)i / 5.0f;
        g.setColour(Colour::fromFloatRGBA(0, 0, 0, 0.16f * (1.0f - t)));
        g.drawRoundedRectangle(r.expanded(depth * t * 0.6f).translated(0, -depth * 0.25f * (1 - t)), corner + depth * t * 0.5f, 1.0f);
    }
    g.setColour(Colour(0x22ffffff));
    g.drawLine(r.getX() + corner, r.getBottom() + 0.8f, r.getRight() - corner, r.getBottom() + 0.8f, 0.8f);
}

void jack(juce::Graphics &g, juce::Point<float> c, float r)
{
    juce::ColourGradient nut(Colour(0xffd8d9db), c.x + r * 0.4f, c.y - r * 0.6f, Colour(0xff55575b), c.x - r * 0.5f, c.y + r * 0.7f, true);
    g.setColour(Colour(0x80000000)); g.fillEllipse(c.x - r - 0.5f, c.y - r + 1.0f, r * 2 + 1, r * 2 + 1);
    juce::Path hex;
    for (int i = 0; i < 6; i++) {
        float a = PI / 6 + (float)i * PI / 3;
        juce::Point<float> p(c.x + std::cos(a) * r, c.y + std::sin(a) * r);
        if (i == 0) hex.startNewSubPath(p); else hex.lineTo(p);
    }
    hex.closeSubPath();
    g.setGradientFill(nut); g.fillPath(hex);
    g.setColour(Colour(0x60000000)); g.strokePath(hex, juce::PathStrokeType(0.6f));
    float h = r * 0.52f;
    g.setColour(Colour(0xff0b0b0c)); g.fillEllipse(c.x - h, c.y - h, h * 2, h * 2);
    g.setColour(Colour(0x30ffffff)); g.drawEllipse(c.x - h, c.y - h, h * 2, h * 2, 0.6f);
}

void rocker(juce::Graphics &g, juce::Rectangle<float> r, bool on)
{
    recess(g, r, 3.0f, 3.0f);
    g.setColour(Colour(0xff0d0d0f)); g.fillRoundedRectangle(r, 3.0f);
    auto top = r.reduced(3.0f);
    juce::ColourGradient body(Colour(on ? 0xff3a3b3e : 0xff2a2b2d), top.getX(), top.getY(), Colour(on ? 0xff1d1e20 : 0xff38393c), top.getX(), top.getBottom(), false);
    g.setGradientFill(body); g.fillRoundedRectangle(top, 2.5f);
    g.setColour(Colour(0x40ffffff)); g.drawLine(top.getX() + 3, on ? top.getY() + 1 : top.getBottom() - 1, top.getRight() - 3, on ? top.getY() + 1 : top.getBottom() - 1, 0.7f);
    g.setColour(Colour(0xc0e9e6df));
    g.drawLine(top.getCentreX(), top.getY() + top.getHeight() * 0.18f, top.getCentreX(), top.getY() + top.getHeight() * 0.36f, 1.2f);
    g.drawEllipse(top.getCentreX() - 2.6f, top.getBottom() - top.getHeight() * 0.36f, 5.2f, 5.2f, 1.0f);
}

/* --------------------------------------------------------------------------------- knobs --- */
static Image roundThing(float d, juce::uint32 seed, bool isDial)
{
    juce::uint64 key = ((juce::uint64)(isDial ? 2 : 1) << 60) ^ ((juce::uint64)(int)(d * 10) << 32) ^ seed;
    auto it = cache().find(key);
    if (it != cache().end()) return it->second;
    Rng rn(seed);
    float size = d + 28.0f;
    Image img(Image::ARGB, (int)(size * SCALE), (int)(size * SCALE), true);
    juce::Graphics g(img);
    g.addTransform(juce::AffineTransform::scale(SCALE));
    float c = size * 0.5f, R = d * 0.5f;
    /* the shadow on the panel (the lamp top right: it falls to the bottom left) */
    for (int i = 0; i < 8; i++) {
        float t = (float)i / 7.0f;
        g.setColour(Colour::fromFloatRGBA(0, 0, 0, 0.11f * (1 - t)));
        float rr = R + 2.0f + t * 9.0f;
        g.fillEllipse(c - rr - 2.5f, c - rr + 3.5f, rr * 2, rr * 2);
    }
    /* the skirt and the knurled side */
    juce::ColourGradient side(Colour(0xff3a3b3f), c + R * 0.6f, c - R * 0.7f, Colour(0xff09090a), c - R * 0.6f, c + R * 0.8f, true);
    g.setGradientFill(side); g.fillEllipse(c - R, c - R, R * 2, R * 2);
    int ridges = isDial ? 84 : 40;
    float T = R * (isDial ? 0.82f : 0.8f);
    for (int k = 0; k < ridges; k++) {
        float a = (float)k / (float)ridges * 2 * PI + rn.bi() * 0.004f;
        float lit = 0.5f + 0.5f * std::cos(a - 0.78f);                  /* (facing the lamp: brighter) */
        float x0 = c + std::sin(a) * T * 1.02f, y0 = c - std::cos(a) * T * 1.02f, x1 = c + std::sin(a) * R * 0.995f, y1 = c - std::cos(a) * R * 0.995f;
        g.setColour(Colour::greyLevel(0.03f).withAlpha(0.9f));
        g.drawLine(x0, y0, x1, y1, isDial ? 1.5f : 1.3f);
        float a2 = a + PI / (float)ridges;
        g.setColour(Colour::greyLevel(0.16f + 0.42f * lit * lit).withAlpha(0.85f));
        g.drawLine(c + std::sin(a2) * T * 1.02f, c - std::cos(a2) * T * 1.02f, c + std::sin(a2) * R * 0.99f, c - std::cos(a2) * R * 0.99f, isDial ? 0.9f : 0.8f);
    }
    g.setColour(Colour(0x90000000)); g.drawEllipse(c - R, c - R, R * 2, R * 2, 1.0f);
    /* the top: machined (fine rings), satin, a bevel at its edge */
    g.setColour(Colour(0xff050506)); g.fillEllipse(c - T - 1.2f, c - T - 0.4f, T * 2 + 2.4f, T * 2 + 2.4f);
    juce::ColourGradient top(Colour(isDial ? 0xff55585e : 0xff45474c), c + T * 0.55f, c - T * 0.7f, Colour(0xff121315), c - T * 0.6f, c + T * 0.75f, true);
    g.setGradientFill(top); g.fillEllipse(c - T, c - T, T * 2, T * 2);
    for (float rr = T * 0.96f; rr > 2.0f; rr -= isDial ? 1.6f : 1.4f) {
        g.setColour(Colour(rn.next() > 0.5f ? 0x0cffffff : 0x0c000000));
        g.drawEllipse(c - rr, c - rr, rr * 2, rr * 2, 0.6f);
    }
    g.setColour(Colour(0x40ffffff)); g.drawEllipse(c - T + 0.5f, c - T + 0.5f, T * 2 - 1.0f, T * 2 - 1.0f, 0.7f);
    /* the lamp caught on the bevel, top right - only in pieces (wear, dust) */
    for (int k = 0; k < 9; k++) {
        float a0 = -0.15f + (float)k * 0.17f, a1 = a0 + 0.1f + 0.05f * rn.next();
        if (rn.next() < 0.3f) continue;
        juce::Path arc;
        arc.addCentredArc(c, c, T * 0.985f, T * 0.985f, 0, a0, a1, true);
        float w = 1.0f - std::abs((float)k - 3.5f) / 5.0f;
        g.setColour(Colour(0xfffff6e6).withAlpha(0.12f + 0.3f * w * rn.next()));
        g.strokePath(arc, juce::PathStrokeType(isDial ? 1.4f : 1.0f));
    }
    /* and on the satin: a soft patch, broken up (fingers wore it unevenly) */
    for (int k = 0; k < 14; k++) {
        float a = -0.7f + rn.bi() * 0.35f, dist = T * (0.35f + 0.25f * rn.next());
        float px = c + std::cos(a) * dist, py = c + std::sin(a) * dist * 0.9f - T * 0.15f, rr = T * (0.12f + 0.12f * rn.next());
        g.setColour(Colour(0xffffffff).withAlpha(0.02f + 0.03f * rn.next()));
        g.fillEllipse(px - rr, py - rr, rr * 2, rr * 1.6f);
    }
    /* a speck of dust on the knob, now and then */
    if (rn.next() > 0.5f) {
        float px = c + rn.bi() * T * 0.6f, py = c + rn.bi() * T * 0.6f;
        g.setColour(Colour(0x60b0b0b0)); g.fillEllipse(px, py, 0.6f, 0.5f);
    }
    cache()[key] = img;
    return img;
}
Image knob(float d, juce::uint32 seed) { return roundThing(d, seed, false); }
Image dial(float d, juce::uint32 seed) { return roundThing(d, seed, true); }

/* -------------------------------------------------------------------------------- sliders --- */
Image cap(juce::uint32 seed)
{
    juce::uint64 key = (3ull << 60) ^ seed;
    auto it = cache().find(key);
    if (it != cache().end()) return it->second;
    Rng rn(seed);
    const float W = 44, H = 30;
    Image img(Image::ARGB, (int)(W * SCALE), (int)(H * SCALE), true);
    juce::Graphics g(img);
    g.addTransform(juce::AffineTransform::scale(SCALE));
    /* each cap a hair off (pressed on by hand), a little lighter or darker, worn on its front edge */
    g.addTransform(juce::AffineTransform::rotation(rn.bi() * 0.012f, W * 0.5f, H * 0.5f));
    auto body = juce::Rectangle<float>(5, 4, W - 10, H - 9);
    float tint = rn.bi() * 0.035f;
    g.setColour(Colour(0x70000000)); g.fillRoundedRectangle(body.translated(-1.5f, 3.0f).expanded(1.0f), 3.0f);
    g.setColour(Colour(0x30000000)); g.fillRoundedRectangle(body.translated(-3.0f, 5.0f).expanded(2.0f), 4.0f);
    juce::ColourGradient gr(Colour::greyLevel(0.33f + tint), body.getX(), body.getY(), Colour::greyLevel(0.16f + tint), body.getX(), body.getBottom(), false);
    g.setGradientFill(gr); g.fillRoundedRectangle(body, 2.5f);
    /* the grip: ridges across */
    for (int k = 0; k < 5; k++) {
        float y = body.getY() + 3.0f + (float)k * (body.getHeight() - 6.0f) / 4.0f;
        if (k == 2) continue;
        g.setColour(Colour(0x60000000)); g.drawLine(body.getX() + 2.5f, y + 0.5f, body.getRight() - 2.5f, y + 0.5f, 0.8f);
        g.setColour(Colour(0x26ffffff)); g.drawLine(body.getX() + 2.5f, y - 0.3f, body.getRight() - 2.5f, y - 0.3f, 0.5f);
    }
    /* the index line, its paint thinner where thumbs pass */
    float wear = rn.next();
    g.setColour(Colour(0xffefece4).withAlpha(0.95f - 0.25f * wear));
    g.fillRect(body.getX() + 1.5f, body.getCentreY() - 0.9f, body.getWidth() - 3.0f, 1.8f);
    if (wear > 0.4f) {
        g.setColour(Colour::greyLevel(0.25f).withAlpha(0.5f));
        g.fillRect(body.getCentreX() - 3.0f + rn.bi() * 4.0f, body.getCentreY() - 0.9f, 2.0f + 3.0f * rn.next(), 1.8f);
    }
    g.setColour(Colour(0x40ffffff)); g.drawLine(body.getX() + 2, body.getY() + 0.6f, body.getRight() - 2, body.getY() + 0.6f, 0.6f);
    g.setColour(Colour(0x60000000)); g.drawRoundedRectangle(body, 2.5f, 0.6f);
    /* the lamp's glint on the top edge, toward the right; not on every cap */
    if (rn.next() > 0.25f) {
        juce::ColourGradient gl(Colour(0x00ffffff), body.getX() + body.getWidth() * 0.45f, 0, Colour(0x50fff6e8), body.getRight() - 3, 0, false);
        g.setGradientFill(gl); g.fillRect(body.getX() + body.getWidth() * 0.45f, body.getY() + 0.3f, body.getWidth() * 0.5f, 1.4f);
    }
    cache()[key] = img;
    return img;
}

void sliderSlot(juce::Graphics &g, juce::Rectangle<float> r)
{
    g.setColour(Colour(0xff050506)); g.fillRoundedRectangle(r, r.getWidth() * 0.5f);
    g.setColour(Colour(0x60000000)); g.drawRoundedRectangle(r.expanded(0.8f), r.getWidth() * 0.5f, 1.2f);
    g.setColour(Colour(0x1effffff)); g.drawLine(r.getRight() + 0.9f, r.getY() + 3, r.getRight() + 0.9f, r.getBottom() - 3, 0.6f);
}

/* -------------------------------------------------------------------------------- buttons --- */
void button(juce::Graphics &g, juce::Rectangle<float> r, bool down, juce::uint32 seed, Colour body)
{
    Rng rn(seed);
    /* the hole in the panel, the cap in it */
    recess(g, r.expanded(2.0f), 3.5f, 2.5f);
    g.setColour(Colour(0xff070708)); g.fillRoundedRectangle(r.expanded(1.5f), 3.5f);
    auto cp = r.reduced(1.2f).translated(0, down ? 0.8f : 0.0f);
    float tint = rn.bi() * 0.025f;
    Colour b = body.withMultipliedBrightness(1.0f + tint);
    juce::ColourGradient gr(b.brighter(0.18f), cp.getX(), cp.getY(), b.darker(0.35f), cp.getX(), cp.getBottom(), false);
    if (down) gr = juce::ColourGradient(b.darker(0.2f), cp.getX(), cp.getY(), b.darker(0.45f), cp.getX(), cp.getBottom(), false);
    g.setGradientFill(gr); g.fillRoundedRectangle(cp, 2.8f);
    /* the slightly dished top */
    auto top = cp.reduced(2.2f);
    juce::ColourGradient dish(b.darker(0.12f), top.getX(), top.getY(), b.brighter(0.06f), top.getX(), top.getBottom(), false);
    g.setGradientFill(dish); g.fillRoundedRectangle(top, 2.0f);
    g.setColour(Colour(0x30ffffff)); g.drawLine(cp.getX() + 2, cp.getY() + 0.6f, cp.getRight() - 2, cp.getY() + 0.6f, 0.6f);
    g.setColour(Colour(0x70000000)); g.drawRoundedRectangle(cp, 2.8f, 0.6f);
    /* the lamp, now and then caught on the top's right side; a finger's shine on much-used ones */
    if (rn.next() > 0.45f) {
        juce::ColourGradient gl(Colour(0x00ffffff), top.getCentreX(), top.getY(), Colour(0x2cfff4e6), top.getRight(), top.getY() + 2, false);
        g.setGradientFill(gl); g.fillRoundedRectangle(top.withTrimmedLeft(top.getWidth() * 0.5f).withHeight(top.getHeight() * 0.45f), 2.0f);
    }
}

void led(juce::Graphics &g, juce::Point<float> c, float r, Colour col, float on)
{
    on = juce::jlimit(0.0f, 1.0f, on);
    if (on > 0.02f) {
        juce::ColourGradient glow(col.withAlpha(0.55f * on), c.x, c.y, col.withAlpha(0.0f), c.x + r * 4.5f, c.y, true);
        g.setGradientFill(glow); g.fillEllipse(c.x - r * 4.5f, c.y - r * 4.5f, r * 9, r * 9);
    }
    g.setColour(Colour(0xc0000000)); g.fillEllipse(c.x - r - 0.8f, c.y - r - 0.6f, r * 2 + 1.6f, r * 2 + 1.6f);
    Colour off = col.withMultipliedBrightness(0.28f).withMultipliedSaturation(0.7f);
    Colour lit = off.interpolatedWith(col.brighter(0.25f), on);
    juce::ColourGradient body(lit.brighter(0.3f), c.x + r * 0.3f, c.y - r * 0.4f, lit.darker(0.5f), c.x - r * 0.5f, c.y + r * 0.7f, true);
    g.setGradientFill(body); g.fillEllipse(c.x - r, c.y - r, r * 2, r * 2);
    g.setColour(Colour(0x90ffffff).withAlpha(0.35f + 0.4f * on));
    g.fillEllipse(c.x + r * 0.05f, c.y - r * 0.62f, r * 0.55f, r * 0.4f);
}

/* ---------------------------------------------------------------------------------- the LCD --- */
void lcdBackground(juce::Graphics &g, juce::Rectangle<float> r)
{
    /* the backlight: yellow-green, brighter toward the lamps along its edge, a little uneven */
    juce::ColourGradient bl(Colour(0xffb6cf3e), r.getCentreX(), r.getCentreY(), Colour(0xff8aa82a), r.getX(), r.getY(), true);
    g.setGradientFill(bl); g.fillRect(r);
    juce::ColourGradient edge(Colour(0x30f4ff9a), r.getX(), r.getBottom(), Colour(0x00f4ff9a), r.getX(), r.getBottom() - r.getHeight() * 0.35f, false);
    g.setGradientFill(edge); g.fillRect(r);
    for (int k = 0; k < 9; k++) {
        float x = r.getX() + r.getWidth() * (float)k / 8.0f;
        juce::ColourGradient band(Colour(0x0cffffff), x, r.getY(), Colour(0x00ffffff), x + r.getWidth() * 0.06f, r.getY(), true);
        g.setGradientFill(band); g.fillRect(r);
    }
}

void lcdGlass(juce::Graphics &g, juce::Rectangle<float> r, juce::Point<float> lamp)
{
    /* the inner bezel's shadow on the glass */
    for (int i = 0; i < 8; i++) {
        g.setColour(Colour::fromFloatRGBA(0, 0.02f, 0, 0.09f * (1.0f - (float)i / 8.0f)));
        g.drawRect(r.reduced((float)i), 1.0f);
    }
    /* the lamp mirrored in the glass: a soft band from the top right - visible only in part */
    juce::Graphics::ScopedSaveState ss(g);
    g.reduceClipRegion(r.toNearestInt());
    juce::Path band;
    float x0 = r.getX() + r.getWidth() * 0.55f + (lamp.x - 1600.0f) * 0.05f;
    band.startNewSubPath(x0, r.getY());
    band.lineTo(x0 + r.getWidth() * 0.22f, r.getY());
    band.lineTo(x0 + r.getWidth() * 0.02f, r.getBottom());
    band.lineTo(x0 - r.getWidth() * 0.16f, r.getBottom());
    band.closeSubPath();
    juce::ColourGradient fade(Colour(0x2affffff), x0 + r.getWidth() * 0.1f, r.getY(), Colour(0x00ffffff), x0 - r.getWidth() * 0.06f, r.getY() + r.getHeight() * 0.8f, false);
    g.setGradientFill(fade); g.fillPath(band);
    juce::ColourGradient spot(Colour(0x40fffbe8), r.getRight() - r.getWidth() * 0.12f, r.getY() + 4, Colour(0x00fffbe8), r.getRight() - r.getWidth() * 0.02f, r.getY() + r.getHeight() * 0.35f, true);
    g.setGradientFill(spot); g.fillRect(r);
    /* fine dust on the glass */
    Rng rn(0x1CDu);
    for (int k = 0; k < 40; k++) {
        float x = r.getX() + rn.next() * r.getWidth(), y = r.getY() + rn.next() * r.getHeight();
        g.setColour(Colour(0xffffffff).withAlpha(0.05f + 0.08f * rn.next()));
        g.fillEllipse(x, y, 0.5f + rn.next(), 0.5f + rn.next() * 0.6f);
    }
}

void stripe(juce::Graphics &g, juce::Rectangle<float> r, Colour c, juce::uint32 seed)
{
    Rng rn(seed);
    g.setColour(c.withAlpha(0.92f)); g.fillRect(r);
    juce::ColourGradient sh(Colour(0x18ffffff), r.getX(), r.getY(), Colour(0x14000000), r.getX(), r.getBottom(), false);
    g.setGradientFill(sh); g.fillRect(r);
    /* the print worn: little gaps and scuffs where the coat shows through */
    for (int k = 0; k < (int)(r.getWidth() / 9.0f); k++) {
        float x = r.getX() + rn.next() * r.getWidth(), y = r.getY() + rn.next() * r.getHeight();
        g.setColour(Colour(0xff2b2c2f).withAlpha(0.25f + 0.4f * rn.next()));
        g.fillEllipse(x, y, 0.5f + rn.next() * 1.6f, 0.4f + rn.next() * 0.8f);
    }
}

} // namespace jn_art
