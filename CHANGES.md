# JEIN – changes

The newest first. Pull requests put their notes under "## Unreleased", each point on one line (the notes go into the
Discord post as they are; `[minor]` / `[major]` on a line for a bigger version step, `<!-- no-announce -->` for no
post), and leave VERSION alone. After the merge into main the release is made by itself (auto-release.yml): it
raises the version, renames "## Unreleased" to it, builds the downloads into the release, and the website and the
Discord post follow.

## Unreleased

## 1.9
- The VCM menu does what it says again: OFF, 25 %, 50 % and 100 % changed the MPE slide instead. <!-- no-announce -->

## 1.8
- Turning a knob or automating it is smooth now: levels, effects and modulation amounts no longer move in small steps <!-- no-announce -->

## 1.7
- MPE: the slide (CC 74) no longer shuts the filter on controllers that start it at 0 (like the Osmose). New MPE SLIDE menu: UP ONLY (new default), AROUND KNOB (the old way, kept by older projects) or OFF, plus its depth. <!-- no-announce -->

## 1.6
- Windows: dragging the window's corner is smooth again. One picture is stretched, and drawn sharp the moment you stop. <!-- no-announce -->

## 1.5
- Windows: the open window needs less CPU while knobs move, by automation or MIDI. It looks the same as before. <!-- no-announce -->
- While you drag the window's corner the panel is only stretched, and drawn sharp again the moment you stop. <!-- no-announce -->

## 1.4
- The window opens smaller the first time: at most 70 % of the screen, so it fits inside a DAW's own frame; a size you have set yourself stays as it is <!-- no-announce -->

## 1.3
- MIDI Learn keeps the channel: the same CC on two channels can drive two controls (CH1 CC45 and CH2 CC45); CCs learned before still answer on every channel <!-- no-announce -->
- Fix: a knob turned with the mouse wheel just before the window closes no longer loses its automation in the DAW <!-- no-announce -->

## 1.2
- Fix: knobs and the mouse wheel send the DAW one clean automation move each (no stuck touch, no jagged curve); trackpad scrolling no longer races; the phone remote keeps the order of quick moves. <!-- no-announce -->

## 1.1
- New: the preset menu opens your patch folder (Explorer, Finder or file manager) and imports patchs: .jdn files or a .zip of them. <!-- no-announce -->

## 1.0
- Fix: the window opens again at once - the drawn panel stays ready while the plugin is loaded instead of being drawn anew every time <!-- no-announce -->

- New: a LO-FI switch on the palette (under ANALOG) - undersampling as on the old samplers: the voices run at 32, 22 or 11 kHz, each click one step, its mirror images and grit included
- EFX and PORTA ON switches sit a little lower: a send fader at its lowest position no longer runs into the switch's light and can be grabbed again

## 0.12
- Windows: no longer needs the Visual C++ runtime installed – fixes the plugin not showing up in some DAWs (e.g. Ableton Live on Windows 10). <!-- no-announce -->

## 0.11
- LO-FI RATE (COMMON > LO-FI): the voices run at 32, 22 or 11 kHz like an old sampler - grittier, and a lot less CPU
- USER WAVE READ: HOLD plays your own samples and cycles without smoothing (zero-order hold) for that crunchy old-sampler edge
- USER WAVE page (EDIT): LOOP per tone - FILE, OFF, FORWARD, PING-PONG or REVERSE - with LOOP START and LOOP END

## 0.10
- EFX and PORTA switches light up from inside instead of an LED above them, so a fader at its lowest position can be grabbed again.

## 0.9.17
- Sound: VCM key follow - each voice card now also has its own slight tuning scale, spot on at middle C and a few cents sharp or flat towards the ends of the keyboard, like the expo converters of real voice cards. <!-- no-announce -->

## 0.9.16
- Look: the Ko-fi cup has a rim now. <!-- no-announce -->
- New: a small Ko-fi button beside the ? (and "Support me on Ko-fi" in its menu). <!-- no-announce -->
- New: the Mac app has its own icon. <!-- no-announce -->
- Fix: built with JUCE 8.0.15 (window under Wine). <!-- no-announce -->

## 0.9.15
- New: TONE LINK, like the JD-08: Shift-click (or Cmd/Ctrl-click) more TONE SELECT buttons and one move edits all the lit tones, also from your DAW automation. A plain click edits one tone again. The tone switches stay per tone.

## 0.9.14
- Mac: the download is back (the previous version was released without it). <!-- no-announce -->

