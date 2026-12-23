/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (JD-NEIN) */
/* JD-NEIN's panel: on top the rack unit as the JD-990's front (the LCD, PLAY / EDIT / COMMON / EFX / WRITE, TONE
 * SELECT and TONE SW, PAGE and CURSOR, the VALUE dial, VOLUME), below it the palette - a slider for everything a
 * tone's sound is made of (WG, the pitch envelope, TVF and its envelope, TVA and its envelope, the LFOs) and the
 * effects. The palette's sliders move the tone TONE SELECT chose; the LCD shows and edits all the rest, as the
 * JD's own. Drawn at 2000 x 1100, scaled to the window. */
#pragma once
#include "TipsText.h"
#include "ManualText.h"
#include "PluginProcessor.h"
#include <thread>
#include <atomic>
#include "SectionZoom.h"
#include "SwtdWelcome.h"

juce::String jnValueText(int i, float v);

namespace jn_ui {

struct Fonts {
    juce::Typeface::Ptr semi, bold, mono;
    static Fonts &get();
    static void release();
    juce::Font label(float h) const;
    juce::Font heading(float h) const;
    juce::Font logo(float h) const;
};

struct UiResources {
    UiResources() = default;
    ~UiResources();
};

class Panel;

/* a control on the panel: the parameter it moves is found when it is used (the tone TONE SELECT chose) */
class Control : public juce::Component
{
public:
    Control(Panel &p, std::function<int()> target, juce::String label);
    int index() const { return target(); }
    float value() const;
    void setValue(float v);
    void begin();
    void end();
    bool changed();
    juce::String label;
    std::function<int()> target;
protected:
    bool hostMenu(const juce::MouseEvent &e);
    bool menuClick = false;
    Panel &panel;
    float drawn = -100.0f;
    int drawnIndex = -1;
};

/* a palette slider */
class Slider : public Control
{
public:
    Slider(Panel &p, std::function<int()> t, juce::String label);
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseDrag(const juce::MouseEvent &) override;
    void mouseUp(const juce::MouseEvent &) override;
    void mouseDoubleClick(const juce::MouseEvent &) override;
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &) override;
    juce::Rectangle<float> track() const;
private:
    float startV = 0;
    juce::uint32 variant;
};

/* a knob (VOLUME, WAVEFORM) */
class Knob : public Control
{
public:
    Knob(Panel &p, std::function<int()> t, juce::String label, float diameter);
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseDrag(const juce::MouseEvent &) override;
    void mouseUp(const juce::MouseEvent &) override;
    void mouseDoubleClick(const juce::MouseEvent &) override;
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &) override;
    float diameter;
private:
    float startV = 0;
};

/* the VALUE dial: endless, it turns what the LCD's cursor is on */
class Dial : public juce::Component
{
public:
    Dial(Panel &p, float d) : diameter(d), panel(p) {}
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseDrag(const juce::MouseEvent &) override;
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &) override;
    float diameter, angle = 0.0f;
private:
    Panel &panel;
    float acc = 0;
    juce::Point<float> last;
};

/* a rubber button; its LED above it (or none) */
class Button : public juce::Component
{
public:
    Button(Panel &p, juce::String l) : label(std::move(l)), panel(p) {}
    std::function<void()> onPress;
    std::function<float()> lit;              /* the LED (none: no LED) */
    bool glow = false;                       /* the lamp inside the button (behind its cap) instead of an LED above it */
    std::function<int()> param;              /* (a switch: right-click gives the host's menu) */
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseUp(const juce::MouseEvent &) override;
    juce::String label, cap;                 /* cap: printed on the button itself */
    std::function<juce::String()> capOf;     /* (a cap that follows a setting, e.g. LO-FI: 32K)  */
    bool down = false;
    float shown = -1;
    juce::Point<float> ledAt;                /* (the LED, relative to the button's centre) */
private:
    Panel &panel;
};

/* the LCD: 240 x 64 dots */
class Lcd : public juce::Component
{
public:
    explicit Lcd(Panel &p) : panel(p) {}
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseDrag(const juce::MouseEvent &) override;
    void mouseUp(const juce::MouseEvent &) override;
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &) override;
    void mouseMove(const juce::MouseEvent &) override;
    static constexpr int DW = 240, DH = 64;
    bool refresh();                          /* the dots worked out again; true when they changed */
private:
    Panel &panel;
    uint8_t fb[DH][DW] = {}, shownFb[DH][DW] = {};
    int dragRow = -1, dragParam = -1;
    float dragStart = 0, dragV = 0;
    void clear();
    void text(int x, int y, const juce::String &s, bool inverse = false, int scale = 1);
    void fill(int x, int y, int w, int h, uint8_t v = 1);
    void frame(int x, int y, int w, int h);
    void bar(int x, int y, int w, int h, float f);
    void compose();
    int rowAt(float y) const;
    juce::Point<int> dotAt(juce::Point<float> p) const;   /* where on the 240 x 64 dots a point of the window is */
    int playParamAt(juce::Point<int> d) const;            /* PLAY: the parameter the element under a dot shows (-1: none) */
    void setParam(int p, float v);                        /* (a click on an element: one undoable step) */
};

/* the LCD's pages: each up to four rows, a tone's parameter or a common one */
struct Item { int p = -1; bool tone = false; bool perTone = false; };   /* (perTone: a common one of four, A to D) */
struct Page { juce::String title; std::vector<Item> items; };

