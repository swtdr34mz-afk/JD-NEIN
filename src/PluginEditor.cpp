/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (JD-NEIN) */
#include "PluginEditor.h"
#include "SwtdGesture.h"
#include "SwtdMidiLearn.h"
#include "SwtdPresets.h"
#include "PatchFolderIO.h"
#include "BinaryData.h"
#include "Art.h"
#include <cmath>
#include "../common/SwtdPicture.h"

using namespace jn_ui;
using juce::Colour;

namespace {
constexpr float PI = 3.14159265f;
const Colour C_PRINT(0xffe9e6df), C_DIM(0xffa4a29c);
const Colour C_RACK(0xff2b2c2f), C_PAL(0xff313236);
/* the palette's printed colours: JEIN's amber, a shade darker section by section */
const Colour C_WG(0xffc88a3c), C_TVF(0xffbd7d35), C_TVA(0xffb2722f), C_LFO(0xffa8692b), C_EFX(0xff9e6027), C_COM(0xff8a7f72);
juce::Image *rackImg = nullptr, *palImg = nullptr;     /* (the coats: drawn once, kept until the last editor closes) */
float coatScale = 0;                                    /* (their resolution) */

/* the LCD's font: 5 x 7 dots (8 with the descenders), ASCII 32 .. 126, a column a byte, the top dot the lowest bit */
const uint8_t F57[95][5] = {
    { 0x00, 0x00, 0x00, 0x00, 0x00 }, { 0x00, 0x00, 0x5F, 0x00, 0x00 }, { 0x00, 0x07, 0x00, 0x07, 0x00 }, { 0x14, 0x7F, 0x14, 0x7F, 0x14 },
    { 0x24, 0x2A, 0x7F, 0x2A, 0x12 }, { 0x23, 0x13, 0x08, 0x64, 0x62 }, { 0x36, 0x49, 0x56, 0x20, 0x50 }, { 0x00, 0x08, 0x07, 0x03, 0x00 },
    { 0x00, 0x1C, 0x22, 0x41, 0x00 }, { 0x00, 0x41, 0x22, 0x1C, 0x00 }, { 0x2A, 0x1C, 0x7F, 0x1C, 0x2A }, { 0x08, 0x08, 0x3E, 0x08, 0x08 },
    { 0x00, 0x80, 0x70, 0x30, 0x00 }, { 0x08, 0x08, 0x08, 0x08, 0x08 }, { 0x00, 0x00, 0x60, 0x60, 0x00 }, { 0x20, 0x10, 0x08, 0x04, 0x02 },
    { 0x3E, 0x51, 0x49, 0x45, 0x3E }, { 0x00, 0x42, 0x7F, 0x40, 0x00 }, { 0x72, 0x49, 0x49, 0x49, 0x46 }, { 0x21, 0x41, 0x49, 0x4D, 0x33 },
    { 0x18, 0x14, 0x12, 0x7F, 0x10 }, { 0x27, 0x45, 0x45, 0x45, 0x39 }, { 0x3C, 0x4A, 0x49, 0x49, 0x31 }, { 0x41, 0x21, 0x11, 0x09, 0x07 },
    { 0x36, 0x49, 0x49, 0x49, 0x36 }, { 0x46, 0x49, 0x49, 0x29, 0x1E }, { 0x00, 0x00, 0x14, 0x00, 0x00 }, { 0x00, 0x40, 0x34, 0x00, 0x00 },
    { 0x00, 0x08, 0x14, 0x22, 0x41 }, { 0x14, 0x14, 0x14, 0x14, 0x14 }, { 0x00, 0x41, 0x22, 0x14, 0x08 }, { 0x02, 0x01, 0x59, 0x09, 0x06 },
    { 0x3E, 0x41, 0x5D, 0x59, 0x4E }, { 0x7C, 0x12, 0x11, 0x12, 0x7C }, { 0x7F, 0x49, 0x49, 0x49, 0x36 }, { 0x3E, 0x41, 0x41, 0x41, 0x22 },
    { 0x7F, 0x41, 0x41, 0x41, 0x3E }, { 0x7F, 0x49, 0x49, 0x49, 0x41 }, { 0x7F, 0x09, 0x09, 0x09, 0x01 }, { 0x3E, 0x41, 0x41, 0x51, 0x73 },
    { 0x7F, 0x08, 0x08, 0x08, 0x7F }, { 0x00, 0x41, 0x7F, 0x41, 0x00 }, { 0x20, 0x40, 0x41, 0x3F, 0x01 }, { 0x7F, 0x08, 0x14, 0x22, 0x41 },
    { 0x7F, 0x40, 0x40, 0x40, 0x40 }, { 0x7F, 0x02, 0x1C, 0x02, 0x7F }, { 0x7F, 0x04, 0x08, 0x10, 0x7F }, { 0x3E, 0x41, 0x41, 0x41, 0x3E },
    { 0x7F, 0x09, 0x09, 0x09, 0x06 }, { 0x3E, 0x41, 0x51, 0x21, 0x5E }, { 0x7F, 0x09, 0x19, 0x29, 0x46 }, { 0x26, 0x49, 0x49, 0x49, 0x32 },
    { 0x03, 0x01, 0x7F, 0x01, 0x03 }, { 0x3F, 0x40, 0x40, 0x40, 0x3F }, { 0x1F, 0x20, 0x40, 0x20, 0x1F }, { 0x3F, 0x40, 0x38, 0x40, 0x3F },
    { 0x63, 0x14, 0x08, 0x14, 0x63 }, { 0x03, 0x04, 0x78, 0x04, 0x03 }, { 0x61, 0x59, 0x49, 0x4D, 0x43 }, { 0x00, 0x7F, 0x41, 0x41, 0x41 },
    { 0x02, 0x04, 0x08, 0x10, 0x20 }, { 0x00, 0x41, 0x41, 0x41, 0x7F }, { 0x04, 0x02, 0x01, 0x02, 0x04 }, { 0x40, 0x40, 0x40, 0x40, 0x40 },
    { 0x00, 0x03, 0x07, 0x08, 0x00 }, { 0x20, 0x54, 0x54, 0x78, 0x40 }, { 0x7F, 0x28, 0x44, 0x44, 0x38 }, { 0x38, 0x44, 0x44, 0x44, 0x28 },
    { 0x38, 0x44, 0x44, 0x28, 0x7F }, { 0x38, 0x54, 0x54, 0x54, 0x18 }, { 0x00, 0x08, 0x7E, 0x09, 0x02 }, { 0x18, 0xA4, 0xA4, 0x9C, 0x78 },
    { 0x7F, 0x08, 0x04, 0x04, 0x78 }, { 0x00, 0x44, 0x7D, 0x40, 0x00 }, { 0x20, 0x40, 0x40, 0x3D, 0x00 }, { 0x7F, 0x10, 0x28, 0x44, 0x00 },
    { 0x00, 0x41, 0x7F, 0x40, 0x00 }, { 0x7C, 0x04, 0x78, 0x04, 0x78 }, { 0x7C, 0x08, 0x04, 0x04, 0x78 }, { 0x38, 0x44, 0x44, 0x44, 0x38 },
    { 0xFC, 0x18, 0x24, 0x24, 0x18 }, { 0x18, 0x24, 0x24, 0x18, 0xFC }, { 0x7C, 0x08, 0x04, 0x04, 0x08 }, { 0x48, 0x54, 0x54, 0x54, 0x24 },
    { 0x04, 0x04, 0x3F, 0x44, 0x24 }, { 0x3C, 0x40, 0x40, 0x20, 0x7C }, { 0x1C, 0x20, 0x40, 0x20, 0x1C }, { 0x3C, 0x40, 0x30, 0x40, 0x3C },
    { 0x44, 0x28, 0x10, 0x28, 0x44 }, { 0x4C, 0x90, 0x90, 0x90, 0x7C }, { 0x44, 0x64, 0x54, 0x4C, 0x44 }, { 0x00, 0x08, 0x36, 0x41, 0x00 },
    { 0x00, 0x00, 0x77, 0x00, 0x00 }, { 0x00, 0x41, 0x36, 0x08, 0x00 }, { 0x02, 0x01, 0x02, 0x04, 0x02 },
};
} // namespace

/* ------------------------------------------------------------------------------------ fonts --- */
static Fonts *fonts = nullptr;
Fonts &Fonts::get()
{
    if (fonts == nullptr) {
        fonts = new Fonts();
        fonts->semi = juce::Typeface::createSystemTypefaceFor(BinaryData::FiraSansSemiBold_ttf, BinaryData::FiraSansSemiBold_ttfSize);
        fonts->bold = juce::Typeface::createSystemTypefaceFor(BinaryData::FiraSansBold_ttf, BinaryData::FiraSansBold_ttfSize);
        fonts->mono = juce::Typeface::createSystemTypefaceFor(BinaryData::AnonymousProBold_ttf, BinaryData::AnonymousProBold_ttfSize);
    }
    return *fonts;
}
void Fonts::release() { delete fonts; fonts = nullptr; }
UiResources::~UiResources()
{
    Fonts::release(); jn_art::releaseCaches();
    delete rackImg; rackImg = nullptr; delete palImg; palImg = nullptr; coatScale = 0;
}
/* the panel's print, bigger than the JD's own so it reads at the window's size (users found it too small) */
constexpr float PRINT = 1.6f;   /* (all print bigger at once: readable on a 1080p screen, too) */
juce::Font Fonts::label(float h) const { return juce::Font(juce::FontOptions(semi).withHeight(h * PRINT)).withExtraKerningFactor(0.04f); }
juce::Font Fonts::heading(float h) const { return juce::Font(juce::FontOptions(semi).withHeight(h * PRINT)).withExtraKerningFactor(0.14f); }
juce::Font Fonts::logo(float h) const { return juce::Font(juce::FontOptions(bold).withHeight(h)).withExtraKerningFactor(0.02f); }

static juce::uint32 hashOf(const juce::String &s, int x, int y) { return (juce::uint32)(s.hashCode() ^ (x * 31 + y * 7919)) * 2654435761u; }
static float norm(int i, float v) { float m = jn_param_max(i); return m > 0 ? v / m : 0.0f; }

/* ---------------------------------------------------------------------------------- control --- */
Control::Control(Panel &p, std::function<int()> t, juce::String l) : label(std::move(l)), target(std::move(t)), panel(p) {}
float Control::value() const { return panel.proc.value(index()); }
void Control::setValue(float v)
{
    panel.proc.setValue(index(), v);
    panel.touched(index());
}
bool Control::hostMenu(const juce::MouseEvent &e)
{
    menuClick = e.mods.isPopupMenu();
    if (!menuClick) return false;
    panel.showHostMenu(index());
    return true;
}
void Control::begin() { swtd::gestureBegin(panel.proc.param(index())); panel.touched(index()); }
void Control::end() { swtd::gestureEnd(panel.proc.param(index())); }
bool Control::changed()
{
    float v = value();
    if (v == drawn && index() == drawnIndex) return false;
    drawn = v; drawnIndex = index();
    return true;
}

/* ----------------------------------------------------------------------------------- slider --- */
Slider::Slider(Panel &p, std::function<int()> t, juce::String l) : Control(p, std::move(t), std::move(l)), variant(hashOf(label, 0, 0)) {}
juce::Rectangle<float> Slider::track() const { return { (float)getWidth() * 0.5f - 2.5f, 18.0f, 5.0f, 204.0f }; }
void Slider::paint(juce::Graphics &g)
{
    auto t = track();
    float y = t.getBottom() - norm(index(), value()) * t.getHeight();
    /* the cap at the resolution the screen shows it, lit from where it stands */
    float phys = g.getInternalContext().getPhysicalPixelScaleFactor();
    float sc = juce::jlimit(1.0f, 4.0f, std::ceil(phys * 2.0f) / 2.0f);
    auto img = jn_art::cap(variant + (juce::uint32)getX() * 13u, sc, (float)getX() + t.getCentreX(), (float)getY() + t.getCentreY());
    g.drawImage(img, juce::Rectangle<float>(t.getCentreX() - jn_art::CAP_CX, y - jn_art::CAP_CY, jn_art::CAP_W, jn_art::CAP_H),
                juce::RectanglePlacement::stretchToFit);
}
void Slider::mouseDown(const juce::MouseEvent &e) { if (hostMenu(e)) return; startV = norm(index(), value()); begin(); }
void Slider::mouseDrag(const juce::MouseEvent &e)
{
    if (menuClick || e.mods.isPopupMenu()) return;
    float sens = track().getHeight() * (e.mods.isShiftDown() ? 5.0f : 1.0f);
    float f = juce::jlimit(0.0f, 1.0f, startV - (float)e.getDistanceFromDragStartY() / sens);
    float m = jn_param_max(index());
    setValue(jn_param_info(index())->kind == PK_CHOICE ? std::round(f * m) : f * m);
}
void Slider::mouseUp(const juce::MouseEvent &) { if (!menuClick) end(); menuClick = false; }
void Slider::mouseDoubleClick(const juce::MouseEvent &e)
{
    if (e.mods.isPopupMenu()) return;
    auto *p = panel.proc.param(index());
    begin(); p->setValueNotifyingHost(p->getDefaultValue()); end();
}
void Slider::mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w)
{
    begin();
    if (jn_param_info(index())->kind == PK_CHOICE) { if (w.deltaY != 0) setValue(value() + ((float) swtd::wheelSteps(this, w))); }
    else setValue(value() + w.deltaY * 0.04f);
    end();
}

