# LATTICE for the M-VAVE FM-1

[![Try in browser](docs/media/try.svg)](https://toonvank.github.io/fm1-lattice/)
[![Install on FM-1](docs/media/install.svg)](https://toonvank.github.io/fm1-lattice/install/)

**[Download v1.0 · lattice.fwsc](https://github.com/toonvank/fm1-lattice/releases/download/v1.0/lattice.fwsc)**
· [Release notes](https://github.com/toonvank/fm1-lattice/releases/tag/v1.0)
· [Controls](#play) · [Builds](https://github.com/toonvank/fm1-lattice/actions/workflows/firmware.yml)

> A machine counting to infinity.\
> Somewhere between the numbers,\
> a rhythm emerges.

**A standalone, generative microsound instrument.** Deep pulses in the centre,
tiny transmissions crossing the stereo field and a high, clear melody. The FM-1
generates the entire performance in real time. No sample banks or computer needed.

**[Listen to MATRIX · 2:00](https://raw.githubusercontent.com/toonvank/fm1-lattice/main/docs/media/matrix.mp3)**
· [Full SUITE · 10:04](https://raw.githubusercontent.com/toonvank/fm1-lattice/main/docs/media/suite.mp3)
· [Installation & recovery](#download-and-install)

[![LATTICE running MATRIX in fm1-live: a red playhead scans a binary score over a live waveform and six rhythm lanes](docs/media/matrix.png)](https://toonvank.github.io/fm1-lattice/)

## Try it first

Open the **[browser simulator](https://toonvank.github.io/fm1-lattice/)** and press **Start sound**.
No keyboard, GitHub account or MIDI permission needed. Drag the dials vertically,
play the keys with a mouse, touch or `A W S E D F T G Y H U J K`, and hold Shift
for GLO. SAVE keeps a patch in your browser. The simulator runs the C synthesizer
and panel compiled to WebAssembly, with no connection to your FM-1.

## Hear the parts

These are three 16-second passes through the **same opening bars**, soloing different
parts of the engine. The demos come from the firmware's C renderer, before the hardware
volume control, with a fade at the end of each file.

| Listen | What to listen for |
|---|---|
| [SUB](https://raw.githubusercontent.com/toonvank/fm1-lattice/main/docs/media/sub.mp3) | F1, about 43.65 Hz. A brief pitch dive on each attack and a quieter octave above the fundamental. Try headphones or speakers with bass extension. |
| [MICRO](https://raw.githubusercontent.com/toonvank/fm1-lattice/main/docs/media/micro.mp3) | Decaying impulses and short runs of stepped noise. The hits alternate sides. The ERROR lane repeats a slice and clocks the score bits into the sound. |
| [GLASS](https://raw.githubusercontent.com/toonvank/fm1-lattice/main/docs/media/glass.mp3) | The CARRIER melody against three slowly moving SPECTRUM tones, through crossed echoes and a four-line reverb. |

## Play

With factory settings, **MATRIX** starts playing in **FLOW** at 120 BPM. Play a
chord over it. Turn **KNOB 2** down until the bursts thin out and **KNOB 4** up
to hear the reflections. Press **LFO** when you find a bar you like. Hold **FX**
to fracture the upper voices while the low pulse keeps time.

| Control | Action |
|---|---|
| PLAY / GLO + PLAY | Pause or resume the step clock, letting sounds decay / restart at bar one |
| ARP | Switch between infinite FLOW and the 300-bar SUITE, starting from the beginning |
| HOME / HOME + ARP | Hold for help / silence all voices and reset the clock |
| PRESETS / GLO + PRESETS | Change scene, clearing pins and mutes / set root (MIDI 24–47) |
| ALGORITHM | Counter, Prime, Fibonacci, Rule 30, Euclid or Chaos |
| SELECT / GLO + SELECT | Tempo (45–200 BPM) / seed (0–9999) |
| KNOB 1–4 | Sub level, data density, brightness and space |
| GLO + KNOB 1–4 | Glass level, error amount, bass hits per bar and stereo width |
| ENV | Cycle keyboard sound: Carrier → Sub → Impulse → Packet |
| FX / LFO | Hold for live fragmentation / toggle repeating the current score bar |
| REC | Pin all six rhythm rows. Press again to free them. The notes still evolve. |
| SEQ | Enter or leave the step editor |
| SAVE | Store the patch, including seed, scene, tempo, mode, pins and mutes. Wait for PATCH SAVED. |

**Step editor.** Turn **PRESETS** to choose a lane. The first 16 keys toggle
steps; alternatively move the cursor with **SELECT** and press **EDIT**. The first
edit pins that row. **REC** pins or frees just the selected row. **SCL** mutes
or unmutes it. The composer still shapes dynamics and rests across movements.

**Connections.** The USB device is `FM-1 LATTICE`. Record stereo USB audio,
play notes via USB or the MIDI input jack, or map MIDI CC 20–23 to the four
main knobs. The keyboard also sends notes over USB. The clock is internal.

## Read the score

The top strip shows scene, generator and mode. Each of the 16 columns below
is a 32-bit word, displayed as two columns of 16 bits. The red cursor marks
the current sixteenth. Those bits shape the sound: where a click lands in
stereo, how long a packet lasts, or which octave answers the bass. Under
the waveform, the six thin rows show the active rhythmic parts. The bottom
line shows the movement, bar and seed.

Choose **BINARY** for sparse clicks, **PARTICLE** for cellular noise,
**VECTOR** for suspended harmonies, **MAINFRAME** for a heavier pulse,
**OVERFLOW** for digital fractures or **VACUUM** for long empty spaces.
**INFINITY** rotates through all six generators every eight bars.
**MATRIX** uses three prime-length cycles of 17, 23 and 31 steps against the
16-step grid. Save a seed and restart to play the same score again.

**FLOW** changes movement every eight bars and keeps going. **SUITE** plays a
finite composition. At 120 BPM the movements start at:

| Time | Movement | Time | Movement | Time | Movement |
|---|---|---|---|---|---|
| 0:00 | Initialize | 3:30 | Structure | 7:30 | Void |
| 0:30 | Clock | 5:00 | Density | 8:00 | Return |
| 2:00 | Transmit | 6:30 | Overflow | 9:30 | Terminate |

At 10:00 the clock stops. The recording includes four seconds of room decay.
Changing tempo, pausing or holding a bar changes the duration. Press **PLAY**
after END to start again.

## Download and install

This is **experimental standalone firmware**. It has been tested on the host
and in [fm1-emu](https://github.com/joakimeriksson/fm1-emu), not yet on a physical
FM-1. It installs in place of the current firmware, including OXIDE.

1. Back up your instrument. Connect one charged FM-1 with a USB data cable.
2. Open **[Install on FM-1](https://toonvank.github.io/fm1-lattice/install/)** in desktop
   Chrome or Edge. Click **Connect FM-1** and allow MIDI with SysEx. The installer checks
   the published release file and identifies your instrument before offering to write.
3. Check the detected model, click **Install LATTICE v1.0** and keep the tab open
   and instrument powered and connected until it restarts.

**Command line:** download [lattice.fwsc and SHA256SUMS](https://github.com/toonvank/fm1-lattice/releases/tag/v1.0).
Verify with `sha256sum -c SHA256SUMS` on Linux. From this source tree, with `mido`
and `python-rtmidi` installed, run `python3 tools/fm1_install.py /path/to/lattice.fwsc`.

The normal package and USB handshake identify as **`FM-1_5288423`**. For
recovery hold **OCT−** while powering on until **LATTICE USB RESCUE** appears.
Use the same installer. Rescue reports `FM-1_000` and leaves audio off.

## Build and test

The repository includes the platform, loader and packaging tools. For the
native Linux x86-64 build use Python 3.9+, GCC and the JieLi toolchain:

```sh
sh tools/get_toolchain.sh
git clone --depth 1 --branch AC79NN_SDK_V1.2.1_2023-12-13 \
  https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK.git "$HOME/fw-AC79_AIoT_SDK"
./build_chip.sh
./tests/run.sh
```

Set `JIELI_TOOLCHAIN` or `AC79_SDK` for existing installations.
The output is `out/lattice.fwsc`. The [workflow](.github/workflows/firmware.yml)
uses the Firmware Hub shared builder for `main`, pull requests, manual runs
and `v*` tags. Tests block a failed build; tags publish a release.

The host tests exercise all six generators, eight scenes, individual layers,
seed replay, held bars, keyboard handling, output bounds, full suite timing
and package integrity. To render just the music on a computer you only need
a C compiler, Bash and FFmpeg with libmp3lame:

```sh
./tests/audio.sh                         # five MP3 files in out/
out/render 5 30 | ffplay -f s16le -ar 44100 -ch_layout stereo -i -
```

For emulator checks install Pillow and run
`FM1_LIVE=/path/to/fm1-live python3 tests/emulator.py`. This exercises live
keys, editing, effects, USB audio, recovery and a preset save across a reboot.
Screenshots are written to `out/emu/`.

**Browser build:** with Clang, LLD, GCC, Python 3 and Node 24, run `python3 web/build.py`,
`node tests/browser.mjs` and `python3 -m http.server 8000 --directory out/site`.
Open `http://localhost:8000/`. The [Pages workflow](.github/workflows/pages.yml) compares
the WebAssembly output with native audio and exercises a simulated two-stage MIDI update.
The installer serves only the release pinned in `web/site/release.json`.

GPL-3.0-only. See [credits and licenses](LICENSING.md) for the platform,
toolchain inputs and font.
