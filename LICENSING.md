# LATTICE credits and licenses

LATTICE is licensed under [GNU GPL version 3 only](LICENSE). Its hardware support,
settings store, loader, installer and packaging are adapted from
[OXIDE v1.3](https://github.com/toonvank/fm1-oxide/tree/e744fe250908a81a7cde404ec12274fd83422746)
and, through that project, [fm1-dock at a974eb9](https://github.com/joakimeriksson/fm1-dock/tree/a974eb90c70e61f4ef827a57219da0c4282c984d).
The score and sound generator in `lattice/` synthesize all the audio, including the demos.

- `firmware/hal/`, `firmware/loader/`, startup, linker script, USB, recovery, graphics,
  C runtime and the toolchain, packaging and installation utilities: Copyright (C) 2026
  Leo Kuroshita (@kurogedelic), Hügelton Instruments ([Felucca](https://github.com/hugelton/Felucca)),
  with changes from [SLOOP](https://github.com/isod89/sloop-fm1) (isod89).
- `firmware/src/platform.c`: [Dinghy](https://github.com/zvenson/dinghy) by zvenson,
  integrating Felucca, SLOOP and sloopDX.
- FM-1 platform changes, panel and MIDI handling, compatible settings layout and update
  protections: Joakim Eriksson. The LCD initialization table comes from M-VAVE's `fm1_open`.
- Velocity sensing and tables: [Velo](https://github.com/charlesvestal/fm1-velocity)
  by Charles Vestal, via [CS-1](https://github.com/twochannels/CS-1) by twochannels.
- Power supply startup, core hold and debug support: Kerem Kilic (Ellic Studio,
  [Melodee](https://github.com/keremimo/melodee)), with portions by Leo Kuroshita
  and supply code via w0ts ([Optimist](https://github.com/w0ts/optimist)).
- Browser installer: `web/site/install/ports.js`, `fm1ota.js` and the package-checking
  excerpt of `fm1install.js` in `package.js` are from Joakim Eriksson's
  [fm1-dock installer at 2358f4f](https://github.com/joakimeriksson/fm1-dock/tree/2358f4f54eb515f7dc9096b0ee8c732c1b96ac8e/docs/install),
  GPL-3.0-only. The Web MIDI updater is based on Felucca, Copyright (C) 2026
  Leo Kuroshita (@kurogedelic), Hügelton Instruments. LATTICE reuses the approved
  connection and restricts writes to FM-1 loaders.

## Other material

- Terminus 8×16 (`ter-u16n`) in `firmware/gen/felucca_font.h`: Copyright (C) 2020
  Dimitar Toshkov Zhekov, [SIL Open Font License 1.1](assets/fonts/Terminus-LICENSE.txt).
- The build reads `uboot.boot`, `cfg_tool.bin` and `eq_cfg_hw.bin` from the external
  [JieLi AC79 SDK](https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK) and includes them in
  the firmware package. Copyright (c) 2024–2026 Zhuhai Jieli Technology Co., Ltd.,
  [Apache License 2.0](LICENSES/Apache-2.0.txt).