/* ------------------------------------------------------------------------------------- knob --- */
Knob::Knob(Panel &p, std::function<int()> t, juce::String l, float d) : Control(p, std::move(t), std::move(l)), diameter(d) {}
void Knob::paint(juce::Graphics &g)
{
    float R = diameter * 0.5f, cx = (float)getWidth() * 0.5f, cy = (float)getHeight() * 0.5f;
    float a = -0.75f * PI + 1.5f * PI * norm(index(), value());
    float sx = std::sin(a), sy = -std::cos(a), r0 = R * 0.25f, r1 = R * 0.74f;
    g.setColour(Colour(0x80000000));
    g.drawLine(cx + sx * r0 - 0.4f, cy + sy * r0 + 0.6f, cx + sx * r1 - 0.4f, cy + sy * r1 + 0.6f, 3.0f);
    g.setColour(Colour(0xfff3f1ea).withAlpha(0.92f));
    g.drawLine(cx + sx * r0, cy + sy * r0, cx + sx * r1, cy + sy * r1, 2.2f);
}
void Knob::mouseDown(const juce::MouseEvent &e) { if (hostMenu(e)) return; startV = value(); begin(); }
void Knob::mouseDrag(const juce::MouseEvent &e)
{
    if (menuClick || e.mods.isPopupMenu()) return;
    float range = jn_param_max(index());
    bool choice = jn_param_info(index())->kind == PK_CHOICE;
    float sens = choice ? 8.0f * range : e.mods.isShiftDown() ? 900.0f : 220.0f;
    float v = startV - (float)e.getDistanceFromDragStartY() / sens * range;
    setValue(choice ? std::round(v) : v);
}
void Knob::mouseUp(const juce::MouseEvent &) { if (!menuClick) end(); menuClick = false; }
void Knob::mouseDoubleClick(const juce::MouseEvent &e)
{
    if (e.mods.isPopupMenu()) return;
    auto *p = panel.proc.param(index());
    begin(); p->setValueNotifyingHost(p->getDefaultValue()); end();
}
void Knob::mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w)
{
    begin();
    if (jn_param_info(index())->kind == PK_CHOICE) { if (w.deltaY != 0) setValue(value() + ((float) swtd::wheelSteps(this, w))); }
    else setValue(value() + w.deltaY * 0.05f);
    end();
}

/* ------------------------------------------------------------------------------------- dial --- */
void Dial::paint(juce::Graphics &g)
{
    /* the finger dimple: turns with the dial */
    float c = (float)getWidth() * 0.5f, T = diameter * 0.5f * 0.84f;
    float dr = T * 0.64f, dd = T * 0.19f;
    float px = c + std::sin(angle) * dr, py = c - std::cos(angle) * dr;
    juce::ColourGradient dim(Colour(0xff040405), px - dd * 0.3f, py + dd * 0.3f, Colour(0xff3d3f43), px + dd * 0.8f, py - dd * 0.7f, true);
    g.setGradientFill(dim); g.fillEllipse(px - dd, py - dd, dd * 2, dd * 2);
    g.setColour(Colour(0x40000000)); g.drawEllipse(px - dd, py - dd, dd * 2, dd * 2, 0.8f);
    g.setColour(Colour(0x24ffffff)); g.drawEllipse(px - dd + 0.4f, py - dd + 0.6f, dd * 2, dd * 2, 0.5f);
}
void Dial::mouseDown(const juce::MouseEvent &e) { last = e.position; acc = 0; }
void Dial::mouseDrag(const juce::MouseEvent &e)
{
    /* turned round its centre (or, simpler, dragged up and down) */
    juce::Point<float> c((float)getWidth() * 0.5f, (float)getHeight() * 0.5f);
    float a0 = std::atan2(last.x - c.x, c.y - last.y), a1 = std::atan2(e.position.x - c.x, c.y - e.position.y);
    float da = a1 - a0;
    if (da > PI) da -= 2 * PI;
    if (da < -PI) da += 2 * PI;
    if (e.position.getDistanceFrom(c) < diameter * 0.12f) da = 0;
    da += (last.y - e.position.y) * 0.012f;
    last = e.position;
    angle += da;
    acc += da;
    int steps = 0;
    const float stepA = 0.16f;
    while (acc >= stepA) { steps++; acc -= stepA; }
    while (acc <= -stepA) { steps--; acc += stepA; }
    panel.valueStep(steps, da / (e.mods.isShiftDown() ? 40.0f : 8.0f));
    repaint();
}
void Dial::mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w)
{
    int s = swtd::wheelSteps(this, w);
    angle += (float)s * 0.16f;
    panel.valueStep(s, w.deltaY * 0.03f);
    repaint();
}

/* ----------------------------------------------------------------------------------- button --- */
void Button::paint(juce::Graphics &g)
{
    auto b = getLocalBounds().toFloat();
    float bw = b.getWidth() - 8.0f, bh = lit && !glow ? b.getHeight() - 30.0f : b.getHeight() - 8.0f;
    auto r = juce::Rectangle<float>(4.0f, b.getHeight() - 4.0f - bh, bw, bh);
    juce::uint32 v = hashOf(label + cap, getX(), getY());
    jn_art::button(g, r, down, v, Colour(0xff6b6e72));
    if (lit && glow) {
        /* lit: a red lamp shining through the cap from behind, its light softly spread */
        shown = juce::jlimit(0.0f, 1.0f, lit());
        if (shown > 0.01f) {
            auto c = r.reduced(3.0f).translated(0, down ? 0.8f : 0.0f);
            juce::ColourGradient glowG(Colour(0xffff3a22).withAlpha(0.62f * shown), c.getCentreX(), c.getCentreY(),
                                       Colour(0x00ff2010), c.getX(), c.getY(), true);
            g.setGradientFill(glowG);
            g.fillRoundedRectangle(c, 2.5f);
        }
    }
    if (capOf) cap = capOf();
    if (cap.isNotEmpty()) {
        auto cf = Fonts::get().heading(cap.length() > 2 ? 10.0f : 13.0f);
        const float cw = juce::GlyphArrangement::getStringWidth(cf, cap), room = r.getWidth() - 8.0f;
        if (cw > room) cf = cf.withHorizontalScale(juce::jmax(0.7f, room / cw));   /* (a long cap a little narrower, never cut) */
        g.setFont(cf);
        g.setColour(glow && shown > 0.5f ? Colour(0xffffd2c4).withAlpha(0.95f) : Colour(0xff1c1d1f).withAlpha(0.85f));
        g.drawText(cap, r.translated(0, down ? 0.8f : 0.0f), juce::Justification::centred);
    }
    if (lit && !glow) jn_art::led(g, { r.getCentreX(), r.getY() - 12.0f }, 3.4f, Colour(0xffff2f1f), shown = juce::jlimit(0.0f, 1.0f, lit()));
}
void Button::mouseDown(const juce::MouseEvent &e)
{
    if (e.mods.isPopupMenu()) { if (param) panel.showHostMenu(param()); return; }
    down = true;
    if (onPress) onPress();
    repaint();
}
void Button::mouseUp(const juce::MouseEvent &) { down = false; repaint(); }

/* a lamp on the palette (the LFO's waves) */
namespace {
class LedC : public juce::Component
{
public:
    LedC(std::function<float()> l, float r) : level(std::move(l)), rad(r) { setInterceptsMouseClicks(false, false); }
    void paint(juce::Graphics &g) override { jn_art::led(g, getLocalBounds().toFloat().getCentre(), rad, Colour(0xffff2f1f), shown = juce::jlimit(0.0f, 1.0f, level())); }
    std::function<float()> level;
    float rad, shown = -1;
};
}

/* -------------------------------------------------------------------------------------- LCD --- */
void Lcd::clear() { memset(fb, 0, sizeof fb); }
void Lcd::fill(int x, int y, int w, int h, uint8_t v)
{
    for (int j = std::max(0, y); j < std::min(DH, y + h); j++)
        for (int i = std::max(0, x); i < std::min(DW, x + w); i++) fb[j][i] = v;
}
void Lcd::frame(int x, int y, int w, int h)
{
    fill(x, y, w, 1); fill(x, y + h - 1, w, 1); fill(x, y, 1, h); fill(x + w - 1, y, 1, h);
}
void Lcd::text(int x, int y, const juce::String &s, bool inverse, int scale)
{
    for (int k = 0; k < s.length(); k++) {
        juce::juce_wchar ch = s[k];
        if (ch < 32 || ch > 126) ch = '?';
        const uint8_t *col = F57[ch - 32];
        for (int cx = 0; cx < 6; cx++)
            for (int cy = 0; cy < 8; cy++) {
                bool on = cx < 5 && (col[cx] >> cy) & 1;
                if (inverse) on = !on;
                if (!on && !inverse) continue;
                for (int sy = 0; sy < scale; sy++)
                    for (int sx = 0; sx < scale; sx++) {
                        int px = x + (k * 6 + cx) * scale + sx, py = y + cy * scale + sy;
                        if (px >= 0 && px < DW && py >= 0 && py < DH) fb[py][px] = on ? 1 : 0;
                    }
            }
    }
}
void Lcd::bar(int x, int y, int w, int h, float f)
{
    frame(x, y, w, h);
    int n = (int)std::lround(juce::jlimit(0.0f, 1.0f, f) * (float)(w - 4));
    fill(x + 2, y + 2, n, h - 4);
}

static juce::String patchNumber(JnProcessor &P, int prog)
{
    if (prog < JN_NPRESETS) return "I-" + juce::String(prog + 1).paddedLeft('0', 2);
    return "U-" + juce::String(prog - JN_NPRESETS + 1).paddedLeft('0', 2);
    (void)P;
}

