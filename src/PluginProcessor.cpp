/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (JD-NEIN) */
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "syx.h"
#include <cmath>

/* ------------------------------------------------------------------------------- parameters --- */
juce::String jnValueText(int i, float v)
{
    char t[40];
    jn_value_text(i, v, t, (int)sizeof t);
    return juce::String(t);
}

juce::AudioProcessorValueTreeState::ParameterLayout JnProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    std::vector<float> def((size_t)JN_NPARAM);
    jn_preset_values(0, def.data());
    for (int i = 0; i < JN_NPARAM; i++) {
        const jn_param_t *d = jn_param_info(i);
        juce::ParameterID id{ paramId(i), 1 };
        if (d->kind == PK_CHOICE) {
            juce::StringArray ch;
            for (int k = 0; k < d->count; k++) ch.add(d->choice[k]);
            layout.add(std::make_unique<juce::AudioParameterChoice>(id, d->name, ch, (int)def[(size_t)i]));
        } else if (d->kind == PK_SWITCH) {
            layout.add(std::make_unique<juce::AudioParameterChoice>(id, d->name, juce::StringArray{ "OFF", "ON" }, def[(size_t)i] > 0.5f ? 1 : 0));
        } else {
            layout.add(std::make_unique<juce::AudioParameterFloat>(
                id, d->name, juce::NormalisableRange<float>(0.0f, 1.0f), def[(size_t)i],
                juce::AudioParameterFloatAttributes().withStringFromValueFunction([i](float v, int) { return jnValueText(i, v); })));
        }
    }
    return layout;
}

JnProcessor::JnProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "JDNEIN", createLayout())
{
    for (int i = 0; i < JN_NPARAM; i++) {
        params.push_back(apvts.getParameter(paramId(i)));
        raw.push_back(apvts.getRawParameterValue(paramId(i)));
        sent[i] = -1.0f;
    }
    for (int t = 0; t < JN_NTONE; t++) toneMeter[t].store(0);
    engine = jn_new(44100.0f);
    uiScale.store(lastScale());
    paletteShown.store(lastPalette());
    loadUserPresets();
    setupRemote();
}

/* the phone remote: tone A's and tone B's filter and level (C and D in their own tabs), the effects, portamento,
 * ALL OFF and the patches (< >) */
void JnProcessor::setupRemote()
{
    using K = swtd::remote::Kind;
    static const char *const T[4] = {"TONE A", "TONE B", "TONE C", "TONE D"};
    for (int t = 0; t < JN_NTONE && t < 4; t++)
        for (auto [p, label] : {std::pair{(int)TP_CUTOFF, "Cutoff"}, {(int)TP_RES, "Resonance"}, {(int)TP_F_ENV, "Env Depth"}, {(int)TP_LEVEL, "Level"},
                                {(int)TP_AE_T1, "A Attack"}, {(int)TP_AE_T2, "A Decay"}, {(int)TP_AE_LS, "A Sustain"}, {(int)TP_AE_T4, "A Release"}})
            remote.addParam(paramId(t * TP_COUNT + p), label, T[t]);
    for (auto [p, label] : {std::pair{(int)P_DS_DRIVE, "Distortion"}, {(int)P_PH_MIX, "Phaser"}, {(int)P_CH_LEVEL, "Chorus"}, {(int)P_DL_CLVL, "Delay"},
                            {(int)P_DL_FB, "Feedback"}, {(int)P_RV_LEVEL, "Reverb"}, {(int)P_RV_TIME, "Rev Time"}, {(int)P_FX_BAL, "FX Balance"}})
        remote.addParam(paramId(p), label, "FX");
    remote.addParam(paramId(P_PORTA), "Portamento", "PERFORM", K::toggle);
    remote.addParam(paramId(P_SOLO), "Solo", "PERFORM", K::toggle);
    remote.addParam(paramId(P_PORTA_TIME), "Porta Time", "PERFORM");
    remote.addParam(paramId(P_LEVEL), "Level", "PERFORM");
    remote.addAction("alloff", "All Off", "PERFORM", [this] { panicRequest = 1; }, K::pad);
    remote.setPresetHooks([this](int d) {
                              const int n = numPatches();
                              if (n > 0)
                                  loadPatch((juce::jlimit(0, n - 1, program) + d + n) % n);
                          },
                          [this] { return getProgramName(program); });
    remote.start();
}


