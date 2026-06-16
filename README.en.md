<p align="center">
  <img src="fotos/IMG_0113.jpeg" alt="ENJAMBRE — boot screen" width="24%">
  <img src="fotos/IMG_0130.jpeg" alt="ENJAMBRE — gameplay" width="24%">
  <img src="fotos/IMG_0131.jpeg" alt="ENJAMBRE — GB + GBC link sync" width="24%">
  <img src="fotos/WhatsApp%20Image%202026-04-15%20at%2005.46.49.jpeg" alt="ENJAMBRE — emulator" width="24%">
</p>

# ENJAMBRE

*[Read this in Spanish / Leer en español →](README.md)*

An organic arpeggiator for the Game Boy with link cable sync.

Living creatures float inside a membrane. An invisible playhead sweeps
**column by column** from left to right, and whenever it crosses a
column with alive boids, each one fires a note based on its vertical
position and the active harmonic scale. **Horizontal distance** between
boids defines the rhythm: two far-apart boids leave silence in between;
two adjacent ones play nearly in unison.

Plug an Arduinoboy in **mGB mode** and the arpeggiator locks onto your
DAW's MIDI clock, displaying the measured BPM and any incoming notes
on the header. Plug another Game Boy running ENJAMBRE and they sync
automatically — even hot-reconnecting if you unplug and replug the
cable.