void Lcd::compose()
{
    clear();
    auto &P = panel.proc;
    juce::uint32 now = juce::Time::getMillisecondCounter();
    int prog = P.currentPatch();
    /* a message (WRITE's answer) */
    if (panel.message.isNotEmpty() && now - panel.messageAt < 1800) {
        fill(0, 0, DW, 9); text(2, 1, "MESSAGE", true);
        text(4, 22, panel.message.substring(0, 20).toUpperCase(), false, 2);
        return;
    }
    if (panel.nameEntry && panel.nameEntry->isVisible()) {
        fill(0, 0, DW, 9); text(2, 1, "WRITE  " + patchNumber(P, P.numPatches()) + "  NAME:", true);
        text(2, 52, "ENTER: WRITE    ESC: CANCEL");
        return;
    }
    /* a control just moved: its name and value, large */
    bool spy = panel.lastTouched >= 0 && now - panel.touchedAt < 1600;
    if (spy) {
        int i = panel.lastTouched;
        int t = jn_param_tone(i);
        juce::String nm = (t >= 0 ? juce::String::charToString((juce::juce_wchar)('A' + t)) + " " : juce::String()) + jn_param_label(i);
        fill(0, 0, DW, 9); text(2, 1, nm.toUpperCase(), true);
        juce::String val = jnValueText(i, P.value(i)).toUpperCase();
        text(2, 16, val.substring(0, 20), false, 2);
        auto kind = jn_param_info(i)->kind;
        if (kind == PK_SLIDER || kind == PK_BIPOLAR) {
            bar(2, 44, DW - 4, 9, norm(i, P.value(i)));
            if (kind == PK_BIPOLAR) fill(DW / 2, 42, 1, 13);
        } else if (kind == PK_CHOICE) {
            int n = jn_param_info(i)->count, k = (int)std::lround(P.value(i));
            float w = (float)(DW - 4) / (float)n;
            for (int q = 0; q < n; q++) {
                int x0 = 2 + (int)(w * (float)q), x1 = 2 + (int)(w * (float)(q + 1)) - 2;
                if (q == k) fill(x0, 44, x1 - x0, 9); else frame(x0, 47, x1 - x0, 3);
            }
        }
        return;
    }
    if (panel.mode == Panel::PLAY) {
        fill(0, 0, 37, 9); text(2, 1, "PATCH", true);
        text(42, 1, patchNumber(P, prog));
        juce::String cat = prog < JN_NPRESETS ? JN_PRESETS[prog].category : "USER";
        text(DW - 6 * cat.length() - 1, 1, cat);
        juce::String name = P.getProgramName(prog);
        text(0, 12, name.substring(0, 20), false, 2);
        fill(0, 31, DW, 1);
        for (int t = 0; t < JN_NTONE; t++) {
            bool on = P.value(TP(t, TP_ON)) > 0.5f;
            int x = t * 60, w = 59;
            int wv = juce::jlimit(0, JN_NWAVE - 1, (int)std::lround(P.value(TP(t, TP_WAVE))));
            juce::String wn = juce::String(JN_WAVES[wv].name).toUpperCase().removeCharacters(" .").substring(0, 7);
            /* (a USER WAVE in use: its file's name instead) */
            if (P.userWave[t].data.size() >= 2 && P.value(P_USER_A + t) > 0.5f)
                wn = P.userWave[t].name.toUpperCase().removeCharacters(" ._-").substring(0, 7);
            juce::String s = juce::String::charToString((juce::juce_wchar)('A' + t)) + " " + (on ? wn : juce::String("OFF"));
            if (on) { fill(x, 34, w, 10); text(x + 2, 35, s, true); }
            else { frame(x, 34, w, 10); text(x + 2, 35, s); }
            if (t == panel.tone()) fill(x + 2, 45, w - 4, 1);
            float m = P.toneMeter[t].load();
            if (on && m > 0.003f) fill(x + w - 4, 44 - (int)juce::jlimit(1.0f, 9.0f, m * 12.0f), 2, (int)juce::jlimit(1.0f, 9.0f, m * 12.0f));
        }
        int ab = juce::jlimit(0, 5, (int)std::lround(P.value(P_STRUCT_AB))), cd = juce::jlimit(0, 5, (int)std::lround(P.value(P_STRUCT_CD)));
        text(0, 48, "AB:TYPE" + juce::String(ab + 1) + " CD:TYPE" + juce::String(cd + 1));
        juce::String vc = "VOICE " + juce::String(P.voices.load()).paddedLeft('0', 2);
        text(DW - 6 * vc.length() - 1, 48, vc);
        static const char *const FX[7] = { "DS", "PH", "SP", "EH", "CH", "DL", "RV" };
        static const int FP[7] = { P_DS_ON, P_PH_ON, P_SP_ON, P_EH_ON, P_CH_ON, P_DL_ON, P_RV_ON };
        for (int k = 0; k < 7; k++) {
            bool on = P.value(FP[k]) > 0.5f;
            int x = k * 18;
            if (on) { fill(x, 56, 15, 8); text(x + 2, 56, FX[k], true); } else text(x + 2, 56, FX[k]);
        }
        juce::String oct = "OCT " + jnValueText(P_OCTAVE, P.value(P_OCTAVE));
        text(DW - 6 * oct.length() - 1, 57, oct);
        return;
    }
    /* EDIT, COMMON, EFX: the page, its rows, the cursor */
    auto pages = panel.pages(panel.mode);
    int pg = juce::jlimit(0, (int)pages.size() - 1, panel.page[panel.mode]);
    const Page &page = pages[(size_t)pg];
    juce::String tag = panel.mode == Panel::EDIT ? "EDIT " + juce::String::charToString((juce::juce_wchar)('A' + panel.tone()))
                     : panel.mode == Panel::COMMON ? "COMMON" : "EFX";
    int tw = 6 * tag.length() + 3;
    fill(0, 0, tw, 9); text(2, 1, tag, true);
    text(tw + 5, 1, page.title);
    juce::String pn = juce::String(pg + 1) + "/" + juce::String((int)pages.size());
    text(DW - 6 * pn.length() - 1, 1, pn);
    fill(0, 10, DW, 1);
    int cur = juce::jlimit(0, juce::jmax(0, (int)page.items.size() - 1), panel.cursor[panel.mode]);
    for (int r = 0; r < (int)page.items.size(); r++) {
        int p = panel.itemParam(page.items[(size_t)r]);
        if (p < 0) continue;
        int y = 13 + r * 13;
        bool sel = r == cur;
        if (sel) fill(0, y - 2, DW, 12);
        text(3, y, juce::String(jn_param_label(p)).substring(0, 21), sel);
        juce::String v = jnValueText(p, P.value(p)).toUpperCase();
        text(DW - 3 - 6 * v.length(), y, v, sel);
        auto kind = jn_param_info(p)->kind;
        if ((kind == PK_SLIDER || kind == PK_BIPOLAR) && v.length() <= 8) {
            int bx = 132, bw = DW - 3 - 6 * 9 - bx - 2;
            float f = norm(p, P.value(p));
            /* (drawn in the row's colour: inverse when the cursor is on it) */
            uint8_t on = sel ? 0 : 1;
            for (int i = 0; i < bw; i++) { fb[y][bx + i] = on; fb[y + 6][bx + i] = on; }
            for (int j = 0; j < 7; j++) { fb[y + j][bx] = on; fb[y + j][bx + bw - 1] = on; }
            int n = (int)std::lround(f * (float)(bw - 4));
            for (int j = 2; j < 5; j++) for (int i = 0; i < n; i++) fb[y + j][bx + 2 + i] = on;
        }
    }
}

bool Lcd::refresh()
{
    compose();
    if (memcmp(fb, shownFb, sizeof fb) == 0) return false;
    memcpy(shownFb, fb, sizeof fb);
    return true;
}

void Lcd::paint(juce::Graphics &g)
{
    refresh();                               /* (what it shows now, also when painted before the timer came by) */
    auto r = getLocalBounds().toFloat();
    jn_art::lcdBackground(g, r);
    auto in = r.reduced(10.0f, 8.0f);
    /* the dots as rectangles at their exact places (not an image scaled afterwards): every dot the same size, the
       same gap, sharp at any zoom and on any screen - no dots merged or cut short. The unlit ones faintly there, as
       on a real LCD; under the lit ones their soft shadow on the backlight (the crystal sits a hair above it). */
    const float cw = in.getWidth() / (float)DW, ch = in.getHeight() / (float)DH;
    /* every dot edge snapped to a whole screen pixel: at small sizes (and at 125 / 150 % Windows scaling) a dot is
       only 2 - 3 pixels, and dots at fractional places came out uneven and smeared - the letters fell apart. Below
       ~3.5 pixels a dot the dots touch (a crisp pixel font, no grid); above it a gap of whole pixels, as before. */
    const float phys = juce::jmax(0.25f, g.getInternalContext().getPhysicalPixelScaleFactor());
    const float ts = juce::jmax(0.01f, juce::Component::getApproximateScaleFactorForComponent(this));
    const auto o = localPointToGlobal(juce::Point<float>()) * (phys / ts);
    auto sx = [&](float v) { return ((float)std::round(o.x + v * phys) - o.x) / phys; };
    auto sy = [&](float v) { return ((float)std::round(o.y + v * phys) - o.y) / phys; };
    const float pitch = juce::jmin(cw, ch) * phys;
    const bool grid = pitch >= 3.5f;
    const float gap = grid ? juce::jmax(1.0f, std::round(pitch * 0.17f)) / phys : 0.0f;
    float xs[DW + 1], ys[DH + 1];
    for (int x = 0; x <= DW; x++) xs[x] = sx(in.getX() + (float)x * cw);
    for (int y = 0; y <= DH; y++) ys[y] = sy(in.getY() + (float)y * ch);
    juce::RectangleList<float> lit, dim;
    lit.ensureStorageAllocated(DW * DH / 3);
    dim.ensureStorageAllocated(DW * DH);
    for (int y = 0; y < DH; y++)
        for (int x = 0; x < DW; x++) {
            juce::Rectangle<float> d(xs[x], ys[y], juce::jmax(1.0f / phys, xs[x + 1] - xs[x] - gap),
                                     juce::jmax(1.0f / phys, ys[y + 1] - ys[y] - gap));
            if (fb[y][x]) lit.addWithoutMerging(d);
            else if (grid) dim.addWithoutMerging(d);
        }
    if (grid) {
        g.setColour(juce::Colour(0x14100a00));
        g.fillRectList(dim);
        /* the soft shadow under the lit dots, whole pixels too */
        const float sh = juce::jmax(1.0f, std::round(pitch * 0.22f)) / phys;
        g.setColour(juce::Colour(0x2e120800));
        auto shadow = lit;
        shadow.offsetAll(sh, sh);
        g.fillRectList(shadow);
    }
    g.setColour(juce::Colour(0xec1a1208));
    g.fillRectList(lit);
    jn_art::lcdGlass(g, r, panel.lamp);
}

int Lcd::rowAt(float y) const
{
    auto in = getLocalBounds().toFloat().reduced(10.0f, 8.0f);
    float dy = (y - in.getY()) / in.getHeight() * (float)DH;
    int r = (int)std::floor((dy - 11.0f) / 13.0f);
    return dy < 11.0f ? -1 : juce::jlimit(0, 3, r);
}

juce::Point<int> Lcd::dotAt(juce::Point<float> p) const
{
    auto in = getLocalBounds().toFloat().reduced(10.0f, 8.0f);
    return { (int)std::floor((p.x - in.getX()) / in.getWidth() * (float)DW), (int)std::floor((p.y - in.getY()) / in.getHeight() * (float)DH) };
}

/* PLAY: the elements on the LCD that can be clicked (as compose() lays them out) */
static const int LCD_FX_P[7] = { P_DS_ON, P_PH_ON, P_SP_ON, P_EH_ON, P_CH_ON, P_DL_ON, P_RV_ON };
int Lcd::playParamAt(juce::Point<int> d) const
{
    if (d.y >= 33 && d.y <= 46 && d.x >= 0 && d.x < DW) return TP(juce::jlimit(0, JN_NTONE - 1, d.x / 60), TP_ON);   /* the tones */
    if (d.y >= 47 && d.y <= 55 && d.x >= 0 && d.x < 54) return P_STRUCT_AB;
    if (d.y >= 47 && d.y <= 55 && d.x >= 54 && d.x < 108) return P_STRUCT_CD;
    if (d.y >= 56 && d.x >= 0 && d.x < 7 * 18) return LCD_FX_P[juce::jlimit(0, 6, d.x / 18)];                         /* the effects */
    if (d.y >= 56 && d.x >= DW - 48) return P_OCTAVE;
    return -1;
}

void Lcd::setParam(int p, float v)
{
    auto *pr = panel.proc.param(p);
    swtd::gestureBegin(pr);
    panel.proc.setValue(p, v);
    swtd::gestureEnd(pr);
    panel.touched(p);
    repaint();
}

