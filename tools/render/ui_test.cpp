/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (JD-NEIN) */
/* The window's size kept: an editor resized, closed and opened again opens at that size; the size goes with the
 * project (state saved, a new instance loads it); a new instance without a project opens at the size last used.
 *   ud_ui_test                                                                                                */
#include "../../src/PluginEditor.h"
#include <cstdio>

static int fails = 0;
static void check(bool ok, const char *what) { std::printf("  [%s] %s\n", ok ? " ok " : "FAIL", what); if (!ok) fails++; }

int main()
{
    juce::ScopedJuceInitialiser_GUI gui;
    const int W = jn_ui::Panel::W;
    juce::MemoryBlock state;
    {
        JnProcessor proc;
        { JnEditor ed(proc); ed.setSize(W, jn_ui::Panel::H); }                 /* resized to 100 %, closed */
        { JnEditor ed(proc); check(ed.getWidth() == W, "opened again: the size it was left at (100 %)"); }
        { JnEditor ed(proc); ed.setSize(W * 6 / 10, jn_ui::Panel::H * 6 / 10); }
        proc.getStateInformation(state);                                       /* the project saved at 60 % */
    }
    {
        JnProcessor proc;
        proc.setStateInformation(state.getData(), (int)state.getSize());
        JnEditor ed(proc);
        check(std::abs(ed.getWidth() - W * 6 / 10) <= 2, "a project loaded: its size (60 %)");
        ed.setSize(W * 9 / 10, jn_ui::Panel::H * 9 / 10);
    }
    {
        JnProcessor proc;                                                     /* a new instance, no project */
        JnEditor ed(proc);
        check(std::abs(ed.getWidth() - W * 9 / 10) <= 2, "a new instance: the size last used (90 %)");
    }
    {
        /* the panel's workings: VALUE in PLAY changes the patch; EDIT: the cursor's parameter; TONE SELECT */
        JnProcessor proc;
        JnEditor ed(proc);
        auto &p = ed.getPanel();
        p.valueStep(1, 0);
        check(proc.getCurrentProgram() == 1, "PLAY: VALUE +1 - the next patch");
        p.setMode(jn_ui::Panel::EDIT);
        p.page[jn_ui::Panel::EDIT] = 9; p.cursor[jn_ui::Panel::EDIT] = 1;      /* TVF: CUTOFF */
        check(p.cursorParam() == TP(0, TP_CUTOFF), "EDIT: the cursor on tone A's CUTOFF");
        {   /* USER WAVE: the edited tone's own loop settings */
            int pg = p.page[jn_ui::Panel::EDIT];
            p.page[jn_ui::Panel::EDIT] = 3; p.cursor[jn_ui::Panel::EDIT] = 1;
            check(p.cursorParam() == P_ULOOP_A, "EDIT: USER WAVE - tone A's LOOP");
            p.page[jn_ui::Panel::EDIT] = pg; p.cursor[jn_ui::Panel::EDIT] = 1;
        }
        float before = proc.value(TP(0, TP_CUTOFF));
        p.valueStep(-3, 0);
        check(proc.value(TP(0, TP_CUTOFF)) < before, "EDIT: DEC lowers it");
        proc.setValue(P_EDIT_TONE, 2);
        check(p.cursorParam() == TP(2, TP_CUTOFF), "TONE SELECT C: the cursor on tone C's CUTOFF");
        p.pageStep(1);
        check(p.page[jn_ui::Panel::EDIT] == 10 && p.cursor[jn_ui::Panel::EDIT] == 0, "PAGE >: the next page, the cursor at its top");
        p.setMode(jn_ui::Panel::EFX);
        p.page[jn_ui::Panel::EFX] = 3;
        float ds = proc.value(P_DS_ON);
        p.valueStep(1, 0);
        check(proc.value(P_DS_ON) != ds || ds > 0.5f, "EFX: DISTORTION SW switched");
    }
    {
        /* the LCD in PLAY: its elements can be clicked (a tone picks it / switches it, an effect switches, the patch's
           line opens the patch list) */
        JnProcessor proc;
        JnEditor ed(proc);
        auto &p = ed.getPanel();
        jn_ui::Lcd *lcd = nullptr;
        for (auto *c : p.getChildren()) if (auto *l = dynamic_cast<jn_ui::Lcd *>(c)) lcd = l;
        check(lcd != nullptr, "the LCD found");
        if (lcd != nullptr) {
            auto click = [lcd](int dx, int dy) {
                auto in = lcd->getLocalBounds().toFloat().reduced(10.0f, 8.0f);
                juce::Point<float> at(in.getX() + ((float)dx + 0.5f) * in.getWidth() / jn_ui::Lcd::DW,
                                      in.getY() + ((float)dy + 0.5f) * in.getHeight() / jn_ui::Lcd::DH);
                auto now = juce::Time::getCurrentTime();
                juce::MouseEvent e(juce::Desktop::getInstance().getMainMouseSource(), at, juce::ModifierKeys(), 0, 0, 0, 0, 0,
                                   lcd, lcd, now, at, now, 1, false);
                lcd->mouseDown(e); lcd->mouseUp(e);
            };
            proc.setValue(P_EDIT_TONE, 0);
            float bOn = proc.value(TP(1, TP_ON));
            click(70, 38);
            check(p.tone() == 1, "LCD: a click on tone B picks it");
            check(std::abs(proc.value(TP(1, TP_ON)) - bOn) < 0.01f, "LCD: ... without switching it");
            click(70, 38);
            check(std::abs(proc.value(TP(1, TP_ON)) - bOn) > 0.5f, "LCD: a second click switches tone B");
            float ds = proc.value(P_DS_ON);
            click(5, 59);
            check(std::abs(proc.value(P_DS_ON) - ds) > 0.5f, "LCD: a click on DS switches the distortion");
            float rv = proc.value(P_RV_ON);
            click(6 * 18 + 5, 59);
            check(std::abs(proc.value(P_RV_ON) - rv) > 0.5f, "LCD: a click on RV switches the reverb");
            float ab = proc.value(P_STRUCT_AB);
            click(20, 50);
            check(std::abs(proc.value(P_STRUCT_AB) - ab) > 0.5f, "LCD: a click on AB steps the structure");
            float oct = proc.value(P_OCTAVE);
            click(jn_ui::Lcd::DW - 10, 59);
            check(std::abs(proc.value(P_OCTAVE) - oct) > 0.5f, "LCD: a click on OCT steps the octave");
            p.setMode(jn_ui::Panel::EDIT);
            p.page[jn_ui::Panel::EDIT] = 3;
            click(200, 3);
            check(p.page[jn_ui::Panel::EDIT] == 4, "LCD (EDIT): a click on the title's right half - the next page");
            click(20, 3);
            check(p.page[jn_ui::Panel::EDIT] == 3, "LCD (EDIT): its left half - the page before");
        }
    }
    {   /* a fader at its lowest position: no switch below it sits on its cap or takes its clicks (EFX / PORTA ON) */
        JnProcessor proc;
        JnEditor ed(proc);
        ed.setSize(jn_ui::Panel::W, jn_ui::Panel::H);
        auto &p = ed.getPanel();
        int hits = 0;
        for (auto *c : p.getChildren())
            if (auto *sl = dynamic_cast<jn_ui::Slider *>(c)) {
                auto cap = juce::Rectangle<int>(sl->getX(), sl->getY() + 222 - 20, sl->getWidth(), 44 + 2);
                for (auto *o : p.getChildren())
                    if (dynamic_cast<jn_ui::Button *>(o) && o->getBounds().intersects(cap)) hits++;
            }
        check(hits == 0, "no switch on a fader's cap at its lowest position");
    }
    {   /* LO-FI on the palette: each click one step OFF -> 32k -> 22k -> 11k -> OFF */
        JnProcessor proc;
        JnEditor ed(proc);
        auto &p = ed.getPanel();
        jn_ui::Button *lo = nullptr;
        for (auto *c : p.getChildren()) if (auto *b = dynamic_cast<jn_ui::Button *>(c); b && b->label == "LO-FI") lo = b;
        bool ok = lo != nullptr && std::lround(proc.value(P_LOFI)) == 0;
        for (int k = 1; ok && k <= 4; k++) { lo->onPress(); ok = std::lround(proc.value(P_LOFI)) == k % 4; }
        check(ok, "LO-FI switch: OFF, 32k, 22k, 11k, OFF");
    }
    std::printf(fails ? "%d FAILED\n" : "all ok\n", fails);
    return fails ? 1 : 0;
}
