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
        p.page[jn_ui::Panel::EDIT] = 5; p.cursor[jn_ui::Panel::EDIT] = 1;      /* TVF: CUTOFF */
        check(p.cursorParam() == TP(0, TP_CUTOFF), "EDIT: the cursor on tone A's CUTOFF");
        float before = proc.value(TP(0, TP_CUTOFF));
        p.valueStep(-3, 0);
        check(proc.value(TP(0, TP_CUTOFF)) < before, "EDIT: DEC lowers it");
        proc.setValue(P_EDIT_TONE, 2);
        check(p.cursorParam() == TP(2, TP_CUTOFF), "TONE SELECT C: the cursor on tone C's CUTOFF");
        p.pageStep(1);
        check(p.page[jn_ui::Panel::EDIT] == 6 && p.cursor[jn_ui::Panel::EDIT] == 0, "PAGE >: the next page, the cursor at its top");
        p.setMode(jn_ui::Panel::EFX);
        p.page[jn_ui::Panel::EFX] = 1;
        float ds = proc.value(P_DS_ON);
        p.valueStep(1, 0);
        check(proc.value(P_DS_ON) != ds || ds > 0.5f, "EFX: DISTORTION SW switched");
    }
    std::printf(fails ? "%d FAILED\n" : "all ok\n", fails);
    return fails ? 1 : 0;
}
