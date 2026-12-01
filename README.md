# JEIN

**Bis Version 0.5 hieß JEIN „JD-NEIN“.** Beim Update die alte `JD-NEIN.vst3` (Mac: auch `JD-NEIN.component`, `JD-NEIN.app`) löschen, sonst steht das Plugin zweimal in der Liste. Eigene Patches und Einstellungen werden beim ersten Start von `Dokumente/JD-NEIN` nach `Dokumente/JEIN` übernommen; alte Projekte laden wie gewohnt.

A 24-voice four-tone synthesizer by **swtdr34mz**, in the spirit of the Roland JD-990:
every patch four tones (A, B, C, D), each its own synth - a wave generator (89 waves made from recipes, no samples:
the analogue shapes, spectra, choirs and string sections that breathe and bow, brass that blats, pianos, FM keys and
bells, mallets with their own decaying partials, plucked strings, noises and one-shot attacks), FXM, TONE DELAY
(NORMAL, HOLD, K-OFF N, K-OFF D, PLAYMATE), a resonant TVF (LPF, BPF, HPF) that bites and clips, a TVA
with PAN, RND and ALT panning, three envelopes in T1-L1-T2-L2-T3-Ls form with velocity, time velocity and
time key follow, two LFOs with their own pitch, TVF and TVA depths, a control matrix (two sources, four destinations
each), velocity curves and velocity ranges; the pairs A&B and C&D joined by their STRUCTURE (TYPE 1-6: apart, the
filters doubled, the ring modulator before or after them). Then the effects: EQ, GROUP A (DISTORTION, PHASER,
SPECTRUM, ENHANCER in any of 24 orders), GROUP B (CHORUS, the triple-tap DELAY, REVERB with ten types, in any of six
orders), BALANCE and two FX controls. The rack unit with its backlit LCD on top, a slider palette below.
VST3 for Windows, VST3 / AU for the Mac, VST3 / LV2 for Linux.

![JEIN](docs/panel.png)

## Download

[Releases](https://github.com/swtdr34mz-afk/JEIN/releases) → the newest → **JEIN-Windows.zip**,
**JEIN-macOS.zip** or **JEIN-Linux.tar.gz**.

## Installieren

- **Windows:** Zip entpacken, den Ordner `JEIN.vst3` nach `C:\Program Files\Common Files\VST3\` kopieren, in der
  DAW die Plugins neu einlesen. Hersteller: swtdr34mz.
- **Mac:** Zip entpacken. `JEIN.vst3` nach `~/Library/Audio/Plug-Ins/VST3/`, `JEIN.component` nach
  `~/Library/Audio/Plug-Ins/Components/` (Logic, Ableton als AU). Beim ersten Start meldet macOS ggf., dass der
  Entwickler nicht verifiziert ist: Systemeinstellungen → Datenschutz & Sicherheit → *Trotzdem öffnen*.
- **Linux:** `tar xzf JEIN-Linux.tar.gz`; `JEIN.vst3` nach `~/.vst3/`, `JEIN.lv2` nach `~/.lv2/`
  (Bitwig, Reaper, Ardour). `JEIN` ist die Standalone-App (JACK oder ALSA).

## Bedienung

Oben das Rack, unten die Palette mit den Schiebereglern:

- **TONE SELECT A–D** wählt den Tone, den die Palette und die EDIT-Seiten gerade bearbeiten (auch links an der
  Palette). **TONE SW A–D** schaltet die Tones ein und aus.
- **PLAY:** das Display zeigt den Patch, die vier Tones mit ihren Wellen, die Struktur und die Effekte. **VALUE**
  (das Rad), **INC / DEC** oder **PAGE** blättern durch die Patches; ein Klick aufs Display öffnet die Liste nach
  Kategorien.
- **EDIT / COMMON / EFX:** die Bearbeitungsseiten – EDIT alles eines Tones (WG, Pitch-Hüllkurve, TVF, TVA, Bias, Hüllkurven,
  LFOs, Control, Key Range), COMMON alles des Patches (Level, Oktave, Solo / Legato, Portamento, Bender, Structure,
  Analog Feel, EQ, Stimmung), EFX alle Effekte. **PAGE < >** blättert, **CURSOR** wählt die Zeile, **VALUE** /
  **INC / DEC** ändern sie. Auf dem Display selbst: eine Zeile anklicken und ziehen, oder das Mausrad.
- **WRITE:** den Klang unter einem Namen speichern (Dokumente/JEIN/Patches); er steht danach hinter den
  Werks-Patches, auch in der Programmliste der DAW.
- **JD-990-Patches importieren:** auf den DATA-CARD-Schlitz klicken (oder eine .syx-Datei aufs Panel ziehen) und
  einen SysEx-Dump des JD-990 wählen. Jeder Patch darin (intern, Card, Temporary, die Performance-Parts) wird ein
  eigener Patch in Dokumente/JEIN/Patches; die Wellen werden die nächsten Wellen von JEIN.
- **Die Palette:** WG (Welle, Coarse, Fine, Random Pitch, LFO-Tiefen), PITCH ENV, TVF (Mode, Cutoff, Resonance, Key
  Follow, Hüllkurve, Velocity, LFO), TVF ENV, TVA, TVA ENV, LFO 1 und 2 (Welle mit WAVE, Rate, Delay, Fade), die
  Effekte mit ihren ON-Tasten, COMMON (Level, Portamento mit ON, Analog Feel). Wer einen Regler bewegt, sieht ihn
  groß im Display.
- **Regler:** ziehen (Shift: fein), Doppelklick: Grundwert, Mausrad. **Rechtsklick:** das Menü der DAW für diesen
  Parameter (MIDI Learn, Automation …) – auch auf den Tasten und den Zeilen im Display. **CC 74** verschiebt den
  Cutoff aller Tones um die Reglerstellung herum, ohne sie festzuhalten. Mod-Rad, Aftertouch, Expression (CC 11) und
  Velocity über die Control-Slots, Sustain (CC 64).
- **Tooltips:** mit der Maus über einem Regler stehen bleiben: sein Name und eine Zeile, was er tut. Das **?** öffnet das Handbuch und schaltet die Tooltips aus und wieder an (für alle swtdr34mz-Plugins).

## Phone remote

**PHONE** (on the rack, beside PALETTE): switch it on and scan the QR code with your phone (same Wi-Fi). The phone gets for each of the tones A-D its cutoff, resonance, env depth, level and amp envelope, the effects (distortion, phaser, chorus, delay, reverb, balance), portamento, solo, level, ALL OFF and the patches (< >).
Nothing to install; *New link* makes old codes stop working. Windows may ask once about network access: allow it for
private networks.
**EDIT** on the phone makes it your own page: hide controls, add any other control of the plugin, move and rename them, pick knob / fader / list and make your own tabs (saved on this computer; **DEFAULT** brings the original back).

## Building

    cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build --config Release

JUCE 8 comes from GitHub (or `-DJN_JUCE_DIR=/path/to/JUCE`). The engine (`dsp/`) is plain C; its tests:

    cd tests && cc -O2 -o demo demo.c ../dsp/*.c -lm && ./demo

The factory patches are written in `tools/make_presets.py` (`python3 tools/make_presets.py > dsp/presets.c`); their levels evened out by `tests/demo --loud` (it writes `tools/loudness.txt`, which the generator reads).

## License

MPL-2.0. JEIN is an independent tribute, unofficial and not affiliated with Roland; JD-990 is a product of Roland, who have nothing to do with this plugin.
No samples of the original are used: every wave is made from its spectrum.
