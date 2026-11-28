# JD-NEIN – changes

The newest first. To release a new version: raise the number in VERSION and put its notes here under
"## <the new number>", each point on one line (the notes go into the Discord post as they are). After the merge into main the release is made by itself (auto-release.yml), the
downloads are built into it, and the website and the Discord post follow.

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