/* the user's folder: Documents/JEIN (until 0.5 Documents/JD-NEIN - its contents come along once, the old folder left as it was) */
static juce::File userFolder()
{
    auto docs = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory);
    auto now = docs.getChildFile("JEIN"), old = docs.getChildFile("JD-NEIN");
    if (!now.isDirectory() && old.isDirectory())
        old.copyDirectoryTo(now);
    return now;
}

static juce::File settingsFile()
{
    return userFolder().getChildFile("settings.xml");
}
float JnProcessor::lastScale()
{
    if (auto xml = juce::XmlDocument::parse(settingsFile()))
        if (xml->hasAttribute("uiScale"))
            return (float)juce::jlimit(0.4, 1.5, xml->getDoubleAttribute("uiScale"));
    return -1.0f;   /* never set: the editor opens fitted to the screen */
}
bool JnProcessor::lastPalette()
{
    if (auto xml = juce::XmlDocument::parse(settingsFile()))
        return xml->getBoolAttribute("palette", true);
    return true;
}
void JnProcessor::rememberPalette(bool shown)
{
    juce::XmlElement xml("JDNEINSETTINGS");
    if (auto old = juce::XmlDocument::parse(settingsFile())) xml = *old;
    xml.setAttribute("palette", shown);
    settingsFile().getParentDirectory().createDirectory();
    xml.writeTo(settingsFile());
}
void JnProcessor::rememberScale(float s)
{
    juce::XmlElement xml("JDNEINSETTINGS");
    if (auto old = juce::XmlDocument::parse(settingsFile())) xml = *old;
    xml.setAttribute("uiScale", (double)juce::jlimit(0.4f, 1.5f, s));
    settingsFile().getParentDirectory().createDirectory();
    xml.writeTo(settingsFile());
}

JnProcessor::~JnProcessor() { jn_free(engine); }

bool JnProcessor::isBusesLayoutSupported(const BusesLayout &layouts) const
{
    auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::stereo() && out != juce::AudioChannelSet::mono()) return false;
    return true;
}

void JnProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    const juce::ScopedLock sl(stateLock);
    mono.assign((size_t)juce::jmax(samplesPerBlock, 4096), 0.0f);
    jn_set_rate(engine, (float)sampleRate);
    for (int i = 0; i < JN_NPARAM; i++) sent[i] = -1.0f;
    sendParams(true);
    keyboardState.reset();
}

void JnProcessor::sendParams(bool all)
{
    for (int i = 0; i < JN_NPARAM; i++) {
        float v = raw[(size_t)i]->load();
        if (all || v != sent[i]) { jn_param(engine, i, v); sent[i] = v; }
    }
}

void JnProcessor::setValue(int i, float v)
{
    auto *p = params[(size_t)i];
    p->setValueNotifyingHost(p->convertTo0to1(juce::jlimit(0.0f, jn_param_max(i), v)));
}

/* ------------------------------------------------------------------------------------ MIDI --- */
void JnProcessor::handleMidi(const juce::MidiMessage &m)
{
    if (m.isNoteOn()) { jn_note_on(engine, m.getNoteNumber(), m.getFloatVelocity()); midiActivity.store(1); }
    else if (m.isNoteOff()) jn_note_off(engine, m.getNoteNumber());
    else if (m.isPitchWheel()) jn_bend(engine, (float)(m.getPitchWheelValue() - 8192) / 8192.0f);
    else if (m.isChannelPressure()) jn_pressure(engine, (float)m.getChannelPressureValue() / 127.0f);
    else if (m.isAftertouch()) jn_pressure(engine, (float)m.getAfterTouchValue() / 127.0f);
    else if (m.isController()) {
        int cc = m.getControllerNumber(), v = m.getControllerValue();
        if (cc == 1) jn_modwheel(engine, (float)v / 127.0f);
        else if (cc == 2) jn_breath(engine, (float)v / 127.0f);
        else if (cc == 4) jn_foot(engine, (float)v / 127.0f);
        else if (cc == 11) jn_expression(engine, (float)v / 127.0f);
        else if (cc == 64) jn_sustain(engine, v >= 64);
        else if (cc == 74) jn_brightness(engine, (float)v / 127.0f);   /* (around every tone's CUTOFF slider: never holds it) */
        else if (cc == 120 || cc == 123) jn_all_off(engine);
    } else if (m.isAllNotesOff()) jn_all_off(engine);
}