## 0.9.13
- Fix: a fast swipe on the phone remote could crash the DAW; a wrong key from one device no longer locks out your phone. <!-- no-announce -->
- Fix: program changes no longer click for a moment; MPE no longer switches itself on after a stuck note; MIDI Learn now writes clean automation; a project keeps its program by name. <!-- no-announce -->

## 0.9.12
- Fix: presets you moved or deleted (e.g. the Legacy folder) no longer come back on the next start or update. <!-- no-announce -->

## 0.9.11
- MIDI Learn in the plugin itself: right click on a control, "MIDI Learn", move a knob on your controller - works in every DAW (Ableton too) and the Standalone; "Forget MIDI" removes it; saved with the project <!-- no-announce -->

## 0.9.10
- SysEx import removed: this is an instrument of its own, not an emulator of the hardware. Programs you imported before stay with your own programs <!-- no-announce -->
- The IMPORT (SYSEX) key is now MPE (on/off, lit while on) <!-- no-announce -->

## 0.9.9
- HiDPI screens (Cubase on Windows at 150 % or 200 %): the window fits the screen, resize corner included <!-- no-announce -->

## 0.9.8
- Fixed: old hover-tip texts could stay on screen over the panel after the tip faded out (Windows, e.g. Studio One) until the window was resized. <!-- no-announce -->

## 0.9.7
- MPE now switches itself on as soon as an MPE controller plays (or sends its MPE message) - no setting needed. The MPE switch still forces it on. <!-- no-announce -->

## 0.9.6
- New: the manual is now inside the plugin. "?" → Manual opens it right on the panel, no internet needed (Esc or X closes it). The online manual with pictures is still one click away. <!-- no-announce -->

## 0.9.5
- Your own files (presets, settings) now live together in one main folder, Documents/swtdr34mz/<plugin>, instead of a folder per plugin directly in Documents. An existing folder moves in by itself on the first start. <!-- no-announce -->

## 0.9.4
- The power switch works now: off, the synth goes silent with a short fade, the rack goes dark and it stops using CPU; saved with the project <!-- no-announce -->