class Panel : public juce::Component, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    explicit Panel(JnProcessor &p);
    ~Panel() override;
    void paint(juce::Graphics &) override;
    void paintOverChildren(juce::Graphics &) override;   /* (POWER off: the rack dark, the switch down) */
    void touched(int index);
    swtd::ParamWatch watch;  /* (controller and automation moves show in the display too) */
    std::vector<szoom::Section> zoomSections() const;   /* (the section zoom: the palette's sections) */
    std::function<void()> onPalette;         /* the PALETTE button: the editor shows or hides the palette */
    JnProcessor &proc;
    int tone() const { return juce::jlimit(0, 3, (int)std::lround(proc.value(P_EDIT_TONE))); }
    int tp(int p) const { return TP(tone(), p); }
    enum Mode { PLAY, EDIT, COMMON, EFX };
    Mode mode = PLAY;
    int page[4] = { 0, 0, 0, 0 }, cursor[4] = { 0, 0, 0, 0 };
    std::vector<Page> pages(Mode m) const;
    int itemParam(const Item &i) const { return i.p < 0 ? -1 : i.tone ? tp(i.p) : i.perTone ? i.p + tone() : i.p; }
    const Page &currentPage() const;
    int cursorParam() const;                 /* the parameter the cursor is on (-1: none) */
    void valueStep(int steps, float fine);   /* the dial, INC / DEC */
    void pageStep(int d);
    void cursorStep(int d);
    void setMode(Mode m);
    void showHostMenu(int param);
    void choosePatch();                      /* (PLAY: a click on the LCD) */
    void startWrite();
    void userWaveMenu(juce::Component *at);   /* USER WAVE: the edited tone's own wave (load, on/off, clear) */
    void loadUserWave(const juce::File &f);
    bool isInterestedInFileDrag(const juce::StringArray &files) override;
    void filesDropped(const juce::StringArray &files, int, int) override;
    std::unique_ptr<juce::FileChooser> chooser;
    int lastTouched = -1;
    juce::uint32 touchedAt = 0;
    juce::String message;                    /* (a line the LCD shows a moment: WRITE's answer) */
    juce::uint32 messageAt = 0;
    std::unique_ptr<juce::TextEditor> nameEntry;
    static constexpr int W = 2000, H = 1100;
    static constexpr int RACK_H = 392, PAL_Y = 404;
    juce::Point<float> lamp;
    float faceScale = 0;                     /* the face's pixels a unit (as many as the screen needs, up to 3) */
    void renderFaceNow(float scale);         /* (for the tools: the face at this resolution, at once) */
private:
    void timerCallback() override;
    void composeFace(float scale);
    void startUpgrade(float scale);          /* the coats at a higher resolution, made in the background */
    std::thread upgrader;
    std::atomic<bool> abortUpgrade{ false };
    bool upgrading = false;
    std::vector<std::unique_ptr<juce::Component>> owned;
    std::vector<Control *> controls;
    std::vector<Slider *> sliders;
    std::vector<Knob *> knobs;
    std::vector<Button *> buttons;
    Dial *dialC = nullptr;
    Lcd lcd{ *this };
    struct Text { juce::Point<float> at; juce::String s; float size; int just; juce::Colour c; };
    std::vector<Text> texts;
    struct Section { juce::String title; juce::Rectangle<float> r; juce::Colour c; };
    std::vector<Section> sections;
    juce::Image face, tag;
    Slider *slider(std::function<int()> t, const juce::String &label, float x, float y);
    Knob *knob(std::function<int()> t, const juce::String &label, float x, float y, float d);
    Button *button(const juce::String &label, float x, float y, float w, float h, std::function<void()> f);
    void text(float x, float y, juce::String s, float size = 11.0f, int just = 1, juce::Colour c = juce::Colour(0xffe9e6df))
    {
        texts.push_back({ { x, y }, std::move(s), size, just, c });
    }
    void build();
    void paintFace(juce::Graphics &);
};

} // namespace jn_ui

class JnEditor : public juce::AudioProcessorEditor
{
public:
    explicit JnEditor(JnProcessor &);
    ~JnEditor() override;
    void resized() override;
    void paint(juce::Graphics &g) override { g.fillAll(juce::Colour(0xff0a0a0b)); }
    jn_ui::Panel &getPanel() { return panel; }
    void showPalette(bool shown);             /* the whole panel, or only the rack (the window as tall as the rack) */
private:
    JnProcessor &proc;
    juce::SharedResourcePointer<jn_ui::UiResources> resources;
    jn_ui::Panel panel;
    szoom::Driver zoom{*this, panel, (float)jn_ui::Panel::W, (float)jn_ui::Panel::H, juce::Colour(0xffff2f1f), juce::Colour(0xffe8e8e4)};   /* (the section zoom) */
    bool ready = false;
    /* tooltips (the control under the mouse: its name and the manual's line) and the ? button (SwtdHelp.h) */
    swtd::Tips tips { this, "jd-nein", kTips };
    swtd::ValueEntry values { this, tips };     /* Cmd/Ctrl-click a control: type its value */
    swtd::HelpButton help { "jd-nein" };
    std::unique_ptr<welcome::Card> welcomeCard;   /* the first start of a new player (SwtdWelcome.h) */
    swtd::SoftWindow softWindow{*this};          /* Windows: drawn in software (SwtdPicture.h) */
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(JnEditor)
};