void JnProcessor::processBlock(juce::AudioBuffer<float> &buffer, juce::MidiBuffer &midi)
{
    juce::ScopedNoDenormals noDenormals;
    const juce::ScopedTryLock sl(stateLock);
    int n = buffer.getNumSamples();
    if (!sl.isLocked()) { buffer.clear(); return; }
    keyboardState.processNextMidiBuffer(midi, 0, n, true);
    sendParams(false);
    if (panicRequest.exchange(0)) jn_all_off(engine);
    float *l = buffer.getWritePointer(0);
    float *r = buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : nullptr;
    if (!r) { if (mono.size() < (size_t)n) mono.resize((size_t)n); r = mono.data(); }
    int pos = 0;
    for (const auto meta : midi) {
        int at = juce::jlimit(0, n, meta.samplePosition);
        if (at > pos) { jn_render(engine, l + pos, r + pos, at - pos); pos = at; }
        handleMidi(meta.getMessage());
    }
    if (pos < n) jn_render(engine, l + pos, r + pos, n - pos);
    if (buffer.getNumChannels() == 1) for (int i = 0; i < n; i++) l[i] = 0.5f * (l[i] + r[i]);
    for (int c = 2; c < buffer.getNumChannels(); c++) buffer.clear(c, 0, n);
    for (int t = 0; t < JN_NTONE; t++) toneMeter[t].store(jn_tone_level(engine, t));
    meter.store(jn_level(engine));
    voices.store(jn_active(engine));
}

/* -------------------------------------------------------------------------------- programs --- */
static bool keptOnProgramChange(int i) { return i == P_TUNE || i == P_VOLUME || i == P_EDIT_TONE; }   /* (settings, not sound) */

void JnProcessor::setCurrentProgram(int index)
{
    /* from the host: the program it already shows is no change (it echoes its own value back, after a state too) */
    if (index < 0 || index >= JN_NPRESETS || index == getCurrentProgram()) return;
    loadPatch(index);
}

void JnProcessor::loadPatch(int index)
{
    if (index < 0 || index >= numPatches()) return;
    program = index;
    if (index < JN_NPRESETS) hostProgram = index;
    std::vector<float> v((size_t)JN_NPARAM);
    if (index < JN_NPRESETS) jn_preset_values(index, v.data());
    else v = userPresets[(size_t)(index - JN_NPRESETS)].v;
    for (int i = 0; i < JN_NPARAM; i++) {
        if (keptOnProgramChange(i)) continue;
        auto *p = params[(size_t)i];
        p->setValueNotifyingHost(p->convertTo0to1(v[(size_t)i]));
    }
    updateHostDisplay(ChangeDetails().withProgramChanged(true));
}

const juce::String JnProcessor::getProgramName(int index)
{
    if (index >= 0 && index < JN_NPRESETS) return JN_PRESETS[index].name;
    if (index >= JN_NPRESETS && index < numPatches()) return userPresets[(size_t)(index - JN_NPRESETS)].name;
    return {};
}

juce::File JnProcessor::presetFolder()
{
    return userFolder().getChildFile("Patches");
}

void JnProcessor::loadUserPresets()
{
    userPresets.clear();
    auto files = presetFolder().findChildFiles(juce::File::findFiles, false, "*.jdn");
    files.sort();
    std::vector<float> def((size_t)JN_NPARAM);
    jn_preset_values(0, def.data());
    for (auto &f : files)
        if (auto xml = juce::XmlDocument::parse(f)) {
            if (!xml->hasTagName("JDNPATCH")) continue;
            UserPreset u;
            u.name = xml->getStringAttribute("name", f.getFileNameWithoutExtension());
            u.v.resize((size_t)JN_NPARAM);
            for (int i = 0; i < JN_NPARAM; i++)
                u.v[(size_t)i] = juce::jlimit(0.0f, jn_param_max(i), (float)xml->getDoubleAttribute("p" + juce::String(i), def[(size_t)i]));
            userPresets.push_back(std::move(u));
        }
}

