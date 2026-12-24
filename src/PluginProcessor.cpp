/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (JD-NEIN) */
#include "PluginProcessor.h"
#include "../dsp/link.h"
#include "SwtdPresets.h"
#include "PluginEditor.h"
#include "SwtdWelcome.h"
#include <cmath>
#include "SwtdFolder.h"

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
    /* VCM (not part of a patch: the instrument's own voice cards, for every sound) */
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ "vcm", 1 }, "VCM", juce::NormalisableRange<float>(0.0f, 100.0f, 1.0f), 0.0f,
                                                           juce::AudioParameterFloatAttributes().withLabel("%")));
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
    for (int i = 0; i < TP(JN_NTONE, 0); i++) {
        linkListeners.push_back(std::make_unique<LinkListener>(*this, i));
        params[(size_t)i]->addListener(linkListeners.back().get());
    }
    for (int t = 0; t < JN_NTONE; t++) toneMeter[t].store(0);
    engine = jn_new(44100.0f);
    uiScale.store(lastScale());
    paletteShown.store(lastPalette());
    keepLegacyBank();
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
    auto now = swtd::folder::of("JEIN"), old = swtd::folder::of("JD-NEIN");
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

JnProcessor::~JnProcessor()
{
    for (auto &l : linkListeners) params[(size_t)l->index]->removeListener(l.get());
    for (auto &p : pendingUser) jn_user_free(p.exchange(nullptr));
    jn_free(engine);
}

bool JnProcessor::isBusesLayoutSupported(const BusesLayout &layouts) const
{
    auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::stereo() && out != juce::AudioChannelSet::mono()) return false;
    return true;
}

void JnProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    const juce::ScopedLock sl(stateLock);
    glide.prepare(sampleRate, params);
    mono.assign((size_t)juce::jmax(samplesPerBlock, 4096), 0.0f);
    jn_set_rate(engine, (float)sampleRate);
    for (int i = 0; i < JN_NPARAM; i++) sent[i] = -1.0f;
    sendParams(true);
    keyboardState.reset();
    std::fill(std::begin(mpeHeld), std::end(mpeHeld), 0);   /* (a lost note-off must not switch MPE on later) */
}

void JnProcessor::sendParams(bool all)
{
    for (int i = 0; i < JN_NPARAM; i++) {
        float v = raw[(size_t)i]->load();
        if (all || v != sent[i]) { if (!glide.to(i, v, all)) jn_param(engine, i, v); sent[i] = v; }
    }
    glide.settle([&](int i, float v) { jn_param(engine, i, v); });
}

void JnProcessor::setValue(int i, float v)
{
    auto *p = params[(size_t)i];
    p->setValueNotifyingHost(p->convertTo0to1(juce::jlimit(0.0f, jn_param_max(i), v)));
}