void Lcd::mouseMove(const juce::MouseEvent &e)
{
    bool hand = panel.mode == Panel::PLAY ? true : dotAt(e.position).y < 11 || rowAt(e.position.y) >= 0;
    setMouseCursor(hand ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}

void Lcd::mouseDown(const juce::MouseEvent &e)
{
    dragRow = -1; dragParam = -1;
    const auto d = dotAt(e.position);
    if (panel.mode == Panel::PLAY) {
        /* the patch's line opens the patch list; the tones, structures, effects and octave each do what they show */
        const int p = playParamAt(d);
        if (p < 0) { if (!e.mods.isPopupMenu()) panel.choosePatch(); return; }
        if (e.mods.isPopupMenu()) { panel.showHostMenu(p); return; }
        if (p == TP(0, TP_ON) || p == TP(1, TP_ON) || p == TP(2, TP_ON) || p == TP(3, TP_ON)) {
            /* a click picks the tone to edit; a click on the tone already picked (so: a double-click) switches it on / off */
            const int t = juce::jlimit(0, JN_NTONE - 1, d.x / 60);
            if (t != panel.tone()) setParam(P_EDIT_TONE, (float)t);
            else setParam(p, panel.proc.value(p) > 0.5f ? 0.0f : 1.0f);
            return;
        }
        const auto *info = jn_param_info(p);
        if (info->kind == PK_SWITCH) { setParam(p, panel.proc.value(p) > 0.5f ? 0.0f : 1.0f); return; }
        /* the structures and the octave: one step up (Shift: down), round again at the end */
        const float lo = 0.0f, hi = jn_param_max(p);
        float v = std::round(panel.proc.value(p)) + (e.mods.isShiftDown() ? -1.0f : 1.0f);
        if (v > hi) v = lo;
        if (v < lo) v = hi;
        setParam(p, v);
        return;
    }
    /* EDIT, COMMON, EFX: the title line turns the pages (left half back, right half on) */
    if (d.y < 11) { if (!e.mods.isPopupMenu()) panel.pageStep(d.x < DW / 2 ? -1 : 1); return; }
    int r = rowAt(e.position.y);
    const Page &page = panel.currentPage();
    if (r < 0 || r >= (int)page.items.size()) return;
    int p = panel.itemParam(page.items[(size_t)r]);
    if (p < 0) return;
    panel.cursor[panel.mode] = r;
    if (e.mods.isPopupMenu()) { panel.showHostMenu(p); return; }
    dragRow = r; dragParam = p;
    dragStart = e.position.y; dragV = panel.proc.value(p);
    swtd::gestureBegin(panel.proc.param(p));
    repaint();
}
void Lcd::mouseDrag(const juce::MouseEvent &e)
{
    if (dragParam < 0) return;
    float range = jn_param_max(dragParam);
    bool stepped = jn_param_info(dragParam)->kind == PK_CHOICE || jn_param_info(dragParam)->kind == PK_SWITCH;
    float dy = dragStart - e.position.y;
    float v = stepped ? dragV + std::round(dy / 10.0f) : dragV + dy / (e.mods.isShiftDown() ? 800.0f : 200.0f) * range;
    panel.proc.setValue(dragParam, v);
}
void Lcd::mouseUp(const juce::MouseEvent &)
{
    if (dragParam >= 0) swtd::gestureEnd(panel.proc.param(dragParam));
    dragParam = -1;
}
void Lcd::mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w)
{
    panel.valueStep(swtd::wheelSteps(this, w), w.deltaY * 0.03f);
}

/* -------------------------------------------------------------------------------- the pages --- */
static Item T_(int p) { return { p, true }; }
static Item C_(int p) { return { p, false }; }
static Item U_(int p) { return { p, false, true }; }   /* (the edited tone's USER WAVE settings) */

std::vector<Page> Panel::pages(Mode m) const
{
    switch (m) {
    case EDIT:
        return { { "TONE", { T_(TP_ON), T_(TP_KEY_LO), T_(TP_KEY_HI), T_(TP_HOLD) } },
                 { "VELO RANGE", { T_(TP_VR_MODE), T_(TP_VR_POINT), T_(TP_VR_FADE), T_(TP_VCURVE) } },
                 { "WG WAVE", { T_(TP_WAVE), T_(TP_FXM_COLOR), T_(TP_FXM_DEPTH), T_(TP_SYNC) } },
                 { "USER WAVE", { U_(P_USER_A), U_(P_ULOOP_A), U_(P_ULS_A), U_(P_ULE_A) } },
                 { "TONE DELAY", { T_(TP_TD_MODE), T_(TP_TD_TIME) } },
                 { "WG PITCH", { T_(TP_COARSE), T_(TP_FINE), T_(TP_RANDOM), T_(TP_PKF) } },
                 { "WG PITCH 2", { T_(TP_BENDER), T_(TP_PE_DEPTH), T_(TP_PE_VELO), T_(TP_PE_TVELO) } },
                 { "PITCH ENV", { T_(TP_PE_L0), T_(TP_PE_T1), T_(TP_PE_L1), T_(TP_PE_T2) } },
                 { "PITCH ENV 2", { T_(TP_PE_LS), T_(TP_PE_T3), T_(TP_PE_L3), T_(TP_PE_TKF) } },
                 { "TVF", { T_(TP_F_MODE), T_(TP_CUTOFF), T_(TP_RES), T_(TP_F_KF) } },
                 { "TVF ENV DEPTH", { T_(TP_F_ENV), T_(TP_F_VELO), T_(TP_F_TVELO), T_(TP_F_TKF) } },
                 { "TVF ENV", { T_(TP_FE_T1), T_(TP_FE_L1), T_(TP_FE_T2), T_(TP_FE_L2) } },
                 { "TVF ENV 2", { T_(TP_FE_T3), T_(TP_FE_LS), T_(TP_FE_T4), T_(TP_FE_L4) } },
                 { "TVA", { T_(TP_LEVEL), T_(TP_VELO), T_(TP_A_TVELO), T_(TP_A_TKF) } },
                 { "TVA PAN", { T_(TP_PAN), T_(TP_PAN_MODE), T_(TP_PAN_KF) } },
                 { "TVA BIAS", { T_(TP_BIAS_DIR), T_(TP_BIAS_PT), T_(TP_BIAS_LVL) } },
                 { "TVA ENV", { T_(TP_AE_T1), T_(TP_AE_L1), T_(TP_AE_T2), T_(TP_AE_L2) } },
                 { "TVA ENV 2", { T_(TP_AE_T3), T_(TP_AE_LS), T_(TP_AE_T4) } },
                 { "LFO 1", { T_(TP_L1_WAVE), T_(TP_L1_RATE), T_(TP_L1_DELAY), T_(TP_L1_FADE) } },
                 { "LFO 1 2", { T_(TP_L1_OFS), T_(TP_L1_KEY) } },
                 { "LFO 1 DEPTH", { T_(TP_L1_PITCH), T_(TP_L1_TVF), T_(TP_L1_TVA) } },
                 { "LFO 2", { T_(TP_L2_WAVE), T_(TP_L2_RATE), T_(TP_L2_DELAY), T_(TP_L2_FADE) } },
                 { "LFO 2 2", { T_(TP_L2_OFS), T_(TP_L2_KEY) } },
                 { "LFO 2 DEPTH", { T_(TP_L2_PITCH), T_(TP_L2_TVF), T_(TP_L2_TVA) } },
                 { "CONTROL 1", { T_(TP_C1_D1), T_(TP_C1_A1), T_(TP_C1_D2), T_(TP_C1_A2) } },
                 { "CONTROL 1 2", { T_(TP_C1_D3), T_(TP_C1_A3), T_(TP_C1_D4), T_(TP_C1_A4) } },
                 { "CONTROL 2", { T_(TP_C2_D1), T_(TP_C2_A1), T_(TP_C2_D2), T_(TP_C2_A2) } },
                 { "CONTROL 2 2", { T_(TP_C2_D3), T_(TP_C2_A3), T_(TP_C2_D4), T_(TP_C2_A4) } } };
    case COMMON:
        return { { "COMMON", { C_(P_LEVEL), C_(P_PAN), C_(P_OCTAVE), C_(P_ANALOG) } },
                 { "STRUCTURE", { C_(P_STRUCT_AB), C_(P_STRUCT_CD), C_(P_PRIORITY) } },
                 { "SOLO", { C_(P_SOLO), C_(P_LEGATO), C_(P_SYNC_MASTER) } },
                 { "PORTAMENTO", { C_(P_PORTA), C_(P_PORTA_MODE), C_(P_PORTA_TYPE), C_(P_PORTA_TIME) } },
                 { "BENDER", { C_(P_BEND_DN), C_(P_BEND_UP) } },
                 { "CONTROL", { C_(P_CSRC1), C_(P_CSRC2) } },
                 { "EQ", { C_(P_EQ_LOWF), C_(P_EQ_LOW), C_(P_EQ_HIGHF), C_(P_EQ_HIGH) } },
                 { "EQ MID", { C_(P_EQ_MIDF), C_(P_EQ_MIDQ), C_(P_EQ_MID) } },
                 { "MASTER", { C_(P_TUNE), C_(P_VOLUME) } },
                 { "LO-FI", { C_(P_LOFI), C_(P_UHOLD) } } };
    case EFX:
        return { { "EFX", { C_(P_A_SEQ), C_(P_B_SEQ), C_(P_FX_BAL) } },
                 { "FX CTRL 1", { C_(P_FXC1_SRC), C_(P_FXC1_DST), C_(P_FXC1_AMT) } },
                 { "FX CTRL 2", { C_(P_FXC2_SRC), C_(P_FXC2_DST), C_(P_FXC2_AMT) } },
                 { "DISTORTION", { C_(P_DS_ON), C_(P_DS_TYPE), C_(P_DS_DRIVE), C_(P_DS_LEVEL) } },
                 { "PHASER", { C_(P_PH_ON), C_(P_PH_MANUAL), C_(P_PH_RATE), C_(P_PH_DEPTH) } },
                 { "PHASER 2", { C_(P_PH_RES), C_(P_PH_MIX) } },
                 { "SPECTRUM", { C_(P_SP_ON), C_(P_SP_WIDTH), C_(P_SP_B1), C_(P_SP_B2) } },
                 { "SPECTRUM 2", { C_(P_SP_B3), C_(P_SP_B4), C_(P_SP_B5), C_(P_SP_B6) } },
                 { "ENHANCER", { C_(P_EH_ON), C_(P_EH_SENS), C_(P_EH_MIX) } },
                 { "CHORUS", { C_(P_CH_ON), C_(P_CH_RATE), C_(P_CH_DEPTH), C_(P_CH_DELAY) } },
                 { "CHORUS 2", { C_(P_CH_FB), C_(P_CH_LEVEL) } },
                 { "DELAY", { C_(P_DL_ON), C_(P_DL_FB) } },
                 { "DELAY TAPS", { C_(P_DL_CTAP), C_(P_DL_LTAP), C_(P_DL_RTAP) } },
                 { "DELAY LEVELS", { C_(P_DL_CLVL), C_(P_DL_LLVL), C_(P_DL_RLVL) } },
                 { "REVERB", { C_(P_RV_ON), C_(P_RV_TYPE), C_(P_RV_PRE), C_(P_RV_ER) } },
                 { "REVERB 2", { C_(P_RV_TIME), C_(P_RV_HF), C_(P_RV_LEVEL) } } };
    default: return { { "", {} } };
    }
}

const Page &Panel::currentPage() const
{
    static std::vector<Page> held;
    held = pages(mode);
    return held[(size_t)juce::jlimit(0, (int)held.size() - 1, page[mode])];
}
int Panel::cursorParam() const
{
    if (mode == PLAY) return -1;
    const Page &p = currentPage();
    if (p.items.empty()) return -1;
    return itemParam(p.items[(size_t)juce::jlimit(0, (int)p.items.size() - 1, cursor[mode])]);
}

void Panel::valueStep(int steps, float fine)
{
    if (mode == PLAY) {
        if (!steps) return;
        int n = proc.numPatches();
        proc.loadPatch(((proc.currentPatch() + steps) % n + n) % n);
        lastTouched = -1;
        lcd.repaint();
        return;
    }
    int i = cursorParam();
    if (i < 0) return;
    auto *pr = proc.param(i);
    auto kind = jn_param_info(i)->kind;
    swtd::gestureBegin(pr);
    if (kind == PK_CHOICE || kind == PK_SWITCH) { if (steps) proc.setValue(i, proc.value(i) + (float)steps); }
    else proc.setValue(i, proc.value(i) + (fine != 0.0f ? fine : (float)steps * 0.01f));
    swtd::gestureEnd(pr);
    lcd.repaint();
}
void Panel::pageStep(int d)
{
    if (mode == PLAY) { valueStep(d, 0); return; }
    int n = (int)pages(mode).size();
    page[mode] = ((page[mode] + d) % n + n) % n;
    cursor[mode] = 0;
    lastTouched = -1;
    lcd.repaint();
}
void Panel::cursorStep(int d)
{
    if (mode == PLAY) return;
    int n = (int)currentPage().items.size();
    if (n == 0) return;
    int c = cursor[mode] + d;
    if (c < 0) { pageStep(-1); cursor[mode] = (int)currentPage().items.size() - 1; return; }
    if (c >= n) { pageStep(1); return; }
    cursor[mode] = c;
    lastTouched = -1;
    lcd.repaint();
}
void Panel::setMode(Mode m)
{
    mode = m;
    lastTouched = -1;
    lcd.repaint();
}

