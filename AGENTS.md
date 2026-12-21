# Agents Guide

## Project Overview

Turbo Reversi is a modern Reversi game for the Sega Genesis and Mega Drive made using [SGDK](https://github.com/Stephane-D/SGDK).

## Build, Test, and Run Commands

- `make`: regenerate 4bpp indexed assets in `res/gen/` and compile `out/turbo-reversi.md` with Dockerized SGDK.
- `make assets`: run `python3 tools/prepare_assets.py` only.
- `LIBRETRO_CORE=/path/to/genesis_libretro.so make test`: build the ROM and run `scripts/verify_genesis.py`, which saves screenshots to `out/verify/`
  and checks screen transitions and YM2612 and PSG audio output.
- `EMU=blastem make play`: launch the ROM in an emulator.
- `LIBRETRO_CORE=/path/to/genesis_libretro.so make play-retroarch`: launch the ROM in RetroArch.
- `make clean`: remove `out/` and generated resource files.

## Repository Layout

- `src/main.c`: joypad input, screen routing, and Title, Pause, Gallery, Jukebox, and Save Data menus.
- `src/reversi.{h,c}`: Reversi rules, legal move and flip preview logic, Arcade mode skills, undo stack, replay, and mid-match suspend and resume.
- `src/ai.{h,c}`: five rivals (Nyx, Lilith, Morgana, Reina, and Don Ham), opening book, alpha-beta search, profiles, match quotes, and mood quips.
- `src/render.{h,c}`: VDP `BG_A` and `BG_B` rendering, sprite pool, palette and disc skin loading, 112x112 and 48x48 portraits, HUD, and overlays.
- `src/audio.{h,c}`: six-channel YM2612 FM and PSG synthesizer and sequencer under one Z80 bus lock per frame.
- `src/themes.{h,c}`: four Sanzo Wada 9-bit palettes (`PEACOCK`, `KYOTO ZEN`, `MIDNIGHT`, and `VERMILION`) and four disc skins (`CLASSIC`, `JADE`,
  `SAKURA`, and `ROYAL`).
- `src/save.{h,c}`: battery-backed 8 KB SRAM persistence with a `REV4` profile at offset 0 and a `SUS1` suspend slot at offset 128.
- `src/puzzles.{h,c}`: 12 board puzzles.
- `src/boot/{rom_head.c,sega.s}`: Genesis ROM header with 8 KB SRAM declaration and 68000 vector table.
- `res/resources.res`: SGDK `rescomp` resource manifest.
- `tools/prepare_assets.py`, `tools/portraits_src/*.png`, and `tools/pixelfx_src/*.png`: 9-bit asset generator, 256x256 source portraits, and
  pre-baked `patch-gg/pixelfx` visual effect strips.
- `scripts/verify_genesis.py`: headless libretro verification and screenshot harness.

## Hardware and Codebase Invariants

- Generated files: do not edit `res/gen/*`, `res/resources.h`, or `out/*` directly. Update `tools/prepare_assets.py` or
  `tools/{portraits,pixelfx}_src/` and run `make`.
- Nine-bit palette slots: Mega Drive hardware has four 16-color palettes (`PAL0` through `PAL3`). `PAL3[13..15]` is reserved for gold HUD text, so
  48x48 HUD portraits (`port_sm_0..4`) must use only `PAL3[1..12]`.
- Frame-time budget: draw `BG_B` damask tiles and dialog borders once when `menuDirty` is set. Track `hudPortraitMapped` separately from
  `loadedHudRival` so `VDP_clearPlane(BG_A, TRUE)` does not blank the 48x48 HUD portrait.
- Stack usage on the 68000: keep large structures such as `SuspendData` static rather than stack-allocated.
- SGDK 2.11 compatibility: call `PSG_reset()` instead of the deprecated `PSG_init()`. Keep exact Genesis `ROMHeader` field widths (16, 48, 48, and 40
  bytes) in `src/boot/rom_head.c`.
- Text width limits: HUD row 19 (`ai_hud_name`) allows at most 11 characters, HUD row 20 (`ai_mood_quip`) allows at most 10 characters, and match
  intro quotes (`ai_vs_quote`) allow at most 24 characters. The title logo in `build_bg_title()` must stay above tile row 7 (`y = 56..63`), where the
  Elo and champion banner renders.
- Open-source and trademark hygiene: keep the GPLv3 code license in `LICENSE`, the CC BY-SA 4.0 asset license in `LICENSE-ASSETS.md`, and the `patch-gg/pixelfx` MIT attribution in `tools/pixelfx_src/NOTICE.md`. Avoid third-party board
  game trademarks, avoid `"16-BIT"` in game UI or the ROM header, and avoid local machine paths.

## Verification Checklist

- Full build and headless test run with `make test`.
- Zero compiler warnings from SGDK.
- Visual inspection of affected screenshots in `out/verify/`.

## Writing Style

Follow these rules in project documentation and Markdown files:

- Plain English: use short sentences, everyday words, and high information density. Avoid corporate language, rhetorical contrasts, manufactured
  enthusiasm, emotional validation, unnecessary adjectives, clichés, and dramatic statements. Do not restate obvious conclusions.
- Oxford commas: write "a, b, and c" rather than "a, b, c".
- Punctuation: do not use em dashes. Restructure the sentence or use a semicolon instead. Avoid colons in the middle of sentences; a colon that
  introduces a list or code block is fine. Use emojis scarcely.
- Word choice: avoid colorful adjectives and adverbs, made-up words, and unnecessary abbreviations. Use participial phrases scarcely.
- Checklist items: prefer noun phrases over imperative verbs (for example, "temp directory teardown" rather than "tear down the temp directory").
- Headings: use title case for Markdown headings, keeping minor words (a, an, the, and, but, or, for, in, on, at, to, by, of) lowercase unless first.
  Capitalize only the first part of a hyphenated compound (for example, "Full-text Search").
- List lead-ins: do not bold the lead-in of a list item, and use sentence case for it. Keep proper nouns capitalized.
- Capitalization and grammar: write complete sentences, start each sentence with a capital letter, capitalize proper nouns, and keep common nouns
  lowercase inside sentences.