/* ------------------------------------------------------------------------------------ MIDI --- */
void JnProcessor::handleMidi(const juce::MidiMessage &m)
{
    /* a learned CC comes first (the fixed CCs below skip it); an MPE note's own CCs stay the note's */
    if (midiLearn.handle(m, *this, mpeOn && m.getChannel() >= 2))
        return;
    const int ch = m.getChannel();
    /* MPE switches itself on: the controller's MPE message (RPN 6 on channel 1), or notes held on two member
       channels (2..16) at once */
    if (ch >= 1 && ch <= 16) {
        if (m.isController()) {
            const int c = m.getControllerNumber(), v = m.getControllerValue();
            if (c == 101) mpeRpn[ch][0] = v;
            else if (c == 100) mpeRpn[ch][1] = v;
            else if (c == 6 && ch == 1 && mpeRpn[1][0] == 0 && mpeRpn[1][1] == 6) mpeOn = v > 0;
        } else if (ch >= 2 && m.isNoteOn()) {
            for (int c = 2; c <= 16; c++) if (c != ch && mpeHeld[c] > 0) mpeOn = true;
            mpeHeld[ch]++;
        } else if (ch >= 2 && m.isNoteOff() && mpeHeld[ch] > 0) mpeHeld[ch]--;
    }
    jn_mpe(engine, mpeOn.load() ? 1 : 0);
    if (m.isNoteOn()) { jn_note_on_ch(engine, m.getNoteNumber(), m.getFloatVelocity(), ch); midiActivity.store(1); }
    else if (m.isNoteOff()) jn_note_off(engine, m.getNoteNumber());
    else if (m.isPitchWheel()) jn_bend_ch(engine, (float)(m.getPitchWheelValue() - 8192) / 8192.0f, ch);
    else if (m.isChannelPressure()) jn_pressure_ch(engine, (float)m.getChannelPressureValue() / 127.0f, ch);
    else if (m.isAftertouch()) jn_pressure(engine, (float)m.getAfterTouchValue() / 127.0f);
    else if (m.isController()) {
        int cc = m.getControllerNumber(), v = m.getControllerValue();
        if (cc == 1) jn_modwheel(engine, (float)v / 127.0f);
        else if (cc == 2) jn_breath(engine, (float)v / 127.0f);
        else if (cc == 4) jn_foot(engine, (float)v / 127.0f);
        else if (cc == 11) jn_expression(engine, (float)v / 127.0f);
        else if (cc == 64) jn_sustain(engine, v >= 64);
        else if (cc == 74 && mpeOn.load() && ch >= 2) jn_slide(engine, ch, mpeSlide.map((float)v / 127.0f));   /* (MPE slide: that note's) */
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
    /* POWER off: once the fade is done, silence - no notes, nothing computed */
    const bool on = powerOn.load();
    if (!on && powerGain <= 0.0f) {
        if (!powerDark) { jn_all_off(engine); powerDark = true; }
        buffer.clear(); meter.store(0); voices.store(0);
        for (int t = 0; t < JN_NTONE; t++) toneMeter[t].store(0);
        return;
    }
    powerDark = false;
    sendParams(false);
    if (panicRequest.exchange(0)) jn_all_off(engine);
    if (auto *vp = apvts.getRawParameterValue("vcm")) jn_vcm(engine, vp->load() / 100.0f);
    for (int t = 0; t < JN_NTONE; t++)   /* USER WAVE: a new one (or none) for a tone */
        if (pendingUserSet[t].exchange(false))
            jn_user_free(jn_user_set(engine, t, pendingUser[t].exchange(nullptr)));
    float *l = buffer.getWritePointer(0);
    float *r = buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : nullptr;
    if (!r) { if (mono.size() < (size_t)n) mono.resize((size_t)n); r = mono.data(); }
    int pos = 0;
    auto render = [&](int from, int len) {
        glide.render(len, [&](int i, float v) { jn_param(engine, i, v); },
                     [&](int at, int k) { jn_render(engine, l + from + at, r + from + at, k); });
    };
    for (const auto meta : midi) {
        int at = juce::jlimit(0, n, meta.samplePosition);
        if (at > pos) { render(pos, at - pos); pos = at; }
        handleMidi(meta.getMessage());
    }
    if (pos < n) render(pos, n - pos);
    if (buffer.getNumChannels() == 1) for (int i = 0; i < n; i++) l[i] = 0.5f * (l[i] + r[i]);
    for (int c = 2; c < buffer.getNumChannels(); c++) buffer.clear(c, 0, n);
    /* (POWER switched: a 20 ms fade, no click) */
    if (!on || powerGain < 1.0f) {
        const float step = 1.0f / (0.02f * (float)juce::jmax(8000.0, getSampleRate()));
        float *rr = buffer.getNumChannels() > 1 ? r : nullptr;
        for (int i = 0; i < n; i++) {
            powerGain = on ? juce::jmin(1.0f, powerGain + step) : juce::jmax(0.0f, powerGain - step);
            l[i] *= powerGain;
            if (rr) rr[i] *= powerGain;
        }
    }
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
    Bulk b(bulk);
    program = index;
    if (index < JN_NPRESETS) hostProgram = index;
    std::vector<float> v((size_t)JN_NPARAM);
    if (index < JN_NPRESETS) jn_preset_values(index, v.data());
    else {
        v = userPresets[(size_t)(index - JN_NPRESETS)].v;
        auto &ws = userPresets[(size_t)(index - JN_NPRESETS)].waves;   /* (its own waves, if it has any) */
        if (ws.isNotEmpty())
            if (auto x = juce::XmlDocument::parse(ws)) userWavesFromXml(x.get());
    }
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

/* the factory is now the INIT PATCH and three SIGNATURE sounds; a player who had the plugin before keeps the old bank,
 * written once as their own into the Legacy folder (new players start without it). Their own are never touched. */
void JnProcessor::keepLegacyBank()
{
    bool usedBefore = settingsFile().existsAsFile() || presetFolder().getParentDirectory().isDirectory();
    if (!welcome::firstRun("JEIN", usedBefore))
        return;
    auto folder = presetFolder().getChildFile("Legacy");
    if (!folder.createDirectory())
        return;
    std::vector<float> v((size_t)JN_NPARAM);
    for (int k = 0; k < JN_NLEGACY; k++) {
        jn_legacy_values(k, v.data());
        juce::XmlElement xml("JDNPATCH");
        xml.setAttribute("name", juce::String(JN_LEGACY[k].name));
        xml.setAttribute("version", 1);
        for (int i = 0; i < JN_NPARAM; i++) xml.setAttribute("p" + juce::String(i), (double)v[(size_t)i]);
        auto f = folder.getChildFile(juce::String(k + 1).paddedLeft('0', 3) + " " + juce::File::createLegalFileName(JN_LEGACY[k].name) + ".jdn");
        if (!f.existsAsFile())
            xml.writeTo(f);
    }
}

void JnProcessor::loadUserPresets()
{
    userPresets.clear();
    userCategories.clear();
    /* every subfolder is a category (Bass, Pads ...); loose files first, the old bank (Legacy) last */
    auto files = swtd::presets::files(presetFolder(), "*.jdn", {"JD-NEIN"});
    std::vector<float> def((size_t)JN_NPARAM);
    jn_preset_values(0, def.data());
    for (auto &f : files)
        if (auto xml = juce::XmlDocument::parse(f)) {
            if (!xml->hasTagName("JDNPATCH")) continue;
            UserPreset u;
            u.name = xml->getStringAttribute("name", f.getFileNameWithoutExtension());
            if (auto *w = xml->getChildByName("USERWAVES")) u.waves = w->toString();
            u.v.resize((size_t)JN_NPARAM);
            for (int i = 0; i < JN_NPARAM; i++)
                u.v[(size_t)i] = juce::jlimit(0.0f, jn_param_max(i), (float)xml->getDoubleAttribute("p" + juce::String(i), def[(size_t)i]));
            userPresets.push_back(std::move(u));
            userCategories.push_back(swtd::presets::categoryOf(f, presetFolder()));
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
    if (auto w = userWavesXml()) xml.addChildElement(w.release());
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

/* ------------------------------------------------------------------------------ USER WAVE --- */
void JnProcessor::setUserWave(int t, UserWave w)
{
    jn_user_t *e = w.data.size() >= 2 ? jn_user_new(w.data.data(), (int)w.data.size(), (float)w.sr, w.ls, w.le) : nullptr;
    userWave[t] = std::move(w);
    if (auto *old = pendingUser[t].exchange(e)) jn_user_free(old);   /* (one the engine had not taken yet) */
    pendingUserSet[t].store(true);
}

bool JnProcessor::loadUserWave(int t, const juce::File &file)
{
    if (t < 0 || t >= JN_NTONE) return false;
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> r(fm.createReaderFor(file));
    if (!r || r->lengthInSamples < 2) return false;
    const int len = (int)juce::jmin<juce::int64>(r->lengthInSamples, (juce::int64)(r->sampleRate * 10.0));   /* (10 s at most) */
    juce::AudioBuffer<float> b((int)juce::jmax(1u, r->numChannels), len);
    r->read(&b, 0, len, 0, true, true);
    UserWave w;
    w.name = file.getFileNameWithoutExtension();
    w.sr = r->sampleRate;
    w.data.assign((size_t)len, 0.0f);
    for (int c = 0; c < b.getNumChannels(); c++)
        for (int i = 0; i < len; i++) w.data[(size_t)i] += b.getSample(c, i) / (float)b.getNumChannels();
    /* a loop the file carries (WAV smpl, AIFF markers) */
    auto &md = r->metadataValues;
    if (md.containsKey("Loop0Start") && md.containsKey("Loop0End")) {
        w.ls = md["Loop0Start"].getIntValue();
        w.le = md["Loop0End"].getIntValue() + 1;
    }
    setUserWave(t, std::move(w));
    setValue(P_USER_A + t, 1.0f);
    return true;
}

void JnProcessor::clearUserWave(int t)
{
    if (t < 0 || t >= JN_NTONE) return;
    setUserWave(t, UserWave());
    setValue(P_USER_A + t, 0.0f);
}

std::unique_ptr<juce::XmlElement> JnProcessor::userWavesXml() const
{
    std::unique_ptr<juce::XmlElement> x;
    for (int t = 0; t < JN_NTONE; t++) {
        const auto &w = userWave[t];
        if (w.data.size() < 2) continue;
        if (!x) x = std::make_unique<juce::XmlElement>("USERWAVES");
        auto *e = x->createNewChildElement("WAVE");
        e->setAttribute("tone", t);
        e->setAttribute("name", w.name);
        e->setAttribute("sr", w.sr);
        e->setAttribute("ls", w.ls);
        e->setAttribute("le", w.le);
        juce::MemoryBlock mb(w.data.size() * 2);   /* (16 bit) */
        auto *p = (juce::int16 *)mb.getData();
        for (size_t i = 0; i < w.data.size(); i++) p[i] = (juce::int16)juce::jlimit(-32767, 32767, (int)std::lround(w.data[i] * 32767.0f));
        e->setAttribute("data", mb.toBase64Encoding());
    }
    return x;
}

void JnProcessor::userWavesFromXml(const juce::XmlElement *x)
{
    bool had[JN_NTONE] = {};
    if (x)
        for (auto *e : x->getChildWithTagNameIterator("WAVE")) {
            int t = e->getIntAttribute("tone", -1);
            if (t < 0 || t >= JN_NTONE) continue;
            juce::MemoryBlock mb;
            if (!mb.fromBase64Encoding(e->getStringAttribute("data")) || mb.getSize() < 4) continue;
            UserWave w;
            w.name = e->getStringAttribute("name");
            w.sr = e->getDoubleAttribute("sr", 44100.0);
            w.ls = e->getIntAttribute("ls");
            w.le = e->getIntAttribute("le");
            auto *p = (const juce::int16 *)mb.getData();
            w.data.resize(mb.getSize() / 2);
            for (size_t i = 0; i < w.data.size(); i++) w.data[i] = (float)p[i] / 32767.0f;
            setUserWave(t, std::move(w));
            had[t] = true;
        }
    for (int t = 0; t < JN_NTONE; t++)
        if (!had[t] && userWave[t].data.size() >= 2) setUserWave(t, UserWave());
}

void JnProcessor::linkEdit(int i, float v01)
{
    static thread_local bool inside = false;     /* (our own writes below come back here) */
    if (inside || bulk.load() > 0) return;
    int out[JN_NTONE];
    const int n = jn_link_targets(toneLink.load(), i, out);
    if (n == 0) return;
    inside = true;
    for (int k = 0; k < n; k++)
        if (auto *p = params[(size_t)out[k]]; p->getValue() != v01) p->setValueNotifyingHost(v01);
    inside = false;
}

void JnProcessor::copyTone(int from, int to)
{
    Bulk b(bulk);
    if (from == to) return;
    for (int i = 0; i < TP_COUNT; i++) setValue(TP(to, i), value(TP(from, i)));
}

/* ----------------------------------------------------------------------------------- state --- */
void JnProcessor::getStateInformation(juce::MemoryBlock &dest)
{
    auto state = apvts.copyState();
    mpeSlide.save(state);
    midiLearn.save(state, *this);
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    xml->setAttribute("program", program);
    xml->setAttribute("hostProgram", hostProgram);
    xml->setAttribute("patchName", patchName(program));
    if (uiScale.load() > 0.0f) xml->setAttribute("uiScale", (double)uiScale.load());
    xml->setAttribute("palette", paletteShown.load());
    xml->setAttribute("mpe", mpeOn.load());
    xml->setAttribute("toneLink", toneLink.load());
    xml->setAttribute("power", powerOn.load());
    if (auto w = userWavesXml()) xml->addChildElement(w.release());
    copyXmlToBinary(*xml, dest);
}

void JnProcessor::setStateInformation(const void *data, int size)
{
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, size));
    if (!xml || !xml->hasTagName(apvts.state.getType())) return;
    Bulk b(bulk);
    toneLink.store(xml->getIntAttribute("toneLink", 0) & 0xF);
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
    mpeOn.store(xml->getBoolAttribute("mpe", false));
    powerOn.store(xml->getBoolAttribute("power", true));
    userWavesFromXml(xml->getChildByName("USERWAVES"));
    if (auto *w = xml->getChildByName("USERWAVES")) xml->removeChildElement(w, true);   /* (not a parameter) */
    auto mlState = juce::ValueTree::fromXml(*xml);
    mpeSlide.load(mlState);
    midiLearn.load(mlState, *this);
    apvts.replaceState(mlState);
}

namespace { struct UiKeep {
    juce::SharedResourcePointer<jn_ui::UiResources> r0;
};

} // namespace

juce::AudioProcessorEditor *JnProcessor::createEditor() {
    /* the drawn panel (knobs, keys, textures) kept while the plugin is loaded, not only while a window is open:
       closing and opening the editor draws nothing again (freed with this instance, on the message thread) */
    if (!uiKeep) uiKeep = std::make_shared<UiKeep>(); return new JnEditor(*this); }

juce::AudioProcessor *JUCE_CALLTYPE createPluginFilter() { return new JnProcessor(); }