void Panel::showHostMenu(int i)
{
    /* the host's own menu for this parameter: MIDI learn, automation */
    if (i < 0) return;
    swtd::MidiLearn::showMenuFor(*this, proc.param(i));   /* MIDI Learn / Forget MIDI, then the host's menu */
}

void Panel::choosePatch()
{
    juce::PopupMenu m;
    juce::StringArray cats;
    for (int i = 0; i < JN_NPRESETS; i++) cats.addIfNotAlreadyThere(JN_PRESETS[i].category);
    int cur = proc.currentPatch();
    for (auto &c : cats) {
        juce::PopupMenu sub;
        for (int i = 0; i < JN_NPRESETS; i++)
            if (c == JN_PRESETS[i].category) sub.addItem(i + 1, patchNumber(proc, i) + "  " + JN_PRESETS[i].name, true, i == cur);
        m.addSubMenu(c, sub);
    }
    if (!proc.userPresets.empty()) {
        juce::PopupMenu sub;
        swtd::presets::addGrouped(sub, proc.userCategories, cur - JN_NPRESETS, [&](juce::PopupMenu &t, int i) {
            t.addItem(JN_NPRESETS + i + 1, patchNumber(proc, JN_NPRESETS + i) + "  " + proc.userPresets[(size_t)i].name, true, JN_NPRESETS + i == cur);
        });
        m.addSubMenu("USER", sub);
    }
    m.addSeparator();
    m.addItem(900001, "Open patch folder");
    m.addItem(900002, "Import patchs... (.jdn files or a .zip)");
    m.addSeparator();
    m.addItem(900000, "MPE (each note its own bend, pressure, slide)", true, proc.mpeOn.load());
    proc.mpeSlide.addTo(m, 900200, proc.mpeOn.load());
    {   /* VCM: each voice its own small, fixed character, as on an instrument built from voice cards */
        juce::PopupMenu vm;
        const float cur = proc.apvts.getRawParameterValue("vcm")->load();
        for (int k = 0; k <= 4; k++)
            vm.addItem(900100 + k, k == 0 ? juce::String("OFF") : juce::String(k * 25) + " %", true, std::abs(cur - (float)(k * 25)) < 12.5f);
        m.addSubMenu("VCM (each voice its own character)", vm);
    }
    juce::Component::SafePointer<Panel> self(this);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&lcd), [self](int r) {
        if (self == nullptr || r <= 0) return;
        if (r == 900000) { self->proc.mpeOn = !self->proc.mpeOn.load(); return; }
        if (self->proc.mpeSlide.handle(r, 900200)) return;
        if (r == 900001) { pfio::open(self->proc.presetFolder()); return; }
        if (r == 900002) {
            auto *pr = &self->proc;
            pfio::choose(*self, pr->presetFolder(), ".jdn", "patch", [pr] { pr->loadUserPresets(); });
            return;
        }
        if (r >= 900100 && r <= 900104) {
            if (auto *vp = self->proc.apvts.getParameter("vcm")) vp->setValueNotifyingHost(vp->convertTo0to1((float)((r - 900100) * 25)));
            return;
        }
        self->proc.loadPatch(r - 1);
        self->lcd.repaint();
    });
}

void Panel::startWrite()
{
    if (!nameEntry) {
        nameEntry = std::make_unique<juce::TextEditor>();
        nameEntry->setFont(juce::Font(juce::FontOptions(Fonts::get().mono).withHeight(34.0f)));
        nameEntry->setColour(juce::TextEditor::backgroundColourId, Colour(0x00000000));
        nameEntry->setColour(juce::TextEditor::outlineColourId, Colour(0x00000000));
        nameEntry->setColour(juce::TextEditor::focusedOutlineColourId, Colour(0x601a2410));
        nameEntry->setColour(juce::TextEditor::textColourId, Colour(0xe0141c08));
        nameEntry->setColour(juce::CaretComponent::caretColourId, Colour(0xff141c08));
        nameEntry->setInputRestrictions(16);
        nameEntry->setJustification(juce::Justification::centredLeft);
        addChildComponent(*nameEntry);
        nameEntry->onReturnKey = [this] {
            auto name = nameEntry->getText();
            nameEntry->setVisible(false);
            int r = proc.savePreset(name);
            message = r >= 0 ? "WRITTEN: " + name.trim().toUpperCase() : "NOT WRITTEN";
            messageAt = juce::Time::getMillisecondCounter();
            lcd.repaint();
        };
        nameEntry->onEscapeKey = [this] { nameEntry->setVisible(false); lcd.repaint(); };
        nameEntry->onFocusLost = [this] { nameEntry->setVisible(false); lcd.repaint(); };
    }
    auto b = lcd.getBounds();
    nameEntry->setBounds(b.getX() + 18, b.getY() + 46, b.getWidth() - 36, 64);
    juce::String nm = proc.getProgramName(proc.currentPatch());
    nameEntry->setText(nm == "INIT" ? "" : nm, false);
    nameEntry->setVisible(true);
    nameEntry->grabKeyboardFocus();
    nameEntry->selectAll();
    lcd.repaint();
}

/* ------------------------------------------------------------------------------------ panel --- */
Panel::Panel(JnProcessor &p) : proc(p)
{
    lamp = { jn_art::LAMP.lx, jn_art::LAMP.ly };
    setSize(W, H);
    build();
    tag = swtd::soft(juce::ImageCache::getFromMemory(BinaryData::swtdr34mztag_png, BinaryData::swtdr34mztag_pngSize));
    startTimerHz(30);
}
Panel::~Panel()
{
    stopTimer();
    abortUpgrade.store(true);
    if (upgrader.joinable()) upgrader.join();
}

void Panel::touched(int i)
{
    /* (what the cursor is on shows in its row: no need to show it large) */
    if (mode != PLAY && i == cursorParam()) return;
    lastTouched = i; touchedAt = juce::Time::getMillisecondCounter();
    lcd.repaint();
}

Slider *Panel::slider(std::function<int()> t, const juce::String &label, float x, float y)
{
    auto *s = new Slider(*this, std::move(t), label);
    owned.emplace_back(s); addAndMakeVisible(s); sliders.push_back(s); controls.push_back(s);
    s->setBounds((int)x - 30, (int)y, 60, 252);
    text(x, y - 10.0f, label, 10.5f, 1);
    return s;
}
Knob *Panel::knob(std::function<int()> t, const juce::String &label, float x, float y, float d)
{
    auto *k = new Knob(*this, std::move(t), label, d);
    owned.emplace_back(k); addAndMakeVisible(k); knobs.push_back(k); controls.push_back(k);
    float s = d + 16.0f;
    k->setBounds((int)std::lround(x - s * 0.5f), (int)std::lround(y - s * 0.5f), (int)s, (int)s);
    return k;
}
Button *Panel::button(const juce::String &label, float x, float y, float w, float h, std::function<void()> f)
{
    auto *b = new Button(*this, label);
    owned.emplace_back(b); addAndMakeVisible(b); buttons.push_back(b);
    b->setBounds((int)(x - w * 0.5f - 4), (int)(y - h * 0.5f - 4), (int)w + 8, (int)h + 8);
    b->onPress = std::move(f);
    return b;
}

/* the folder a file was last loaded from (kept for every instance and the next session) */
static juce::File lastFolder(const char *key)
{
    juce::PropertiesFile pf(swtd::HelpSettings::options());   /* opened, read, closed: no static file (FL hang) */
    juce::File f(pf.getValue(juce::String("jein.") + key));
    return f.isDirectory() ? f : juce::File::getSpecialLocation(juce::File::userDocumentsDirectory);
}
static void rememberFolder(const char *key, const juce::File &file)
{
    juce::PropertiesFile pf(swtd::HelpSettings::options());
    pf.setValue(juce::String("jein.") + key, file.getParentDirectory().getFullPathName());
    pf.saveIfNeeded();
}

static bool isWaveFile(const juce::String &f)
{
    return f.endsWithIgnoreCase(".wav") || f.endsWithIgnoreCase(".aif") || f.endsWithIgnoreCase(".aiff");
}
bool Panel::isInterestedInFileDrag(const juce::StringArray &files)
{
    for (auto &f : files) if (isWaveFile(f)) return true;
    return false;
}
void Panel::filesDropped(const juce::StringArray &files, int, int)
{
    for (auto &f : files) if (isWaveFile(f)) { loadUserWave(juce::File(f)); return; }   /* (a wave: the edited tone's USER WAVE) */
}

void Panel::loadUserWave(const juce::File &f)
{
    int t = tone();
    bool ok = proc.loadUserWave(t, f);
    const auto &w = proc.userWave[t];
    message = ok ? juce::String::charToString((juce::juce_wchar)('A' + t)) + (w.data.size() <= 4096 ? " CYCLE " : " SAMPLE ") + w.name.toUpperCase().substring(0, 10)
                 : "NOT A WAV/AIFF";
    messageAt = juce::Time::getMillisecondCounter();
    lcd.repaint();
}

void Panel::userWaveMenu(juce::Component *at)
{
    const int t = tone();
    const auto &w = proc.userWave[t];
    const bool has = w.data.size() >= 2, on = proc.value(P_USER_A + t) > 0.5f;
    juce::PopupMenu m;
    m.addSectionHeader(juce::String("TONE ") + juce::String::charToString((juce::juce_wchar)('A' + t)) + " USER WAVE");
    if (has)
        m.addItem(-1, w.name + (w.data.size() <= 4096 ? "  (single cycle)" : w.le > w.ls ? "  (sample, looped)" : "  (sample)"), false, false);
    m.addItem(1, "Load WAV / AIFF ...");
    m.addItem(2, "Use it", has, on);
    m.addItem(3, "Clear", has);
    juce::Component::SafePointer<Panel> self(this);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(at), [self, t](int r) {
        if (!self) return;
        if (r == 1) {
            self->chooser = std::make_unique<juce::FileChooser>("A wave of your own (a single cycle or a sample)",
                                                                lastFolder("wavedir"), "*.wav;*.aif;*.aiff");
            self->chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                       [self](const juce::FileChooser &fc) {
                                           if (self && fc.getResult().existsAsFile()) {
                                               rememberFolder("wavedir", fc.getResult());
                                               self->loadUserWave(fc.getResult());
                                           }
                                       });
        } else if (r == 2)
            self->proc.setValue(P_USER_A + t, self->proc.value(P_USER_A + t) > 0.5f ? 0.0f : 1.0f);
        else if (r == 3)
            self->proc.clearUserWave(t);
    });
}