int JnProcessor::savePreset(const juce::String &name)
{
    auto clean = name.trim().toUpperCase().substring(0, 16);
    if (clean.isEmpty()) return -1;
    juce::XmlElement xml("JDNPATCH");
    xml.setAttribute("name", clean);
    xml.setAttribute("version", 1);
    for (int i = 0; i < JN_NPARAM; i++) xml.setAttribute("p" + juce::String(i), (double)value(i));
    auto folder = presetFolder();
    folder.createDirectory();
    if (!xml.writeTo(folder.getChildFile(juce::File::createLegalFileName(clean) + ".jdn"))) return -1;
    loadUserPresets();
    for (size_t i = 0; i < userPresets.size(); i++)
        if (userPresets[i].name == clean) {
            program = JN_NPRESETS + (int)i;
            updateHostDisplay(ChangeDetails().withProgramChanged(true));
            return program;
        }
    return -1;
}

int JnProcessor::importSyx(const juce::File &file)
{
    juce::MemoryBlock data;
    if (!file.loadFileAsData(data) || data.getSize() == 0) return 0;
    std::vector<jn_syx_patch_t> got(1 + 7 + 64 + 64);
    int n = jn_syx_read((const uint8_t *)data.getData(), data.getSize(), got.data(), (int)got.size());
    if (n <= 0) return 0;
    auto folder = presetFolder();
    folder.createDirectory();
    juce::String first;
    for (int k = 0; k < n; k++) {
        auto &g = got[(size_t)k];
        auto name = juce::String(g.name).trim().toUpperCase().substring(0, 16);
        juce::XmlElement xml("JDNPATCH");
        xml.setAttribute("name", name);
        xml.setAttribute("version", 1);
        xml.setAttribute("from", file.getFileName() + " " + juce::String(g.where));
        for (int i = 0; i < JN_NPARAM; i++) xml.setAttribute("p" + juce::String(i), (double)juce::jlimit(0.0f, jn_param_max(i), g.v[i]));
        /* the file: its name, where it lay in the JD (so two of the same name both stay) */
        auto fn = juce::File::createLegalFileName(name + " (" + juce::String(g.where) + ")") + ".jdn";
        xml.writeTo(folder.getChildFile(fn));
        if (k == 0) first = name;
    }
    loadUserPresets();
    for (size_t i = 0; i < userPresets.size(); i++)
        if (userPresets[i].name == first) { loadPatch(JN_NPRESETS + (int)i); break; }
    updateHostDisplay(ChangeDetails().withProgramChanged(true));
    return n;
}

void JnProcessor::copyTone(int from, int to)
{
    if (from == to) return;
    for (int i = 0; i < TP_COUNT; i++) setValue(TP(to, i), value(TP(from, i)));
}

/* ----------------------------------------------------------------------------------- state --- */
void JnProcessor::getStateInformation(juce::MemoryBlock &dest)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    xml->setAttribute("program", program);
    xml->setAttribute("hostProgram", hostProgram);
    xml->setAttribute("patchName", patchName(program));
    if (uiScale.load() > 0.0f) xml->setAttribute("uiScale", (double)uiScale.load());
    xml->setAttribute("palette", paletteShown.load());
    copyXmlToBinary(*xml, dest);
}

void JnProcessor::setStateInformation(const void *data, int size)
{
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, size));
    if (!xml || !xml->hasTagName(apvts.state.getType())) return;
    program = juce::jlimit(0, numPatches() - 1, xml->getIntAttribute("program", 0));
    hostProgram = juce::jlimit(0, JN_NPRESETS - 1, xml->getIntAttribute("hostProgram", program < JN_NPRESETS ? program : 0));
    if (program < JN_NPRESETS) hostProgram = program;
    /* a user patch: found by its name (the folder may have changed since) */
    auto savedName = xml->getStringAttribute("patchName");
    if (savedName.isNotEmpty() && program >= JN_NPRESETS && patchName(program) != savedName)
        for (int i = JN_NPRESETS; i < numPatches(); i++)
            if (patchName(i) == savedName) { program = i; break; }
    uiScale.store(xml->hasAttribute("uiScale") ? (float)juce::jlimit(0.4, 1.5, xml->getDoubleAttribute("uiScale")) : lastScale());
    paletteShown.store(xml->getBoolAttribute("palette", lastPalette()));
    apvts.replaceState(juce::ValueTree::fromXml(*xml));
}

juce::AudioProcessorEditor *JnProcessor::createEditor() { return new JnEditor(*this); }

juce::AudioProcessor *JUCE_CALLTYPE createPluginFilter() { return new JnProcessor(); }
