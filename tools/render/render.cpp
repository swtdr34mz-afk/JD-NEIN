/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (JD-NEIN) */
/* The panel as a picture (for the README, the website and checking the look without a DAW):
 *   jn_render out.png [patch number] [scale] [mode: play, edit, common, efx] [tone 0..3]                                                         */
#include "../../src/PluginEditor.h"
#include <iostream>

int main(int argc, char **argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    juce::String out = argc > 1 ? argv[1] : "panel.png";
    int preset = argc > 2 ? juce::String(argv[2]).getIntValue() : 0;
    float scale = argc > 3 ? juce::String(argv[3]).getFloatValue() : 1.0f;
    juce::String mode = argc > 4 ? juce::String(argv[4]) : "play";
    {
        JnProcessor proc;
        proc.setCurrentProgram(preset);
        JnEditor ed(proc);
        auto &panel = ed.getPanel();
        panel.setTransform({});
        if (mode == "edit") panel.setMode(jn_ui::Panel::EDIT);
        else if (mode == "common") panel.setMode(jn_ui::Panel::COMMON);
        else if (mode == "efx") panel.setMode(jn_ui::Panel::EFX);
        if (argc > 5) proc.setValue(P_EDIT_TONE, juce::String(argv[5]).getFloatValue());
        if (mode == "edit") { panel.page[jn_ui::Panel::EDIT] = 5; panel.cursor[jn_ui::Panel::EDIT] = 1; }
        if (argc > 6) panel.page[panel.mode] = juce::String(argv[6]).getIntValue();   /* (a page of the mode) */
        panel.renderFaceNow(juce::jlimit(1.0f, 3.0f, std::ceil(scale * 2.0f) / 2.0f));
        auto img = panel.createComponentSnapshot(panel.getLocalBounds(), true, scale);
        juce::File f = juce::File::getCurrentWorkingDirectory().getChildFile(out);
        f.deleteFile();
        juce::FileOutputStream os(f);
        juce::PNGImageFormat png;
        if (!png.writeImageToStream(img, os)) { std::cerr << "could not write " << out << "\n"; return 1; }
        std::cout << "wrote " << out << " (" << img.getWidth() << " x " << img.getHeight() << ")\n";
    }
    return 0;
}