void Panel::build()
{
    auto T = [this](int p) { return [this, p] { return tp(p); }; };
    auto G = [](int p) { return [p] { return p; }; };
    /* a button with its LED: the button's bounds grown up to hold the LED */
    auto withLed = [](Button *b, std::function<float()> l) {
        b->lit = std::move(l);
        auto r = b->getBounds();
        b->setBounds(r.withTop(r.getY() - 22));
    };
    auto ledC = [this](std::function<float()> l, float x, float y) {
        auto *c = new LedC(std::move(l), 3.0f);
        owned.emplace_back(c); addAndMakeVisible(c);
        c->setBounds((int)(x - 12), (int)(y - 12), 24, 24);
    };

    /* =============================================================== the rack unit =========== */
    /* the left: POWER (off: silent and dark), PHONES, VOLUME */
    knob(G(P_VOLUME), "VOLUME", 300, 300, 58);
    /* PALETTE: the editor under the rack shown or hidden (only the rack: a small window); its LED lit while shown */
    {
        auto *b = button("PALETTE", 196, 364, 84, 24, [this] { if (onPalette) onPalette(); });
        b->cap = "PALETTE";
        withLed(b, [this] { return proc.paletteShown.load() ? 1.0f : 0.0f; });
    }
    /* PHONE: the phone remote's QR code, beside PALETTE on the rack (so it is there with the palette hidden too);
     * its LED lit while the remote is on */
    {
        auto *b = button("PHONE", 300, 364, 84, 24, {});
        b->cap = "PHONE";
        b->onPress = [this, b] { proc.remote.showPanel(*b); };
        withLed(b, [this] { return proc.remote.isEnabled() ? 1.0f : 0.0f; });
    }
    text(300, 254, "VOLUME", 11.0f);
    text(196, 254, "PHONES", 11.0f);
    text(112, 226, "POWER", 11.0f);
    {   /* the POWER switch (drawn on the face; this is where it is pressed) */
        struct PowerSwitch : juce::Component {
            std::function<void()> onPress;
            void mouseDown(const juce::MouseEvent &) override { if (onPress) onPress(); }
        };
        auto *pw = new PowerSwitch();
        owned.emplace_back(pw); addAndMakeVisible(pw);
        pw->setMouseCursor(juce::MouseCursor::PointingHandCursor);
        pw->setTitle("power on/off");
        pw->onPress = [this] { proc.powerOn.store(!proc.powerOn.load()); repaint(); };
        pw->setBounds(90, 238, 44, 66);
    }

    /* the LCD */
    addAndMakeVisible(lcd);
    lcd.setBounds(398, 66, 684, 196);

    /* under it: the modes, WRITE */
    const char *modes[4] = { "PLAY", "EDIT", "COMMON", "EFX" };
    for (int m = 0; m < 4; m++) {
        float x = 440.0f + (float)m * 112.0f;
        auto *b = button(modes[m], x, 332, 74, 30, [this, m] { setMode((Mode)m); });
        withLed(b, [this, m] { return mode == m ? 1.0f : 0.0f; });
        text(x, 290, modes[m], 11.0f);
    }
    {
        {   /* MPE on or off (lit while on) */
            auto *mb = button("MPE", 1300, 332, 110, 30, [this] { proc.mpeOn = !proc.mpeOn.load(); });
            withLed(mb, [this] { return proc.mpeOn.load() ? 1.0f : 0.0f; });
            text(1300, 290, "MPE", 11.0f);
        }
        auto *b = button("WRITE", 1000, 332, 74, 30, [this] { startWrite(); });
        withLed(b, [this] { return nameEntry && nameEntry->isVisible() ? (std::fmod(juce::Time::getMillisecondCounter() * 0.004, 1.0) < 0.5 ? 1.0f : 0.0f) : 0.0f; });
        text(1000, 290, "WRITE", 11.0f);
    }
    /* TONE SELECT, TONE SW */
    text(1306, 70, "TONE SELECT", 11.5f);
    text(1306, 186, "TONE SW", 11.5f);
    for (int t = 0; t < JN_NTONE; t++) {
        float x = 1200.0f + (float)t * 70.0f;
        juce::String n = juce::String::charToString((juce::juce_wchar)('A' + t));
        /* TONE SELECT: a click edits that tone alone; Shift/Cmd/Ctrl-click links tones (TONE LINK, like the JD-08):
           an edit on one of them goes to all of them, also from the DAW's automation */
        auto *s = button("SEL " + n, x, 136, 54, 34, [this, t] {
            const auto mods = juce::ModifierKeys::currentModifiers;
            if (mods.isShiftDown() || mods.isCommandDown() || mods.isCtrlDown()) {
                int m = proc.toneLink.load();
                if (m == 0) m = 1 << tone();
                m ^= 1 << t;
                if (m == 0) m = 1 << t;
                proc.toneLink.store(m);
                if ((m >> t) & 1) proc.setValue(P_EDIT_TONE, (float)t);
                else proc.setValue(P_EDIT_TONE, (float)juce::findHighestSetBit((juce::uint32)m));
            } else {
                proc.toneLink.store(0);
                proc.setValue(P_EDIT_TONE, (float)t);
            }
            setMode(mode == PLAY ? PLAY : mode);
        });
        s->cap = n;
        withLed(s, [this, t] {
            if (tone() == t) return 1.0f;
            const int m = proc.toneLink.load();
            return (m & (m - 1)) != 0 && ((m >> t) & 1) ? 0.6f : 0.0f;    /* linked: lit a little less */
        });
        auto *w = button("SW " + n, x, 252, 54, 34, [this, t] {
            int p = TP(t, TP_ON);
            swtd::gestureBegin(proc.param(p)); proc.setValue(p, proc.value(p) > 0.5f ? 0.0f : 1.0f); swtd::gestureEnd(proc.param(p));
            touched(p);
        });
        w->cap = n;
        w->param = [t] { return TP(t, TP_ON); };
        withLed(w, [this, t] { return proc.value(TP(t, TP_ON)) > 0.5f ? 1.0f : 0.0f; });
    }
    /* PAGE, CURSOR */
    text(1558, 70, "PAGE", 11.5f);
    text(1558, 186, "CURSOR", 11.5f);
    button("PAGE <", 1524, 136, 54, 34, [this] { pageStep(-1); })->cap = "<";
    button("PAGE >", 1592, 136, 54, 34, [this] { pageStep(1); })->cap = ">";
    button("CURSOR UP", 1524, 252, 54, 34, [this] { cursorStep(-1); })->cap = "^";
    button("CURSOR DN", 1592, 252, 54, 34, [this] { cursorStep(1); })->cap = "v";
    /* VALUE, DEC / INC */
    {
        auto *d = new Dial(*this, 156);
        owned.emplace_back(d); addAndMakeVisible(d); dialC = d;
        d->setBounds(1778 - 92, 176 - 92, 184, 184);
        text(1778, 70, "VALUE", 11.5f);
        button("DEC", 1726, 332, 62, 28, [this] { valueStep(-1, 0); })->cap = "DEC";
        button("INC", 1830, 332, 62, 28, [this] { valueStep(1, 0); })->cap = "INC";
    }
    /* the MIDI lamp */
    ledC([this] { return proc.midiActivity.exchange(0) ? 1.0f : 0.0f; }, 1086, 334);
    text(1086, 316, "MIDI", 9.5f);

    /* =============================================================== the palette ============= */
    const float y1 = 486, y2 = 812;              /* the sliders' tops, row 1 and row 2 */
    const float step = 58;
    auto section = [this](const char *title, Colour c, float x0, float x1, float ytop) {
        sections.push_back({ title, { x0, ytop, x1 - x0, 22 }, c });
    };
    /* the tone the palette edits */
    text(80, 436, "PALETTE", 12.0f);
    text(80, 470, "EDIT TONE", 10.0f, 1, C_DIM);
    for (int t = 0; t < JN_NTONE; t++) {
        juce::String n = juce::String::charToString((juce::juce_wchar)('A' + t));
        auto *b = button("TONE " + n, 80, 530.0f + (float)t * 74.0f, 58, 36, [this, t] { proc.setValue(P_EDIT_TONE, (float)t); });
        b->cap = n;
        withLed(b, [this, t] { return tone() == t ? 1.0f : 0.0f; });
    }
    text(80, 860, "TONE LEVEL", 10.0f, 1, C_DIM);
    for (int t = 0; t < JN_NTONE; t++) {
        float y = 890.0f + (float)t * 40.0f;
        ledC([this, t] { return juce::jlimit(0.0f, 1.0f, proc.toneMeter[t].load() * 3.0f); }, 64, y);
        text(92, y, juce::String::charToString((juce::juce_wchar)('A' + t)), 10.5f);
    }

    /* row 1: WG | PITCH ENV | TVF | TVF ENV */
    float x = 176;
    {
        float x0 = x - 30;
        knob(T(TP_WAVE), "WAVEFORM", x + 20, y1 + 80, 62);
        text(x + 20, y1 - 10, "WAVEFORM", 10.5f);
        /* USER WAVE: the edited tone's own wave instead (lit: on) */
        {
            auto *ub = button("USER WAVE", x + 20, y1 + 140, 74, 24, [] {});
            ub->onPress = [this, ub] { userWaveMenu(ub); };
            withLed(ub, [this] { int t = tone(); return proc.userWave[t].data.size() >= 2 && proc.value(P_USER_A + t) > 0.5f ? 1.0f : 0.0f; });
        }
        x += 98;
        const int wg[5] = { TP_COARSE, TP_FINE, TP_RANDOM, TP_L1_PITCH, TP_L2_PITCH };
        const char *wgn[5] = { "COARSE", "FINE", "RANDOM", "LFO 1", "LFO 2" };
        for (int k = 0; k < 5; k++, x += step) slider(T(wg[k]), wgn[k], x, y1);
        section("WG", C_WG, x0, x - 20, 430);
        x += 14;
    }
    {
        float x0 = x - 30;
        const int pe[8] = { TP_PE_DEPTH, TP_PE_L0, TP_PE_T1, TP_PE_L1, TP_PE_T2, TP_PE_LS, TP_PE_T3, TP_PE_L3 };
        const char *pen[8] = { "DEPTH", "L0", "T1", "L1", "T2", "LS", "T3", "L3" };
        for (int k = 0; k < 8; k++, x += step) slider(T(pe[k]), pen[k], x, y1);
        section("PITCH ENV", C_WG, x0, x - 20, 430);
        x += 14;
    }
    {
        float x0 = x - 30;
        const char *fm[3] = { "LPF", "BPF", "HPF" };
        for (int k = 0; k < 3; k++) {
            auto *b = button(fm[k], x + 8, y1 + 34.0f + (float)k * 70.0f, 52, 26, [this, k] {
                int p = tp(TP_F_MODE);
                swtd::gestureBegin(proc.param(p)); proc.setValue(p, (float)k); swtd::gestureEnd(proc.param(p)); touched(p);
            });
            b->cap = fm[k];
            b->param = [this] { return tp(TP_F_MODE); };
            withLed(b, [this, k] { return (int)std::lround(proc.value(tp(TP_F_MODE))) == k ? 1.0f : 0.0f; });
        }
        text(x + 8, y1 - 10, "MODE", 10.5f);
        x += 74;
        const int tv[6] = { TP_CUTOFF, TP_RES, TP_F_KF, TP_F_ENV, TP_F_VELO, TP_L1_TVF };
        const char *tvn[6] = { "CUTOFF", "RESO", "KEY F", "ENV", "E-VELO", "LFO" };
        for (int k = 0; k < 6; k++, x += step) slider(T(tv[k]), tvn[k], x, y1);
        section("TVF", C_TVF, x0, x - 20, 430);
        x += 14;
    }
    {
        float x0 = x - 30;
        const int fe[8] = { TP_FE_T1, TP_FE_L1, TP_FE_T2, TP_FE_L2, TP_FE_T3, TP_FE_LS, TP_FE_T4, TP_FE_L4 };
        const char *fen[8] = { "T1", "L1", "T2", "L2", "T3", "LS", "T4", "L4" };
        for (int k = 0; k < 8; k++, x += step) slider(T(fe[k]), fen[k], x, y1);
        section("TVF ENV", C_TVF, x0, x - 20, 430);
    }

    /* row 2: TVA | TVA ENV | LFO 1 | LFO 2 | EFX | COMMON */
    x = 176;
    {
        float x0 = x - 30;
        const int ta[4] = { TP_LEVEL, TP_VELO, TP_PAN, TP_L1_TVA };
        const char *tan[4] = { "LEVEL", "VELO", "PAN", "LFO" };
        for (int k = 0; k < 4; k++, x += step) slider(T(ta[k]), tan[k], x, y2);
        section("TVA", C_TVA, x0, x - 20, 766);
        x += 14;
    }
    {
        float x0 = x - 30;
        const int ae[7] = { TP_AE_T1, TP_AE_L1, TP_AE_T2, TP_AE_L2, TP_AE_T3, TP_AE_LS, TP_AE_T4 };
        const char *aen[7] = { "T1", "L1", "T2", "L2", "T3", "LS", "T4" };
        for (int k = 0; k < 7; k++, x += step) slider(T(ae[k]), aen[k], x, y2);
        section("TVA ENV", C_TVA, x0, x - 20, 766);
        x += 14;
    }
    for (int l = 0; l < 2; l++) {
        float x0 = x - 30;
        int base = l ? TP_L2_WAVE : TP_L1_WAVE;
        const char *wn[8] = { "TRI", "SIN", "SAW", "SQU", "TRP", "S&H", "RND", "CHS" };
        for (int k = 0; k < 8; k++) {
            float y = y2 + 18.0f + (float)k * 19.5f;
            ledC([this, base, k] { return (int)std::lround(proc.value(tp(base))) == k ? 1.0f : 0.0f; }, x - 8, y);
            text(x + 6, y, wn[k], 9.5f, 0);
        }
        auto *b = button(l ? "LFO 2 WAVE" : "LFO 1 WAVE", x + 6, y2 + 182, 52, 26, [this, base] {
            int p = tp(base);
            swtd::gestureBegin(proc.param(p)); proc.setValue(p, (float)(((int)std::lround(proc.value(p)) + 1) % 8)); swtd::gestureEnd(proc.param(p)); touched(p);
        });
        b->cap = "WAVE";
        b->param = [this, base] { return tp(base); };
        x += 70;
        const char *ln[3] = { "RATE", "DELAY", "FADE" };
        for (int k = 0; k < 3; k++, x += step) slider(T(base + 1 + k), ln[k], x, y2);
        section(l ? "LFO 2" : "LFO 1", C_LFO, x0, x - 20, 766);
        x += 14;
    }
    {
        float x0 = x - 30;
        const int ef[5] = { P_DS_DRIVE, P_PH_MIX, P_CH_LEVEL, P_DL_CLVL, P_RV_LEVEL };
        const int sw[5] = { P_DS_ON, P_PH_ON, P_CH_ON, P_DL_ON, P_RV_ON };
        const char *en[5] = { "DIST", "PHASER", "CHORUS", "DELAY", "REVERB" };
        for (int k = 0; k < 5; k++, x += step) {
            slider(G(ef[k]), en[k], x, y2);
            int p = sw[k];
            auto *b = button(juce::String(en[k]) + " SW", x, y2 + 266, 46, 22, [this, p] {
                swtd::gestureBegin(proc.param(p)); proc.setValue(p, proc.value(p) > 0.5f ? 0.0f : 1.0f); swtd::gestureEnd(proc.param(p)); touched(p);
            });
            b->cap = "ON";
            b->param = [p] { return p; };
            b->glow = true;                  /* (no LED above it, and the switch sits below the cap at its lowest position: both took its clicks) */
            b->lit = [this, p] { return proc.value(p) > 0.5f ? 1.0f : 0.0f; };
        }
        section("EFX", C_EFX, x0, x - 20, 766);
        x += 14;
    }
    {
        float x0 = x - 30;
        const int cm[3] = { P_LEVEL, P_PORTA_TIME, P_ANALOG };
        const char *cn[3] = { "LEVEL", "PORTA", "ANALOG" };
        for (int k = 0; k < 3; k++, x += step) slider(G(cm[k]), cn[k], x, y2);
        auto *b = button("PORTA SW", x0 + 30 + step, y2 + 266, 46, 22, [this] {
            swtd::gestureBegin(proc.param(P_PORTA)); proc.setValue(P_PORTA, proc.value(P_PORTA) > 0.5f ? 0.0f : 1.0f); swtd::gestureEnd(proc.param(P_PORTA)); touched(P_PORTA);
        });
        b->cap = "ON";
        b->param = [] { return P_PORTA; };
        b->glow = true;
        b->lit = [this] { return proc.value(P_PORTA) > 0.5f ? 1.0f : 0.0f; };
        /* LO-FI (undersampling): the voices at 32, 22 or 11 kHz, as the old samplers ran - a click steps on, OFF last */
        auto *lo = button("LO-FI", x0 + 30 + 2 * step, y2 + 266, 46, 22, [this] {
            swtd::gestureBegin(proc.param(P_LOFI));
            proc.setValue(P_LOFI, (float)(((int)std::lround(proc.value(P_LOFI)) + 1) % 4));
            swtd::gestureEnd(proc.param(P_LOFI)); touched(P_LOFI);
        });
        lo->cap = "LO-FI";
        lo->capOf = [this] {
            static const char *r[4] = { "LO-FI", "32K", "22K", "11K" };
            return juce::String(r[juce::jlimit(0, 3, (int)std::lround(proc.value(P_LOFI)))]);
        };
        lo->param = [] { return P_LOFI; };
        lo->glow = true;
        lo->lit = [this] { return std::lround(proc.value(P_LOFI)) > 0 ? 1.0f : 0.0f; };
        section("COMMON", C_COM, x0, x - 20, 766);
    }
}