## 0.9.3
- Your own presets come back: sounds saved in another place (an older name of the plugin's folder, or Documents/AppData when one of them was blocked on a start) are gathered once into your presets, folders included; nothing is overwritten or deleted <!-- no-announce -->

## 0.9.2
- Mac: the standalone app no longer crashes when you press "Bluetooth MIDI" in the Audio/MIDI settings - macOS now asks once for Bluetooth access and Bluetooth MIDI devices work <!-- no-announce -->

## 0.9.1
- Your own presets can live in folders now: every subfolder of your preset folder (Bass, Pluck, Pads ...) shows up as its own category in the preset menu <!-- no-announce -->

## 0.9.0
- A fresh start: the factory is now the INIT PATCH plus three SIGNATURE sounds to learn from - Dawn Sweep (pad), Analog Brass (poly) and Fat Sub (bass). JEIN is an instrument to learn, not a preset dispenser
- Already had JEIN? Your own programs stay right where they are, and the old factory programs are kept for you in Programs/Legacy
- New players get a short welcome card on the first start: start from INIT, learn from the SIGNATURE sounds, share your best sound on Discord - the Preset of the Month ships in the next update

## 0.8.5
- Fix: knobs and caps are fully solid - nothing shows through them anymore.

## 0.8.4
- New: VCM (program menu > VCM): every voice gets its own small, fixed character - a few cents off, a filter a little brighter or darker, envelopes a shade quicker or slower, a touch louder or quieter - like a real instrument built from voice cards. OFF by default, so existing sounds stay as they are
- New: CLAP version in every download (Windows: put the .clap into C:\Program Files\Common Files\CLAP, Linux: ~/.clap; the Mac installer does it for you)
<!-- no-announce -->

## 0.8.3
- Playing the same key quickly again now always starts a new note, also with a USER WAVE sample (it used to go on from where the last one was, or stay silent until it had faded).

## 0.8.2
- MPE: switch it on in the patch menu (click the display) - each note its own pitch bend (48 semitones), pressure and slide (CC 74); saved with the project

## 0.8.1
- The display shows the name of a loaded USER WAVE on its tone instead of the built-in wave's.
- Loading a USER WAVE or a SysEx file opens the folder you loaded from last time (remembered across sessions).

## 0.8.0
- New: USER WAVE - each tone can play a wave of your own: USER WAVE under the WAVEFORM knob (or drop a WAV/AIFF on the panel). A short file (up to 4096 samples) is a single cycle, played at the key's pitch without aliasing; a longer one is a sample (C4 as recorded, looped where the file says, else once). Saved in your project and in a WRITE patch. (Thanks RobsonLuis for the idea!)

## 0.7.17
<!-- no-announce -->
- Mac installer: the VST3 now goes into /Library/Audio/Plug-Ins/VST3/SWTDR34MZ (same as P0RT4L); an older copy right in VST3 is removed, so the DAW does not list it twice.

## 0.7.16
- Tests: the click test also moves the drives and the distortion. <!-- no-announce -->

## 0.7.15
- Tests: a click test (wave, the effects in and out, a cutoff jump while a chord sounds) and a NaN test with every parameter at random run on every build. <!-- no-announce -->

## 0.7.14
- Type a value: Cmd-click (Ctrl-click on Windows/Linux) a knob or fader, type the number (units as shown: k, Hz, ms, s ...) or a switch's setting, Enter. Esc or a click elsewhere closes the box.

## 0.7.13
- Fix: chord changes written in the DAW keep every note - a note shared by both chords (its new start arriving before the old end) no longer drops out of the arpeggio or gets cut.

## 0.7.12
- Fix: no more hanging notes when you change the program while holding keys (e.g. to a program with the arpeggiator or unison on, or back). Letting go of the keys now always ends the notes.

## 0.7.11
- Tests: the amp envelope's longest release is checked on every build. <!-- no-announce -->

## 0.7.10
- Fix: your own patches stay selected. After WRITE (or loading one of yours) the panel no longer jumps back to the last factory patch, and a project or DAW preset now remembers which patch was open, yours included (Cubase). (Thanks for the reports on Discord!)

## 0.7.9
- Fixed a rare total dropout: the breath and attack noise could ring up at some settings and silence the plugin.
- No more crackle from the effects: turning DELAY, REVERB, CHORUS and the other effect knobs glides smoothly, switching an effect on or off fades it in 10 ms, and a switched-on effect no longer plays old leftovers.
- The delay's feedback saturates round instead of cutting hard - no crackle carried along on every repeat.
- Turning CUTOFF, RESONANCE, LEVEL or PAN from a controller glides smoothly (no zipper); a resonant filter sweep crackles less.
- A little more headroom: big chords no longer push the output into its limiter.

## 0.7.8
- No more click when you change WG WAVEFORM while you play: the tone fades over to the new wave in a few milliseconds.
- Gamelan, Can, Steel Drum, Bell, Glocken, Tine, Bowed Glass and the other loud waves no longer crackle: they overdrove the filter, now they play clean at the level of the other waves.

## 0.7.7
- The display is sharp at every window size and at 125 / 150 % Windows scaling: the letters no longer break up when the plugin window is small.

## 0.7.6
- The display now also shows what you turn on a MIDI controller (MIDI learn) or what host automation moves: name and value, just like turning a knob with the mouse.

## 0.7.5
- Fix: Phone remote times out on some Windows PCs. The QR code could carry the address of Windows' Mobile Hotspot instead of your Wi-Fi. The plugin now picks the Wi-Fi first, and a new Network button in the PHONE panel switches to the next address if your PC has several. (Thanks Mywpmusic for the report!)
- Fix: Fast swipes on the phone remote no longer make a knob jump back and forth on a busy Wi-Fi.

## 0.7.4
- The display is sharper: every dot the same size with the same gap, at any window size and on any screen - no more uneven or merged dots, the highlighted labels crisp again.

## 0.7.3
- Section zoom can now be switched off: "?" menu, "Section zoom" (on by default, one setting for all swtdr34mz plugins).

## 0.7.2
- Fix: the window opens at the size you left it at again. The screen check from the last update shrank it too eagerly; now it only steps in when the window really would not fit on your screen. (Thanks Mywpmusic for the report!)

## 0.7.1
- Fix: the window no longer opens larger than your screen. A fresh install (or a size kept from a bigger screen) now opens at most about 86 % of the screen wide and 78 % high, so the title bar and the resize corner stay in reach - e.g. in Cubase. (Thanks jptoojptoo for the report!)

## 0.7.0
<!-- no-announce -->
- New look: an amber display, the palette's sections in JEIN's own amber shades, and an IMPORT key for SysEx files instead of the card slot.

## 0.6.1
<!-- no-announce -->
- The Linux download is back (the build's plugin check now tries again after a rare crash of the test tool).

## 0.6.0
<!-- no-announce -->
- JD-NEIN is now called JEIN. Same synth, same sounds - your projects and patches load as before. When you update, delete the old JD-NEIN plugin file, otherwise it shows up twice.
- The panel's lines under the name are new: JA. NEIN. VIELLEICHT.

## 0.5.2
<!-- no-announce -->
- Some presets have new names (same sounds): Jein Brass, Neun Strings, Orgel Nein.

## 0.5.1
<!-- no-announce -->
Fix: the phone remote connects at once - a phone browser's spare connections no longer hold it up, so no more scanning the QR code twice. The PHONE panel now says that Windows and the phone each ask once about network access.

## 0.5.0
New: TOOLTIPS. Hold the mouse over any knob, fader or button: its name and one line on what it does (the same words as in the new manual). New: the ? button: it opens the manual, and switches the tooltips off and on again (for all swtdr34mz plugins at once).

## 0.4.1
- The LCD is sharp now at every window size: its dots are drawn at exactly your screen's pixels, so the print no longer looks blurry, above all on a 1080p screen.
- The LCD can be clicked: in PLAY a click on a tone picks it for editing, a second click switches it on or off; a click on DS, PH, SP, EH, CH, DL or RV switches that effect, on AB or CD the structure steps on (Shift: back), on OCT the octave; the patch's name still opens the patch list. In EDIT, COMMON and EFX a click on the title line turns the pages (left half back, right half on). Right-click any of them for MIDI learn.
- Larger print on the whole panel; long labels get a little narrower instead of running into each other.

## 0.4.0
New: import your JD-990 patches. Click the DATA CARD slot on the rack (or drop a .syx file on the panel) and pick a SysEx dump of your JD-990 - every patch in it (internal, card, the temporary patch and the performance parts) comes in as your own patch, the first one ready to play. They sit behind the factory patches, also in your DAW's program list, and are saved in Documents/JD-NEIN/Patches. Everything carries over 1:1 - tones, structures, envelopes, LFOs, control matrix, key and velocity ranges, EQ, effects; the JD's waves become JD-NEIN's closest ones, so a patch sounds close to the original, not identical. (Request from MywpmusicOP, thanks!)
- GROUP A SEQUENCE now lists its 24 orders the way the JD-990 does (a patch you saved with an unusual order may come back in a different one), and the EQ's mid frequency goes up to 6.3 and 8 kHz like the JD's.

## 0.3.0
New: PHONE REMOTE. Click PHONE on the rack (beside PALETTE), switch it on and scan the QR code with your phone (same Wi-Fi). The phone gets the four tones' filter, level and envelope, the effects, portamento, solo, ALL OFF and the patches - nothing to install. Windows may ask once about network access: allow it for private networks.
New: your own phone page: tap EDIT on the phone to choose what is on it - hide controls, add any other control of the plugin, move and rename them, pick knob, fader or list and make your own tabs. Saved on this computer; DEFAULT brings the original page back.

## 0.2.3
- New: PALETTE button on the rack (under PHONES). It hides the editor below the rack, so the window is just the rack, small enough to sit next to your DAW. Press it again to bring the editor back. JD-NEIN remembers the choice. (Request from Doug, thanks!)

## 0.2.2
<!-- no-announce -->
New: a Mac installer (.pkg). Double-click it and the VST3, the AU and the standalone app go into the right folders - no copying and no Terminal (xattr) step any more. The first time, macOS asks once: System Settings -> Privacy & Security -> Open Anyway. Under Customize you can leave parts out.
Based on the installer Adrian Dantas (github.com/adriandantas) built for HYDRATE - thank you!

## 0.2.1
- Larger print on the whole panel, easier to read (users found it too small).
- The window opens as large as fits the screen the first time; after that it keeps the size you left it at.
- Section zoom: click a section's name (WG, TVF, LFO 1 ...) to show it as large as the window allows; the X, ESC or a click beside it goes back.

## 0.2.0
- The sound rebuilt to the JD-990's owner's manual, to sound like the real one did in the nineties.
- 89 waves instead of 33, every one made from a recipe instead of a sample: choirs and string sections whose voices each breathe and drift on their own, violin and cello with the bow's scrape, brass with its blat, winds with breath under the tone, piano, tine and FM pianos, harpsichord, pipe organ, mallets, bells, steel drum, kalimba, gamelan and struck glass with their own decaying partials, pizzicato, harp, guitars and koto as real plucked strings, drifting analogue oscillators, noises and attacks.
- STRUCTURE as the JD's: TYPE 1–6 (apart, both filters in a row, the ring modulator before or after the filters).
- New per tone: FXM, SYNC SLAVE (with a sync master in SOLO), TONE DELAY modes (NORMAL, HOLD, K-OFF N, K-OFF D, PLAYMATE), velocity ranges (LOW / HIGH with a fade), velocity curves 1–7, HOLD CONTROL, sustain levels in every envelope, time velocity and time key follow, RND and ALT-L / ALT-R panning.
- Each LFO now has its own pitch, TVF and TVA depth; three new LFO waves (SIN, TRP, CHS – eight in all); the control matrix sends two sources (MOD, AFTER, EXP, BREATH, P.BEND, FOOT) to four destinations per tone.
- The TVF resonance bites and breaks up when pushed, as the JD's does with chords; the TVA's envelope runs in decibels like the original.
- COMMON: VOICE PRIORITY, portamento NORMAL / LEGATO and TIME / RATE, bend down to –48.
- Effects as the manual has them: 24 orders for group A, six for group B, a six-band SPECTRUM with width, the DELAY's three taps up to 3 s each with its level, REVERB time and HF damp per type, the BALANCE between the groups, two FX controls.
- MIDI: breath (CC 2) and foot (CC 4).
- 59 factory patches (were 42), the first twenty a showcase: slow resonant sweeps, pizzicato, string sections, crystal pads, phased pads, nasty resonance, a slow sync lead, bells over strings, angel choirs, analog brass, crystal tines and more; all evened out in level.
- Patches saved with 0.1.0 load, but sound different – the engine underneath is new.

## 0.1.0
- First version: a 24-voice linear synthesizer after the Roland JD-990, four tones per patch (A–D), each with its own key range, layered or split.
- WG: 33 waves – SAW, SQUARE, PULSE, TRIANGLE, SINE, SYN SAW, FAT SAW, FEEDBACK, three SPECTRUM waves, WIRE STR, SYN BASS, two ORGANs, E.PIANO, CLAV, BELL, METAL, GLASS, AAH and OOH (their formants stay put up and down the keyboard), BRASS, STRINGS, two DIGI waves, NOISE, PINK NOISE, BREATH and the one-shot attacks PICK, HAMMER, CHIFF. COARSE +-48, FINE, RANDOM PITCH, KEY FOLLOW, the pitch envelope.
- STRUCTURE for A&B and C&D: MIX, SYNC, RING, SYNC+RING, X-MOD.
- TVF: LPF, BPF, HPF with resonance, key follow, its envelope (T1 L1 T2 L2 T3 SUS T4 L4) with velocity and time key follow, an LFO; TVA with velocity, BIAS, PAN and PAN KEY FOLLOW, its envelope, an LFO; two LFOs per tone (TRI, SAW, SQU, S/H, RND; delay, fade in or out, offset, key trigger); two control slots per tone (mod wheel, aftertouch, expression, velocity).
- COMMON: POLY or SOLO (legato), portamento, bend ranges, aftertouch bend, ANALOG FEEL, a three-band EQ.
- EFX A: DISTORTION (seven types), PHASER, SPECTRUM (eight bands), ENHANCER in eight orders; EFX B: CHORUS, DELAY (three taps), REVERB (ROOM 1/2, HALL 1-4, GATE, REVERSE, FLYING 1/2).
- The panel: the JD-990's rack front – the backlit 240 x 64 dot LCD with PLAY, EDIT, COMMON, EFX and WRITE, TONE SELECT and TONE SW, PAGE, CURSOR, the VALUE dial – and a slider palette for everything a tone is made of.
- Drawn at the resolution the screen needs (up to three times, sharp on Retina and 4K, the sharper version made in the background): the charcoal powder coat lit pixel by pixel by a desk lamp over the top right (its light falls off across the panel, its reflection shows only where the coat is smoother, fingerprints show in it like oil), dust; moulded slider caps with a dished top, grip ridges, a front face and a worn painted line, lit by the same lamp.
- 42 factory patches: pads, keys, basses, leads, brass, bells, effects, a split and a velocity layer.
- VST3 for Windows, VST3 / AU / Standalone for the Mac, VST3 / LV2 / Standalone for Linux.