**by Renzo Rospigliosi — [@renzorospi](https://instagram.com/renzorospi)**

---

## 🎮 Try it online

No console needed — you can try ENJAMBRE right in your browser at:

**[enjambre.lirioblancolab.com](https://enjambre.lirioblancolab.com)**

Works with keyboard, gamepad and touch controls on mobile.

---

## Controls

| Button | Action |
|--------|--------|
| **D-pad** | Move cursor |
| **A** | Place boid (max 16) |
| **B** | Remove nearest boid |
| **START** | Cycle BPM (8 presets: 30–225) |
| **SELECT hold** | Harmonic panel (see below) |

### Harmonic Panel (hold SELECT)

While holding **SELECT**, the bottom row shows root, scale, noise state
and subdivision: `C3 PENTA M  N+ 1/8`.

| Combo | Action |
|-------|--------|
| **SELECT + ↑/↓** | Root ±1 semitone |
| **SELECT + ←/→** | Change scale |
| **SELECT + A** | Toggle noise channel |
| **SELECT + B** | Cycle subdivision (1/2 → 1/4 → 1/8 → 1/6 → 1/16) |
| **SELECT + START** | Force link-cable re-detection |

On release, changes are saved to SRAM.

### Scales

| Name | Pattern |
|------|---------|
| PENTA M | Major Pentatonic (C D E G A) |
| PENTA m | Minor Pentatonic (C Eb F G Bb) |
| MINOR H | Harmonic Minor (C D Eb F G Ab B) |
| DORICA | Dorian (C D Eb F G A Bb) |
| WHOLE T | Whole Tone (C D E F# G# A#) |
| CROMAT | Chromatic |
| MAJOR | Major / Ionian (C D E F G A B) |

### Subdivisions

| Value | MIDI ticks/col | Description |
|-------|----------------|-------------|
| 1/2   | 48 | Half notes — slow pulse |
| 1/4   | 24 | Quarter notes — 1 col = 1 beat |
| 1/8   | 12 | Eighth notes (default) |
| 1/6   | 8  | Eighth triplets |
| 1/16  | 6  | Sixteenth notes |

---

## Header / Sync Indicator

Top row (20 characters):

```
MST 120 1/8  N+ LNK
│   │   │    │  └── link state (LNK / CLK / MIDI note)
│   │   │    └───── noise channel (N+ / N-)
│   │   └────────── subdivision
│   └────────────── BPM (preset if MST, measured if SLV)
└────────────────── mode:  DET = detecting (2s at boot)
                           MST = master (emits clock)
                           SLV = slave  (receives clock)
```

Activity indicators:

| Label | Meaning |
|-------|---------|
| **LNK** | SLV locked, receiving clock |
| **CLK** | Blinks on each MIDI tick (0xF8) received |
| **C3, F#4, …** | Last MIDI note received (mGB / other GB) |

---

## Link Cable Sync

ENJAMBRE supports automatic sync via the link cable, compatible with
**Arduinoboy** in **mGB mode** and **GB-to-GB**.

### How it works

1. On boot, ENJAMBRE listens on the serial port for ~2 seconds → **DET**
2. If it detects MIDI clock (0xF8) or notes → locks as slave → **SLV**
3. If nothing arrives → becomes master → **MST**

Once in **MST**, every ~3 seconds (with random jitter) it opens a brief
listen window for *hot-reconnect*: if another device starts sending
clock, ENJAMBRE flips to SLV without needing a reboot. You can also
force re-detection manually with **SELECT + START**.

### Arduinoboy

Use Arduinoboy in **mode 5 (mGB)**: raw MIDI byte forwarding via the
link cable. ENJAMBRE reads the stream as standard MIDI (24 PPQN) and
displays any incoming notes on the activity indicator.

```
[DAW] → MIDI → [Arduinoboy mGB mode] → Link Cable → [Game Boy: ENJAMBRE]
```

### GB-to-GB

Connect two Game Boys with the link cable, both running ENJAMBRE:

1. Power on the first → no clock detected → becomes **MST**
2. Power on the second → detects clock → **SLV**

The master sends 6 MIDI clocks per column. The slave follows the
master's tempo. Both arpeggiators advance in sync but each plays its
own pattern of boids, with its own scale and noise state.

If you unplug and replug the cable, **they re-sync automatically**
thanks to the master's random listen-window. If they don't, force a
redetect with **SELECT + START** on either unit.

```
[GB MST: ENJAMBRE] ← Link Cable → [GB SLV: ENJAMBRE]
```

### Protocol

| Byte | Meaning |
|------|---------|
| 0xF8 | MIDI Timing Clock (24 PPQN) |
| 0xFA / 0xFB | MIDI Start / Continue |
| 0xFC | MIDI Stop |
| 0x90–0x9F | Note On (visual indicator) |
| 0x80–0x8F | Note Off |

MIDI ticks per column depend on the subdivision (see table above).

---

## Build

Requires [GBDK-2020](https://github.com/gbdk-2020/gbdk-2020).

```bash
make        # → enjambre.gb
make run    # open in SameBoy
make clean
```

## Specs

| | |
|-|-|
| ROM | 32 KB (1 bank) |
| Cart | MBC3 + RAM + BATTERY (0x13) |
| SRAM | 8 KB (state + scale + root + subdiv + noise) |
| Tiles | 11 custom bio-tiles (2bpp) |
| Audio | 4 channels (P1, P2, Wave, Noise) |
| Scales | 7 LUTs × 16 degrees |
| BPM | 30, 45, 60, 75, 90, 128, 180, 225 |
| Subdivisions | 1/2, 1/4, 1/8, 1/6, 1/16 |
| Sync | Raw MIDI 24 PPQN + running status over link cable |
| Boids | 16 max |

## Layout

```
enjambre/
├── main.c        Boot + loop + sync
├── enjambre.c    Arpeggiator + column playhead
├── sync.c/h      Link cable: ring buffer + MIDI parser + hot-reconnect
├── audio.c/h     Audio engine (4 channels)
├── gfx.c/h       Tiles + flash + fade
├── scales.h      7 scales (semitone LUTs)
├── assets.h      Bio-tiles (2bpp hex)
├── types.h       Persistent state
├── data.c        Defaults + tables (BPM, subdiv)
├── save.c/h      SRAM
└── Makefile
```

## License

Creative Commons **CC BY-SA 4.0** — free to use, remix and redistribute
with attribution and the same license.