/* ------------------------------------------------------------------------------------ face --- */
/* the two coats: where hands rest (around the dial, under the mode buttons, the palette's front edge), the
   fingerprints (near the LCD, by DEC, on the palette) */
static juce::Image rackCoat(float s, const std::atomic<bool> *abort)
{
    std::vector<juce::Rectangle<float>> wear = { { 1700, 100, 160, 150 }, { 400, 320, 650, 30 }, { 1180, 120, 300, 150 } };
    std::vector<jn_art::Print> prints = { { { 1128, 120 }, 8.5f, 0.4f, 11 }, { { 1655, 330 }, 9.0f, -0.3f, 12 }, { { 360, 150 }, 8.0f, 1.2f, 13 },
                                           { { 1490, 190 }, 8.0f, 0.1f, 14 } };
    return jn_art::paint(Panel::W, Panel::RACK_H, s, C_RACK, 0x990u, jn_art::LAMP, wear, prints, abort);
}
static juce::Image palCoat(float s, const std::atomic<bool> *abort)
{
    std::vector<juce::Rectangle<float>> wear = { { 140, 656, 1800, 30 }, { 50, 96, 60, 300 }, { 860, 216, 120, 80 } };
    std::vector<jn_art::Print> prints = { { { 1300, 674 }, 9.0f, 0.2f, 21 }, { { 1898, 66 }, 8.5f, -0.8f, 22 }, { { 120, 646 }, 9.5f, 0.9f, 23 },
                                           { { 1010, 380 }, 8.5f, 0.6f, 24 } };
    auto L = jn_art::LAMP;
    L.ly -= (float)Panel::PAL_Y; L.vy -= (float)Panel::PAL_Y;
    return jn_art::paint(Panel::W, Panel::H - Panel::PAL_Y, s, C_PAL, 0x800u, L, wear, prints, abort);
}

void Panel::composeFace(float s)
{
    faceScale = s;
    face = swtd::picture(juce::Image::ARGB, (int)std::lround(W * s), (int)std::lround(H * s), true);
    juce::Graphics fg(face);
    fg.addTransform(juce::AffineTransform::scale(s));
    paintFace(fg);
}

void Panel::renderFaceNow(float s)
{
    if (rackImg == nullptr || coatScale < s - 0.01f) {
        delete rackImg; delete palImg;
        rackImg = new juce::Image(rackCoat(s, nullptr)); palImg = new juce::Image(palCoat(s, nullptr));
        coatScale = s;
    }
    composeFace(s);
}

void Panel::startUpgrade(float s)
{
    if (upgrader.joinable()) upgrader.join();
    upgrading = true;
    juce::Component::SafePointer<Panel> self(this);
    upgrader = std::thread([this, self, s] {
        auto r = rackCoat(s, &abortUpgrade);
        auto p = abortUpgrade.load() ? juce::Image() : palCoat(s, &abortUpgrade);
        if (abortUpgrade.load() || !r.isValid() || !p.isValid()) return;
        juce::MessageManager::callAsync([self, r, p, s] {
            if (self == nullptr) return;
            if (s > coatScale) {
                delete rackImg; delete palImg;
                rackImg = new juce::Image(r); palImg = new juce::Image(p); coatScale = s;
            }
            self->composeFace(coatScale);
            self->upgrading = false;
            self->repaint();
        });
    });
}

