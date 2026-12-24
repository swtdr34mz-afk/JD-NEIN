/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (JD-NEIN) */
/* JD-NEIN as a plugin (VST3, AU on the Mac, LV2 and VST3 on Linux) and a standalone app: the engine (dsp/jdn.h),
 * its parameters for the host (automation, MIDI learn through the host, saved with the project), the factory patches
 * as the host's programs, MIDI in, the user's own patches. */
#pragma once
#include <memory>
#include "../common/SwtdSlide.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include <atomic>
#include "../common/SwtdGlide.h"
#include "jdn.h"
#include "SwtdMidiLearn.h"
#include "presets.h"
#include "SwtdRemote.h"

class JnProcessor : public juce::AudioProcessor, public swtd::MidiLearnHost
{
public:
    std::shared_ptr<void> uiKeep;   /* (the editor's drawn parts, see createEditor) */
private:
public:
    swtd::MidiLearn midiLearn;                   /* the plugin's own MIDI learn (saved with the project) */
    swtd::MidiLearn &getMidiLearn() override { return midiLearn; }
    JnProcessor();
    ~JnProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout &layouts) const override;
    void processBlock(juce::AudioBuffer<float> &, juce::MidiBuffer &) override;

    juce::AudioProcessorEditor *createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "JEIN"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 12.0; }

    /* the host sees the factory patches only: its program list keeps its length when the user writes a patch
       (a longer list than the host knows made it pull the patch back to the last factory one) */
    int getNumPrograms() override { return JN_NPRESETS; }
    int getCurrentProgram() override { return program < JN_NPRESETS ? program : hostProgram; }
    void setCurrentProgram(int index) override;
    /* all patches, the user's too (the panel's list) */
    int numPatches() const { return JN_NPRESETS + (int)userPresets.size(); }
    int currentPatch() const { return program; }
    juce::String patchName(int index) { return getProgramName(index); }
    void loadPatch(int index);
    const juce::String getProgramName(int index) override;
    void changeProgramName(int, const juce::String &) override {}

    void getStateInformation(juce::MemoryBlock &destData) override;
    void setStateInformation(const void *data, int sizeInBytes) override;

    /* the user's own patches (WRITE): files in Documents/JD-NEIN/Patches, after the factory ones */
    struct UserPreset { juce::String name; std::vector<float> v; juce::String waves; };   /* (waves: its USER WAVES, as XML) */
    std::vector<UserPreset> userPresets;
    std::vector<juce::String> userCategories;   /* the subfolder each one is in ("" = none) */
    static juce::File presetFolder();
    void loadUserPresets();
    void keepLegacyBank();
    int savePreset(const juce::String &name);
    /* USER WAVE: a tone's own wave from a WAV or AIFF (a single cycle up to 4096 samples, else a sample: C4 as
       recorded, looped where the file says, else once); kept in the project and in a WRITE patch */
    struct UserWave { juce::String name; double sr = 44100.0; int ls = 0, le = 0; std::vector<float> data; };
    UserWave userWave[JN_NTONE];
    bool loadUserWave(int tone, const juce::File &file);   /* (and switches the tone's USER WAVE on) */
    void clearUserWave(int tone);
    std::unique_ptr<juce::XmlElement> userWavesXml() const;
    void userWavesFromXml(const juce::XmlElement *x);      /* (null: none) */
    /* a tone copied onto another (the display's TONE COPY) */
    void copyTone(int from, int to);
    struct Bulk {                                /* loading a patch/state/copy: no linking meanwhile */
        explicit Bulk(std::atomic<int> &c) : n(c) { ++n; }
        ~Bulk() { --n; }
        std::atomic<int> &n;
    };
    std::atomic<int> bulk{0};

    juce::AudioProcessorValueTreeState apvts;
    static juce::String paramId(int i) { return "p" + juce::String(i); }
    juce::RangedAudioParameter *param(int i) const { return params[(size_t)i]; }
    float value(int i) const { auto *p = params[(size_t)i]; return p->convertFrom0to1(p->getValue()); }
    void setValue(int i, float v);

    std::atomic<int> panicRequest{0};
    std::atomic<float> uiScale{0.62f};        /* the window's size (the panel's scale), saved with the project */
    static float lastScale();
    std::atomic<bool> powerOn{true};           /* the panel's POWER switch: off, the synth is silent and computes nothing (saved with the project) */
    float powerGain = 1.0f;                    /* (the fade when POWER is switched, no click) */
    bool powerDark = false;
    /* TONE LINK: the tones edited together (bit t = tone t; fewer than two: off). Not part of a patch, saved with the
       project. An edit on one linked tone - from the panel, the DAW's automation or MIDI - goes to the others. */
    std::atomic<int> toneLink{0};
    std::atomic<bool> mpeOn{false};            /* MPE: each note its own bend, pressure and slide (saved with the project) */
    swtd::MpeSlide mpeSlide;                     /* MPE slide: UP ONLY / AROUND KNOB / OFF, its depth (saved with the project) */
    int mpeHeld[17] = {}, mpeRpn[17][2] = {};   /* (MPE detection) */
    std::atomic<bool> paletteShown{true};      /* the palette under the rack shown (false: only the rack), saved with the project */
    static bool lastPalette();
    static void rememberPalette(bool shown);
    static void rememberScale(float s);
    juce::MidiKeyboardState keyboardState;

    /* for the panel (written each block) */
    std::atomic<float> toneMeter[JN_NTONE];
    std::atomic<float> meter{0.0f};
    std::atomic<int> voices{0};
    std::atomic<int> midiActivity{0};

private:
    struct LinkListener : juce::AudioProcessorParameter::Listener {
        JnProcessor &proc; int index;
        LinkListener(JnProcessor &p, int i) : proc(p), index(i) {}
        void parameterValueChanged(int, float v) override { proc.linkEdit(index, v); }
        void parameterGestureChanged(int, bool) override {}
    };
    std::vector<std::unique_ptr<LinkListener>> linkListeners;
    void linkEdit(int i, float v01);
    void setUserWave(int tone, UserWave w);
    std::atomic<jn_user_t *> pendingUser[JN_NTONE] {};    /* (handed to the engine at a block's start) */
    std::atomic<bool> pendingUserSet[JN_NTONE] {};

    jn_t *engine = nullptr;
    std::vector<juce::RangedAudioParameter *> params;
    std::vector<std::atomic<float> *> raw;
    float sent[JN_NPARAM];
    swtd::Glide glide;                       /* knobs on their way: no steps, no clicks */
    std::vector<float> mono;
    int program = 0, hostProgram = 0;
    juce::CriticalSection stateLock;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void handleMidi(const juce::MidiMessage &m);
    void sendParams(bool all);

public:
    /* the phone remote (swtd-remote/): the main controls from a phone on the Wi-Fi */
    swtd::remote::Remote remote{"JEIN", juce::Colour(0xff3fb5ff), this};

private:
    void setupRemote();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(JnProcessor)
};
