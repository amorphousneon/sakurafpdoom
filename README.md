<div align="center">

# 🌸 SakuraFPDoom

**Heavily fixed and revamped fork of upstream [fpdoom](https://github.com/ilyakurdyukov/fpdoom).**

**Bare-metal game ports, emulators & a custom launcher for Spreadtrum/Unisoc feature phones**

![Platform](https://img.shields.io/badge/chipsets-SC6530%20%7C%20SC6531%20%7C%20SC6531E%20%7C%20UMS9117-ff69b4?style=flat-square)
![Display](https://img.shields.io/badge/tuned%20for-128%C3%97160%20RGB565-9b1b5a?style=flat-square)
![License](https://img.shields.io/badge/license-GPLv3-ff1493?style=flat-square)
![Releases](https://img.shields.io/badge/releases-SakuraFPDoom-cc3388?style=flat-square&logo=github)

[Ports](#-included-ports--emulators) •
[SD Card Install](#-installation-on-sd-card) •
[fpmenu](#-fpmenu-launcher) •
[Build](#-build) •
[Controls](#-game-controls) •
[Tested Models](#-list-of-tested-models)

</div>
<p align="center">
<img width="192" alt="SakuraFPDoom fpmenu launcher" src="https://github.com/user-attachments/assets/49d8d57e-7d10-4fde-bbc4-22b4dcf06d0b" />
<img width="300" alt="Doom running on SC6531E" src="https://github.com/user-attachments/assets/17dfe632-4f33-4ca7-a444-254e8917513a" />
</p>

---

**SakuraFPDoom** builds on upstream [fpdoom](https://github.com/ilyakurdyukov/fpdoom) with a revamped, sakura-themed **`fpmenu`** SD-card launcher, a shared **in-game `* + #` diagnostic overlay** with clean **24-bit BMP screenshot capture** and **5-second Decline-hold exit** (including **SRAM auto-save hooks** for NES and SNES), plus FAT, SD-card, and toolchain reliability improvements.

> [!CAUTION]
> **THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND. USE AT YOUR OWN RISK!**

---

## 🎮 Included Ports & Emulators

| Directory | Runner(s) | Description |
| --- | --- | --- |
| [`fpdoom`](fpdoom) | `fpdoom.bin` | Classic Doom and shared platform/runtime library |
| [`fpmenu`](fpmenu) | `fpmain.bin` / `fpmenu.bin` | Custom SD-card launcher with compact 6×11 font |
| [`fpbuild`](fpbuild) | `fpduke3d.bin`, `fpsw.bin`, `fpblood.bin` | Duke Nukem 3D, Shadow Warrior, and Blood |
| [`chocolate-doom`](chocolate-doom) | `chocolate-doom.bin`, `chocolate-heretic.bin`, `chocolate-hexen.bin` | Chocolate Doom, Heretic, and Hexen |
| [`wolf3d`](wolf3d) | `wolf3d.bin`, `wolf3d_sw.bin` | Wolfenstein 3D (full & shareware builds) |
| [`infones`](infones) | `infones.bin` | NES emulator with SRAM save support |
| [`snes9x`](snes9x) | `snes9x.bin`, `snes9x_16bit.bin` | SNES emulator (8-bit & 16-bit) with SRAM save support |
| [`gnuboy`](gnuboy) | `gnuboy.bin` | Game Boy / Game Boy Color emulator |
| [`retris`](retris) | `retris.bin` | Lightweight Tetris clone |

---

## 💾 Installation on SD Card

Follow the bootloader setup guide for your chipset:
- **SC6530 / SC6531 / SC6531E:** [sdboot/README.md](sdboot/README.md)
- **UMS9117 (4G):** [sdboot_t117/README.md](sdboot_t117/README.md)

Copy `fpmain.bin`, the runner `.bin` files you want, and your `config.txt` into `/fpbin/` on your FAT32 SD card. For SC6531 `sdboot1`, build `fpmain.bin` with `LIBC_SDIO=3`:

```bash
make -f release.make TOOLCHAIN=arm-none-eabi release/sdcard/fpbin/fpmain.bin
```

> [!TIP]
> Prebuilt binaries and releases are published on [GitHub Releases](https://github.com/amorphousneon/sakurafpdoom/releases).

---

## 🌸 `fpmenu` Launcher

Designed from the ground up for small portrait displays (tuned for **`128×160` RGB565**) while staying **100% compatible with vanilla `config.txt` syntax**.

- **Compact 6×11 font (`font6x11.h`):** Stroke-preserving font derived from IBM VGA 8×16—keeps horizontal crossbars, descenders (`g`, `j`, `p`, `q`, `y`), and distinct letter shapes (`I`/`l`, `M`/`N`, `T`) crisp on narrow screens.
- **Automatic sections & colored dividers:** No-command header lines such as `|=== Ports ===|` or `|////GameBoy\\\\|` act as section markers and are skipped by D-pad navigation. Category-colored 1 px break lines separate **Native**, **GameBoy**, **SNES**, and **NES** entries (inferred automatically from binary names even when header lines are omitted).
- **Icons, scrollbar & marquee:** Renders optional tiny 24-bit BMP icons from `/fpbin/icons/` (with category-tinted dots as fallback), a proportional right-edge scrollbar, and a ping-pong marquee for long selected titles. Unselected overflowing titles clip cleanly with `..`.
- **Dirty rendering:** Flushes the LCD only when input, marquee scrolling, or overlay state changes—zero idle flushes on static screens.
- **Safe launching:** Validates binary size and starting cluster before loading, and resets auto-repeat state after failed launches.

### `config.txt` Directives

All standard `config.txt` syntax is supported: first-line launch flags, `#` comments, `$var` / `$@` / `$@0` expansion, `$_colors`, and `|Name| cmd ...` entries (with or without a trailing newline).

| Directive | Default | Description |
| --- | --- | --- |
| `$_title` | *(blank)* | Top-left header label. Leaving it empty **hides the entire header bar** to free extra vertical space for the game list. |
| `$_footer` | *(blank)* | Bottom-right footer label (clipped cleanly before `<N> games` on narrow screens). The footer bar always remains visible. |
| `$_colors` | sakura theme | Custom colors (`0xRRGGBB`): `bg text sel_bg sel_text`. |

```text
--bright 50 --charge 2
$_title = fpdoom
$_footer = My Phone
```

---

## 🛠️ In-Game `* + #` Overlay, Screenshots & Quick Exit

Both `fpmenu` and every SC6531 game runner include a shared, zero-idle-overhead diagnostic overlay (`fpdoom/sys_overlay.h`). It saves and restores the clean bottom `26 px` strip on every refresh so partial-redraw engines never accumulate ghost pixels.

| Action | Trigger | Behavior |
| --- | --- | --- |
| **Toggle overlay** | `*` then `#` *(or together)* | Opens/closes the bottom `26 px` bar showing last key code + state, live FPS, frame counter, and resolution. Reads raw unrotated key indices so `--rotate` and `--keymap` never break the combo. |
| **Take screenshot** | `0` *(overlay open)* | Saves the **clean** framebuffer (no overlay pixels) as an uncompressed 24-bit BMP to strict 8.3 `/fpbin/shots/SHOT0000.BMP` (falling back to `/fpbin/SHOT0000.BMP`). Flashes `BMP OK` or `BMP E<n>` for 2 seconds. |
| **Exit to menu** | Hold **Decline / End** for **5 s** *(overlay open)* | Shows an `EXIT HOLD` countdown, waits for any in-flight LCD refresh to complete, runs registered exit hooks (auto-saving SRAM in **`infones`** and **`snes9x`**), and exits cleanly. |

- Swallowed `#` and `0` key-downs also swallow their matching key-ups so games never receive unbalanced release events.
- `retris` refreshes automatically while idle or paused whenever the overlay is active (and flushes one final clean frame on close).
- SC6531E builds enforce a consistent 32-bit `time_t` (`-D_USE_LONG_TIME_T`) across C and C++ units, support SDSC v2.0 byte-addressed cards alongside SDHC/SDXC, and flush dirty buffers on in-place file closes.

---

## 🔨 Build

1. **`libc_server`** — Build with your host compiler (same options as [spd_dump](https://github.com/ilyakurdyukov/spreadtrum_flash)).
2. **`pack_reloc`** — Build with your host compiler to extract and compress relocations from ELF binaries.
3. **Upstream game sources** — Download [Doom](https://github.com/id-Software/DOOM) (`linuxdoom-1.10` → `doom_src`) and apply `patch -d doom_src -p1 -i ../doom.patch`, or let `release.make` fetch and patch all sources automatically.
4. **Cross-compile for SC6531 / SC6531E** — Uses `arm-none-eabi-gcc` / `arm-none-eabi-g++` (or Android NDK toolchain as in [custom_fdl](https://github.com/ilyakurdyukov/spreadtrum_flash/custom_fdl)). `build_sc6531.make` passes `-D_USE_LONG_TIME_T` globally so C and C++ units agree on `sizeof(time_t) == 4` under modern GCC/newlib toolchains.

Build the SD-card launcher and all 14 SC6531 game runners into `release/sdcard/fpbin/`:

```bash
make -f release.make TOOLCHAIN=arm-none-eabi \
  release/sdcard/fpbin/fpmain.bin \
  release/sdcard/fpbin/fpdoom.bin \
  release/sdcard/fpbin/fpduke3d.bin \
  release/sdcard/fpbin/fpsw.bin \
  release/sdcard/fpbin/fpblood.bin \
  release/sdcard/fpbin/infones.bin \
  release/sdcard/fpbin/wolf3d.bin \
  release/sdcard/fpbin/wolf3d_sw.bin \
  release/sdcard/fpbin/snes9x.bin \
  release/sdcard/fpbin/snes9x_16bit.bin \
  release/sdcard/fpbin/chocolate-doom.bin \
  release/sdcard/fpbin/chocolate-heretic.bin \
  release/sdcard/fpbin/chocolate-hexen.bin \
  release/sdcard/fpbin/gnuboy.bin \
  release/sdcard/fpbin/retris.bin
```

---

## 🔌 How to Run FPDoom (USB / `spd_dump`)

> [!NOTE]
> For 4G UMS9117 feature phones, see the dedicated instructions in [ums9117/README.md](ums9117/README.md).

1. Set up `spd_dump` for your feature phone.
2. Create a `workdir` folder and place your Doom WAD inside (e.g. shareware [doom1.wad](http://distro.ibiblio.org/pub/linux/distributions/slitaz/sources/packages/d/doom1.wad)).
3. Run:

```bash
./spd_dump fdl nor_fdl1.bin 0x40004000 fdl fpdoom.bin ram
cd workdir && ../libc_server -- --bright 50 --rotate 3 doom
```

| Flag | Description |
| --- | --- |
| `--bright X` | Screen brightness (`0..100`). |
| `--rotate S[,K]` | Screen / keypad rotation in 90° steps (`-1` or `3` = −90°, `1` = +90°). Most feature phone LCDs (except GC9308) are physically vertical; horizontal screens usually need distinct `S` and `K` values. |
| `--charger 2` | Keeps SC6531 running on USB power after loading so the battery can be removed. |
| *(extra args)* | Passed straight through to Doom, e.g. `doom -timedemo demo1`. |

---

## ❓ Troubleshooting

| Message / Error | Cause & Fix |
| --- | --- |
| `!!! unknown LCD` | LCD controller isn't in the auto-detection table yet; adding support requires a firmware dump. |
| `!!! keymap not found` | Firmware scanner couldn't find the keymap. Replays still work, or pass a keymap via `--keymap`. |
| `Error: W_InitFiles: no files found` | No `.wad` files found. On Linux/case-sensitive setups, use lowercase filenames. |
| `BMP E2` | Out of memory allocating the single-row RGB conversion buffer. |
| `BMP E3` | `fopen()` failed—verify FAT write support (`LIBC_SDIO=3`) and free space on the SD card. |
| `BMP E4` / `BMP E5` | Error writing BMP data or closing the file handle. |
| `BMP E6` | No free `SHOT0000.BMP`–`SHOT9999.BMP` slot within the search window. |

---

## 🎮 Game Controls

| Key(s) | Action |
| --- | --- |
| Left Soft Key | Use |
| Right Soft Key | Open / close menu |
| Direction Pad | Movement |
| D-pad Center | Fire |
| Dial Key | Run on / off |
| `2`, `4`, `5`, `6` | Up / left / down / right |
| `1`, `3` | Strafe left / right |
| `7`, `9` | Previous / next weapon |
| Power + Center | Use |
| Power + Up | Run on / off |
| Power + Down | Open / close menu |
| Power + L / R | Previous / next weapon |
| Power + LSoft / RSoft | Zoom in / out |
| Power + Dial | Automap |
| Power + `0` | Gamma (`0..4`) |
| Power + `1,2,3` / `4,5,6` | `I, D, Q` / `K, F, A` |

- D-pad and keys `1–9` rotate with `--rotate` (together with the screen or independently).
- On phones without a D-pad Center key (e.g. Nobby 170B), Up/Down fire.
- Remap controls in [keytrn.c](fpdoom/keytrn.c).
- `Power + …` combos exist for 6-key kids cameras. Avoid holding Power for ~7 seconds so the device doesn't shut off.

---

## 📱 List of Tested Models

<details>
<summary><b>Click to expand all 109 tested devices & model-specific quirks</b></summary>

<br>

|  # | Name                    |   Chip   |       LCD         | Boot Key   |
|----|-------------------------|----------|-------------------|------------|
|  1 | itel i2163              | SC6531E  | 128x160 GC9306    | LEFTSOFT   |
|  2 | Digma Linx B241         | SC6531E  | 240x320 ST7789    | center     |
|  3 | F+ Ezzy 4               | SC6531E  | 128x160 GC9106    | 1          |
|  4 | Joy's S21               | SC6531   | 128x160 GC9108    | 0          |
|  5 | Vertex M115             | SC6531   | 128x128 ST7735S   | up         |
|  6 | Vertex С323             | SC6531   | 128x160 GC9106    | 0          |
|  7 | Nobby 170B              | SC6531E  | 128x160 GC9106    | #          |
|  8 | Smart Watch DZ09        | SC6531   | 240x240 GC9307    | none       |
|  9 | Nokia 105 (TA-1174)     | SC6531E  | 128x160 ST7735    | 7          |
| 10 | BQ 3586 Tank Max        | SC6531E  | 320x480 R61529    | #          |
| 11 | Samsung B310E           | SC6530C  | 128x160 ST7735    | center     |
| 12 | Fontel FP200            | SC6531   | 128x160 GC9106    | left soft  |
| 13 | Vertex D514             | SC6531E  | 240x320 ???       | center     |
| 14 | Fly TS114               | SC6531E  | 240x320 GC9306    | right soft |
| 15 | Energizer E12           | SC6531E  | 128x160 GC9106    | 1          |
| 16 | Itel it5626             | SC6531   | 240x320 GC9307    | left soft  |
| 17 | Sunwind C2401           | SC6531E  | 240x320 ST7789    | *          |
| 18 | DEXP SD2810             | SC6531E  | 240x320 NV3029G   | 2          |
| 19 | Nokia 6310 (TA-1400)    | SC6531E  | 240x320 ???       | right soft |
| 20 | YX Q5 Kids Camera       | SC6531   | 128x160 NV3023    | shutter    |
| 21 | Nomi i184               | SC6531   | 128x160 GC9102    | *          |
| 22 | Sigma IO67              | SC6531   | 240x320 GC9305    | dial       |
| 23 | Samsung GT-E1272        | SC6531E  | 128x160 ST7735P   | 2          |
| 24 | Samsung GT-E1272        | SC6530   | 128x160 ST7735    | center     |
| 25 | F+ F197                 | SC6531E  | 128x160 NV3023    | 1          |
| 26 | Alcatel 2003D           | SC6531E  | 240x320 ST7789    | dial       |
| 27 | Alcatel 2019G           | SC6531E  | 320x240 GC9308    | dial       |
| 28 | Texet TM-122            | SC6531   | 128x160 GC9106    | 0          |
| 29 | Texet TM-130            | SC6531   | 128x160 GC9106    | 0          |
| 30 | Olmio E29               | SC6531E  | 240x320 GC9300    | left soft  |
| 31 | Texet TM-B307           | SC6531E  | 240x320 ST7789    | 2          |
| 32 | Olmio E35               | SC6531E  | 320x480 ILI9481   | 0          |
| 33 | Texet TM-D324           | SC6531E  | 320x480 NT35310   | 0          |
| 34 | Texet TM-302            | SC6531   | 240x320 ST7789    | 0          |
| 35 | Strike A13              | SC6531   | 128x160 GC9106    | left soft  |
| 36 | Olmio A25               | SC6531E  | 240x320 ILI9328   | dial       |
| 37 | Tokky FP50              | SC6531   | 128x160 GC9106    | *          |
| 38 | Texet TM-D328           | SC6531E  | 240x320 GC9306    | right      |
| 39 | Texet TM-321            | SC6531E  | 240x400 SPFD5420A | 1          |
| 40 | Texet TM-308            | SC6531E  | 240x320 S6D04H0A  | 0          |
| 41 | Texet TM-B316           | SC6531E  | 128x160 ST7735P   | 9          |
| 42 | Texet TM-B323           | SC6531E  | 176x220 ILI9225G  | 9          |
| 43 | Texet TM-B213           | SC6531E  | 240x320 GC9300    | left soft  |
| 44 | Olmio A15               | SC6531E  | 128x160 ST7735S   | left soft  |
| 45 | Texet TM-B208           | SC6531E  | 128x160 GC9106    | left soft  |
| 46 | Olmio X04               | SC6531   | 240x320 ILI9341   | 0          |
| 47 | Tokky FP10              | SC6531   | 128x64  ST7567A   | up         |
| 48 | Fontel FP100            | SC6531   | 128x64  ST7567A   | all d-pad  |
| 49 | Joy's S16               | SC6530C  |  96x68  HX1230    | up         |
| 50 | Joy's S19               | SC6531   | 128x64  ST7565R   | 3          |
| 51 | Vertex M114             | SC6530C  |  96x68  HX1230    | up         |
| 52 | LONG-CZ J9              | SC6531E  |  64x48  SSD1306   | right soft |
| 53 | Digma Linx A106         | SC6530C  |  96x68  HX1230    | up         |
| 54 | Prestigio Wize J1       | SC6531E  | 128x160 GC9106    | 9          |
| 55 | Texet TM-B322           | SC6531   | 128x64  ST7567A   | 0          |
| 56 | Itel it5615             | SC6531   | 240x320 ST7789    | left soft  |
| 57 | Jinga Simple F200n      | SC6531   | 128x160 GC9102    | left soft  |
| 58 | Jinga Simple F170       | SC6531   | 128x160 GC9102    | right soft |
| 59 | Nokia 105 (TA-1203)     | SC6531E  | 128x160 ST7735    | 7          |
| 60 | Nokia 110 (TA-1192)     | SC6531E  | 128x160 ST7735    | right soft |
| 61 | Bjorn P220              | SC6531   | 128x160 NV3021    | left soft  |
| 62 | Cavion Base 1.7         | SC6531   | 128x160 NV3021    | left soft  |
| 63 | Nokia 105 (TA-1575)     | SC6531E  | 128x160 ST7735    | *          |
| 64 | Texet TM-408            | SC6531E  | 240x320 GC9307    | #          |
| 65 | CHAKEYAKE T190          | UMS9117  | 128x160 GC9106    | *          |
| 66 | Inoi 140 4G             | UMS9117  | 128x160 ST7735S   | *          |
| 67 | BQ 1800L One            | UMS9117  | 128x160 GC9106    | 4          |
| 68 | IPRO K6                 | UMS9117  | 240x320 GC9306    | *          |
| 69 | Inoi 284 Flip           | UMS9117  | 240x320 GC9306    | 2          |
| 70 | i-TOP P100              | UMS9117  | 240x320 GC9307    | dial       |
| 71 | Nokia 110 4G (TA-1543)  | UMS9117  | 128x160 ST7735P3  | *          |
| 72 | Nokia 106 4G (TA-1553)  | UMS9117  | 128x160 ST7735P3  | *          |
| 73 | Nokia 3210 4G (TA-1618) | UMS9117  | 240x320 ST7789P3  | *          |
| 74 | Philips Xenium E6500    | UMS9117  | 240x320 NV3030B   | 2          |
| 75 | Itel it2160             | SC6531E  | 128x160 ST7735S   | left soft  |
| 76 | Alcatel 2040D           | SC6531   | 240x320 ILI9341   | dial       |
| 77 | Alcatel 2051X/2051D     | SC6531   | 240x320 GC9305    | dial       |
| 78 | HMD 2660 Flip (TA-1711) | UMS9117  | 240x320 GC9307    | *          |
| 79 | IPRO A1 Mini            | SC6531E  | 128x160 GC9106    | 2          |
| 80 | Samsung GT-E1200R       | SC6530C  | 128x128 ST7735    | center     |
| 81 | Nokia 215 4G (TA-1278)  | UMS9117  | 240x320 GC9305    | left soft  |
| 82 | HMD 130 Music           | SC6531E  | 240x320 GC9307    | *          |
| 83 | Texet TM-D109           | SC6531   | 128x160 ST7735    | dial       |
| 84 | Jinga Simple F150       | SC6531   | 128x160 ST7735    | 9          |
| 85 | Fly FF177               | SC6531   | 128x160 ST7735    | 0          |
| 86 | Explay Simple           | SC6531   | 240x320 ILI9341   | center     |
| 87 | BQM 2201 Rio            | SC6531   | 176x220 ILI9225G  | left soft  |
| 88 | Itel it2161R            | SC6531E  | 128x160 GC9104    | left soft  |
| 89 | BQM 2400 Taipei         | SC6531   | 240x320 NV3029E   | center     |
| 90 | HMD 150 Music           | SC6531E  | 240x320 GC9307    | *          |
| 91 | Itel it2163A            | SC6531E  | 128x160 GC9106    | left soft  |
| 92 | Lexand LPH1 Mini        | SC6531   | 128x128 GC9101    | left soft  |
| 93 | BQM 1406 Vitre          | SC6531   | 128x128 ST7735S   | left soft  |
| 94 | BQ 2405 Dream           | SC6531   | 240x320 ST7789    | left soft  |
| 95 | Texet TM-404            | SC6531E  | 240x320 GC9300    | left soft  |
| 96 | Texet TM-422            | SC6531   | 240x320 ST7789    | 0          |
| 97 | DEXP A281               | SC6531E  | 240x320 GC9300    | dial       |
| 98 | Fly FF180               | SC6531E  | 128x160 GC9106    | #          |
| 99 | Fontel SP230            | SC6531E  | 320x240 ILI9342   | 9          |
| 100 | BQ 3590 Step XXL+      | SC6531E  | 240x320 ILI9340X  | dial       |
| 101 | Alcatel 2053D          | SC6531E  | 240x320 ???       | *          |
| 101 | Philips Xenium E2101   | SC6531E  | 128x160 ST7735P3  | left soft  |
| 102 | meanIT F3 MAX          | SC6531E  | 128x160 GC9106    | 2          |
| 103 | Inoi 240 Modern 4G     | UMS9117  | 128x160 NV3023    | *          |
| 104 | Inoi 244 Modern 4G     | UMS9117  | 240x320 NV3030    | *          |
| 105 | meanIT Veteran         | SC6531E  | 128x160 GC9106    | 2          |
| 106 | MKTEL M2023            | SC6531E  | 128x160 ST7735    | left soft  |
| 107 | MaxCom MM445           | UMS9117  | 240x320 GC9307    | #          |
| 108 | Micromax X705          | SC6531   | 240x320 GC9304    | center     |
| 109 | F+ F256                | SC6531E  | 240x320 GC9306    | *          |

#### Model-Specific Notes

- **Nokia phones (SC6531):** add `end_data 0` command for `spd_dump`, before `fdl` commands
- **Nokia phones (UMS9117):** add `t117_exec_dist 0x314d` command for `spd_dump`, before `fdl` commands
- **Vertex M115, BQM 1406 Vitre:** use `--lcd 0x807c89f0`
- **Nobby 170B:** use `--mac 0xa8` without `--rotate`
- **Smart Watch DZ09:** use `--spi 0 --lcd 0x80009307`, no controls (replays only), no boot key (use boot cable)
- **BQ 3586 Tank Max:** use `--bl_gpio 19` for backlight to work properly
- **YX Q5 Kids Camera:** use `--mac 0xa8` without `--rotate`
- **Alcatel 2019G:** dial key is mapped to left soft key
- **Texet TM-122, Texet TM-130, BQ 1800L One:** use `--lcd 0x80009106` to fix LCD refresh artifacts
- **Texet TM-B307:** use `--gpio_init` to prevent the flashlight from turning on
- **Texet TM-B316:** use `--lcd 0x8083760f --rotate 1,0`
- **Texet TM-B323, Texet TM-B208, CHAKEYAKE T190:** use `--rotate 3,0 --keyflags 1`
- **Texet TM-B323:** very rare resolution, limited support
- **Tokky FP10, Fontel FP100:** use `--lcd 0x7567`
- **Joy's S16, Vertex M114, Digma Linx A106:** use `--lcd 0x1230`
- **Joy's S19:** use `--lcd 0x7565`
- **LONG-CZ J9:** use `--lcd 0x1306`
- **Prestigio Wize J1:** use `--lcd 0x80009106`, `0` and `#` keys not present in the keymap and implemented differently
- **Texet TM-B322:** use `--lcd 0x7567`, dial key is mapped to left soft key
- **Jinga Simple F170:** use `--mac 0xd8`
- **Fontel FP200:** the same model name is reused for a phone on RDA hardware (type-C connector, USB ID `1e04:0920`). The supported SC6531 device uses micro-USB.
- **Inoi 284 Flip:** use `--rotate 1,3 --gpio_data -0x28,0x6d,0x67,-0x68` (front screen) or `--gpio_data 0x28,-0x6d,-0x67,0x68` (back screen)
- **i-TOP P100:** use `--bl_extra rgb=0x20`
- **Nokia 110 4G (TA-1543), Nokia 106 4G (TA-1553):** use `--bl_extra rgb=0xe`
- **Nokia 3210 4G (TA-1618):** use `--spi_mode 1 --bl_extra rgbw=0x14`
- **Philips Xenium E6500:** use `--spi_mode 1 --bl_extra rw=0x34`
- **HMD 2660 Flip (TA-1711), Nokia 2660 Flip (TA-1474):** use `--gpio_data -0x28,0x5f --bl_extra rgb=0x19` (front screen) or `--gpio_data 0x28,-0x5f --bl_extra w=0x2d` (back screen)
- **Samsung GT-E1200R:** use `--keymap keymap_gt_e1200r.bin` from Releases
- **Nokia 215 4G (TA-1278):** use `--spi_mode 1 --bl_extra rgbw=0x16`
- **HMD 130 Music, HMD 150 Music:** use `--spi_mode 1 --gpio_data -0x1c`
- **Fly FF177:** use `--spi 0 --lcd 0x80007c89`
- **BQM 2400 Taipei:** use `--lcd 0x80313032`, 90-degree rotation is broken
- **meanIT F3 MAX:** use `--rotate 3,0`
- **MKTEL M2023:** use `--lcd 0x80006635` if colors are inverted
- **MaxCom MM445:** use `--spi_mode 1`
- **Monochrome LCDs:** cannot be auto-detected; support varies across ports and controllers (best on ST7567A)

</details>

---

## ⚖️ License

**PURE COPYLEFT GNU GPLv3** *(i am a hardcore richard stallman elitist)*

---

## ❤️ Credits & Disclaimer

<div align="center">

This project is a fork of [**ilyakurdyukov/fpdoom**](https://github.com/ilyakurdyukov/fpdoom).  
All original credit goes to this legend.


</div>