void Panel::paintFace(juce::Graphics &g)
{
    auto &F = Fonts::get();
    g.fillAll(Colour(0xff0a0a0b));
    g.drawImage(*rackImg, juce::Rectangle<float>(0, 0, (float)W, (float)RACK_H), juce::RectanglePlacement::stretchToFit);
    g.drawImage(*palImg, juce::Rectangle<float>(0, (float)PAL_Y, (float)W, (float)(H - PAL_Y)), juce::RectanglePlacement::stretchToFit);
    /* the rack's edges: a bevel, the gap between the two units */
    g.setColour(Colour(0x28ffffff)); g.drawLine(0, 1, (float)W, 1, 1.2f);
    g.setColour(Colour(0x90000000)); g.drawLine(0, (float)RACK_H - 0.8f, (float)W, (float)RACK_H - 0.8f, 1.6f);
    g.setColour(Colour(0x20ffffff)); g.drawLine(0, (float)PAL_Y + 0.8f, (float)W, (float)PAL_Y + 0.8f, 1.0f);
    {
        juce::ColourGradient gap(Colour(0x80000000), 0, (float)PAL_Y, Colour(0x00000000), 0, (float)PAL_Y + 26, false);
        g.setGradientFill(gap); g.fillRect(0.0f, (float)PAL_Y, (float)W, 26.0f);
    }
    jn_art::rackEar(g, { 0, 0, 72, (float)RACK_H }, 31);
    jn_art::rackEar(g, { (float)W - 72, 0, 72, (float)RACK_H }, 37);
    g.setColour(Colour(0x50000000)); g.drawLine(72, 0, 72, (float)RACK_H, 1.0f); g.drawLine((float)W - 72, 0, (float)W - 72, (float)RACK_H, 1.0f);
    /* the palette's own screws, at its corners */
    jn_art::screw(g, { 22, (float)PAL_Y + 22 }, 7.0f, 41); jn_art::screw(g, { (float)W - 22, (float)PAL_Y + 22 }, 7.0f, 42);
    jn_art::screw(g, { 22, (float)H - 22 }, 7.0f, 43); jn_art::screw(g, { (float)W - 22, (float)H - 22 }, 7.0f, 44);

    /* the name, in slanted letters */
    {
        juce::GlyphArrangement ga;
        ga.addLineOfText(F.logo(50.0f), "JEIN", 0, 0);
        juce::Path np; ga.createPath(np);
        auto tr = juce::AffineTransform::shear(-0.22f, 0).translated(102, 72);
        g.setColour(Colour(0x90000000)); g.fillPath(np, tr.translated(-0.8f, 1.4f));
        g.setColour(C_PRINT); g.fillPath(np, tr);
        g.setFont(F.heading(12.5f));
        g.setColour(C_PRINT.withAlpha(0.9f));
        g.drawText("JA. NEIN. VIELLEICHT.", 104, 82, 300, 20, juce::Justification::left);
        {   /* as wide as the rule under it (the bigger print a little narrower, so it stays clear of the LCD) */
            const juce::String sub = "24 VOICE  4 TONE  SYNTHESIZER MODULE";
            auto sf = F.heading(7.8f);
            const float sw = juce::GlyphArrangement::getStringWidth(sf, sub);
            if (sw > 250.0f) sf = sf.withHorizontalScale(250.0f / sw);
            g.setFont(sf);
            g.setColour(C_DIM);
            g.drawText(sub, 104, 102, 252, 18, juce::Justification::left);
        }
        /* a thin rule */
        g.setColour(C_PRINT.withAlpha(0.35f)); g.fillRect(104.0f, 124.0f, 250.0f, 1.0f);
    }
    if (tag.isValid()) {
        float th = 14.0f, tw = th * (float)tag.getWidth() / (float)tag.getHeight();
        g.setOpacity(0.85f);
        g.drawImage(tag, juce::Rectangle<float>((float)W - 92.0f - tw, (float)RACK_H - 36.0f, tw, th), juce::RectanglePlacement::centred);
        g.setOpacity(1.0f);
    }
    /* POWER, PHONES */
    jn_art::rocker(g, { 96, 244, 32, 54 }, true);
    jn_art::led(g, { 112, 318 }, 2.6f, Colour(0xffff2f1f), 1.0f);
    jn_art::jack(g, { 196, 300 }, 15.0f);
    /* the LCD's bezel and its window */
    {
        auto lb = lcd.getBounds().toFloat();
        auto bez = lb.expanded(18.0f, 16.0f);
        jn_art::recess(g, bez, 6.0f, 5.0f);
        juce::ColourGradient bz(Colour(0xff1a1b1d), bez.getX(), bez.getY(), Colour(0xff0c0c0d), bez.getX(), bez.getBottom(), false);
        g.setGradientFill(bz); g.fillRoundedRectangle(bez, 6.0f);
        g.setColour(Colour(0x30ffffff)); g.drawRoundedRectangle(bez.reduced(1.0f), 5.0f, 0.7f);
        jn_art::recess(g, lb.expanded(2.0f), 2.0f, 3.0f);
    }
    /* the dial's well */
    if (dialC) {
        auto b = dialC->getBounds().toFloat();
        float d = dialC->diameter, cx = b.getCentreX(), cy = b.getCentreY();
        g.setColour(Colour(0x70000000)); g.fillEllipse(cx - d * 0.5f - 7, cy - d * 0.5f - 6, d + 14, d + 14);
        g.setColour(Colour(0x16ffffff)); g.drawEllipse(cx - d * 0.5f - 7, cy - d * 0.5f - 5, d + 14, d + 14, 0.8f);
        float size = d + 28.0f;
        g.setOpacity(1.0f);   /* (an image takes the last colour's alpha: the part must not be see-through) */
        g.drawImage(jn_art::dial(d, 0xD1A1u, faceScale), juce::Rectangle<float>(cx - size * 0.5f, cy - size * 0.5f, size, size), juce::RectanglePlacement::stretchToFit);
        /* the scale round it: dots */
        for (int k = 0; k < 24; k++) {
            float a = (float)k / 24.0f * 2 * PI, R = d * 0.5f + 16.0f;
            g.setColour(C_PRINT.withAlpha(0.45f));
            g.fillEllipse(cx + std::sin(a) * R - 1.0f, cy - std::cos(a) * R - 1.0f, 2.0f, 2.0f);
        }
    }
    /* the palette's sections: their printed bands and names */
    juce::uint32 sd = 5;
    for (auto &s : sections) {
        jn_art::stripe(g, s.r, s.c, sd++);
        g.setFont(F.heading(12.0f));
        g.setColour(Colour(0xff17181a).withAlpha(0.9f));
        g.drawText(s.title, s.r.reduced(8, 0), juce::Justification::centredLeft);
        /* the frame below the band */
        g.setColour(s.c.withAlpha(0.4f));
        g.drawLine(s.r.getX(), s.r.getBottom(), s.r.getX(), s.r.getBottom() + 300.0f, 1.0f);
    }
    /* the slider slots and their scales */
    for (auto *s : sliders) {
        auto t = s->track().translated((float)s->getX(), (float)s->getY());
        jn_art::sliderSlot(g, t.expanded(1.0f, 4.0f));
        bool bip = jn_param_info(s->index())->kind == PK_BIPOLAR;
        for (int i = 0; i <= 10; i++) {
            float y = t.getBottom() - t.getHeight() * (float)i / 10.0f;
            bool major = i == 0 || i == 10 || i == 5;
            g.setColour(C_PRINT.withAlpha(major ? 0.75f : 0.4f));
            float l = major ? 9.0f : 6.0f;
            g.drawLine(t.getX() - 5.0f - l, y, t.getX() - 5.0f, y, major ? 1.0f : 0.7f);
        }
        if (bip) { g.setColour(C_PRINT.withAlpha(0.8f)); g.drawLine(t.getRight() + 5.0f, t.getCentreY(), t.getRight() + 12.0f, t.getCentreY(), 1.0f); }
    }
    /* the knobs: body (their pointers are theirs), a scale */
    for (auto *k : knobs) {
        auto b = k->getBounds().toFloat();
        float d = k->diameter, cx = b.getCentreX(), cy = b.getCentreY(), size = d + 28.0f;
        int n = jn_param_info(k->index())->kind == PK_CHOICE ? 32 : 10;
        for (int i = 0; i <= n; i++) {
            float a = -0.75f * PI + 1.5f * PI * (float)i / (float)n, R = d * 0.5f + 8.0f;
            bool major = n == 10 ? (i == 0 || i == 5 || i == 10) : i % 8 == 0;
            g.setColour(C_PRINT.withAlpha(major ? 0.8f : 0.45f));
            float r1 = R + (major ? 5.0f : 3.0f);
            g.drawLine(cx + std::sin(a) * R, cy - std::cos(a) * R, cx + std::sin(a) * r1, cy - std::cos(a) * r1, major ? 1.0f : 0.7f);
        }
        g.setOpacity(1.0f);   /* (an image takes the last colour's alpha: the part must not be see-through) */
        g.drawImage(jn_art::knob(d, hashOf(k->label, k->getX(), k->getY()), faceScale), juce::Rectangle<float>(cx - size * 0.5f, cy - size * 0.5f, size, size),
                    juce::RectanglePlacement::stretchToFit);
    }
    /* the printed labels: a white paint, each a hair off its place */
    for (auto &t : texts) {
        if (t.s.isEmpty()) continue;
        auto font = t.size >= 11.5f ? F.heading(t.size) : F.label(t.size);
        if (t.just == 1) {
            /* a centred label as wide as the room to its neighbours on the same line: a long one a little narrower */
            float room = 160.0f;
            for (auto &o : texts)
                if (&o != &t && o.just == 1 && !o.s.isEmpty() && std::abs(o.at.y - t.at.y) < 4.0f) room = juce::jmin(room, std::abs(o.at.x - t.at.x));
            room -= 7.0f;
            const float w = juce::GlyphArrangement::getStringWidth(font, t.s);
            if (w > room && room > 10.0f) font = font.withHorizontalScale(juce::jmax(0.72f, room / w));
        }
        g.setFont(font);
        auto just = t.just == 1 ? juce::Justification::centred : t.just == 2 ? juce::Justification::centredRight : juce::Justification::centredLeft;
        juce::Rectangle<float> r = t.just == 1 ? juce::Rectangle<float>(t.at.x - 80, t.at.y - 12, 160, 24)
                                 : t.just == 2 ? juce::Rectangle<float>(t.at.x - 160, t.at.y - 12, 160, 24) : juce::Rectangle<float>(t.at.x, t.at.y - 12, 160, 24);
        juce::uint32 h = hashOf(t.s, (int)t.at.x, (int)t.at.y);
        auto hj = [h](int sh) { return ((float)((h >> sh) & 255) / 255.0f) * 2.0f - 1.0f; };
        juce::Graphics::ScopedSaveState ss(g);
        g.addTransform(juce::AffineTransform::rotation(hj(3) * 0.002f, r.getCentreX(), r.getCentreY()).translated(hj(11) * 0.3f, hj(19) * 0.25f));
        g.setColour(Colour(0x70000000)); g.drawText(t.s, r.translated(-0.4f, 0.8f), just);
        g.setColour(t.c.withAlpha(0.8f + 0.18f * (float)((h >> 9) & 255) / 255.0f));
        g.drawText(t.s, r, just);
    }
}

void Panel::paintOverChildren(juce::Graphics &g)
{
    if (proc.powerOn.load()) return;
    /* POWER off: every light out, the rack in the dark - the switch itself flipped down */
    const juce::Rectangle<int> sw(90, 238, 44, 66);
    g.saveState();
    g.excludeClipRegion(sw);
    g.setColour(juce::Colour(0xc0000000));
    g.fillRect(getLocalBounds());
    g.restoreState();
    g.saveState();
    g.reduceClipRegion(sw);
    jn_art::rocker(g, { 96, 244, 32, 54 }, false);
    g.restoreState();
}

void Panel::paint(juce::Graphics &g)
{
    /* as many pixels as the screen shows (the window's size times the display's scale), up to 3 a unit: at first at
       most 2 (quick), sharper ones made in the background */
    float phys = g.getInternalContext().getPhysicalPixelScaleFactor();
    float need = juce::jlimit(1.0f, 3.0f, std::ceil(phys * 2.0f) / 2.0f);
    if (!face.isValid()) {
        float s0 = juce::jmin(need, 2.0f);
        if (rackImg == nullptr || coatScale < s0 - 0.01f) {
            delete rackImg; delete palImg;
            rackImg = new juce::Image(rackCoat(s0, nullptr)); palImg = new juce::Image(palCoat(s0, nullptr));
            coatScale = s0;
        }
        composeFace(coatScale);
    }
    if (need > faceScale + 0.01f && !upgrading) {
        if (coatScale >= need - 0.01f) composeFace(coatScale);
        else startUpgrade(need);
    }
    g.drawImage(face, juce::Rectangle<float>(0, 0, (float)W, (float)H), juce::RectanglePlacement::stretchToFit);
}

void Panel::timerCallback()
{
    if (int p = watch.poll(proc); p >= 0 && p < JN_NPARAM) touched(p);
    for (auto *c : controls) if (c->changed()) c->repaint();
    for (auto *b : buttons) {
        if (b->lit) { float v = juce::jlimit(0.0f, 1.0f, b->lit()); if (std::abs(v - b->shown) > 0.02f) b->repaint(); }
        if (b->capOf && b->capOf() != b->cap) b->repaint();
    }
    for (auto &o : owned)
        if (auto *l = dynamic_cast<LedC *>(o.get())) {
            float v = juce::jlimit(0.0f, 1.0f, l->level());
            if (std::abs(v - l->shown) > 0.02f) l->repaint();
        }
    if (lcd.refresh()) lcd.repaint();
}

/* ----------------------------------------------------------------------------------- editor --- */
JnEditor::JnEditor(JnProcessor &p) : AudioProcessorEditor(&p), proc(p), panel(p)
{
    /* the size: the project's (or, in a new instance, the last one used); read before the limits, which resize the
       editor on their own and would otherwise overwrite it with their minimum */
    float s = proc.uiScale.load();
    if (s <= 0.0f) {   /* never set: 70 % of the screen at most (a DAW puts its own frame round it) */
        s = 0.62f;
        if (auto *d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
            s = juce::jmin(1.0f, (float)d->userArea.getWidth() * 0.7f / jn_ui::Panel::W, (float)d->userArea.getHeight() * 0.7f / jn_ui::Panel::H);
    }
    s = juce::jlimit(0.4f, 1.5f, s);
    proc.uiScale.store(s);
    addAndMakeVisible(panel);
    setResizable(true, true);
    panel.onPalette = [this] { showPalette(! proc.paletteShown.load()); };
    showPalette(proc.paletteShown.load());
    help.withZoom();
    help.withManual(kManual, juce::String::fromUTF8("JEIN"));
    addAndMakeVisible(help);
    help.place(0.195f, -0.181f, 0.012f);
    swtd::fitToScreen(*this);   /* never larger than the screen it opens on */
    tips.setFinder([this](juce::Component &c, juce::Point<int> pt) -> swtd::Found {
        juce::ignoreUnused(c, pt);
        swtd::Found f;
        if (auto *k = dynamic_cast<jn_ui::Control *>(&c)) { int i = k->index(); if (i >= 0 && i < (int)proc.getParameters().size()) f.param = proc.param(i); f.label = k->label; }
        return f;
    });
    if (welcome::pending("JEIN")) {
        welcome::Card::Info wi;
        wi.plugin = "JEIN";
        wi.title = "JEIN";
        wi.glow = juce::Colour(0xff2fe3ff);
        for (int i = 1; i < JN_NPRESETS && i <= 3; i++)
            { juce::String n(JN_PRESETS[i].name); wi.signature.add(n.startsWith("SIG ") ? n.substring(4) : n); }
        welcomeCard = std::make_unique<welcome::Card>(wi);
        welcomeCard->onClose = [sp = juce::Component::SafePointer<JnEditor>(this)] {
            if (sp != nullptr)
                sp->welcomeCard.reset();
        };
        addAndMakeVisible(*welcomeCard);
        welcomeCard->setBounds(getLocalBounds());
    }
}

void JnEditor::showPalette(bool shown)
{
    using jn_ui::Panel;
    proc.paletteShown.store(shown);
    const float s = juce::jlimit(0.4f, 1.5f, proc.uiScale.load());
    const int h = shown ? Panel::H : Panel::RACK_H;
    ready = false;
    zoom.setPanelSize((float)Panel::W, (float)h);                       /* (a zoom ends) */
    zoom.setSections(shown ? panel.zoomSections() : std::vector<szoom::Section>());
    getConstrainer()->setFixedAspectRatio((double)Panel::W / h);
    setResizeLimits(Panel::W * 2 / 5, h * 2 / 5, Panel::W * 3 / 2, h * 3 / 2);
    ready = true;
    setSize((int)std::lround(Panel::W * s), (int)std::lround(h * s));
    resized();
    JnProcessor::rememberPalette(shown);
}

JnEditor::~JnEditor() { panel.onPalette = nullptr; JnProcessor::rememberScale(proc.uiScale.load()); }

void JnEditor::resized()
{
    if (welcomeCard != nullptr)
        welcomeCard->setBounds(getLocalBounds());
    help.place(0.195f, -0.181f, 0.012f);
    float s = (float)getWidth() / (float)jn_ui::Panel::W;
    zoom.resized();   /* (the panel's scale, or the zoomed section's) */
    if (ready) proc.uiScale.store(s);
}

/* the section zoom's sections: each palette section, from its coloured band down to the next row */
std::vector<szoom::Section> jn_ui::Panel::zoomSections() const
{
    std::vector<szoom::Section> out;
    for (auto &s : sections)
        out.push_back({ juce::Rectangle<float>(s.r.getX() - 4, s.r.getY() - 4, s.r.getWidth() + 8, (s.r.getY() < 700 ? 760.0f : 1094.0f) - s.r.getY()),
                        s.r });
    return out;
}
