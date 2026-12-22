# Agents Guide

## Overview

Turbo Reversi is a modern Reversi game for the Sega Genesis and Mega Drive made using [SGDK](https://github.com/Stephane-D/SGDK).

Use the Nix dev shell for all development.
Run commands inside `nix develop` (or `nix develop .#sandopolis` for the Sandopolis emulator), or wrap one-off commands as `nix develop -c make test`.
The shell provides the toolchain, emulators, and `LIBRETRO_CORE`.
Add new tools to`flake.nix` instead of installing them on the host.
Docker on the host is still needed for `make rom`.

Run `make help` to list build, test, lint, and play targets.

## Hardware and Codebase Invariants

- Generated files: do not edit `res/gen/*`, `res/resources.h`, or `out/*` directly. Update `scripts/prepare_assets.py` or `assets/` and run
  `make rom`.
- Palette slots: `PAL3[13..15]` is reserved for gold HUD text, so 48x48 HUD portraits (`port_sm_0..4`) must use only `PAL3[1..12]`.
- Frame-time budget: draw `BG_B` damask tiles and dialog borders once when `menuDirty` is set. Track `hudPortraitMapped` separately from
  `loadedHudRival` so `VDP_clearPlane(BG_A, TRUE)` does not blank the 48x48 HUD portrait.
- Stack usage on the 68000: keep large structures such as `SuspendData` static rather than stack-allocated.
- SGDK 2.11 compatibility: call `PSG_reset()` instead of the deprecated `PSG_init()`. Keep exact Genesis `ROMHeader` field widths (16, 48, 48, and 40
  bytes) in `src/boot/rom_head.c`.
- Text width limits: HUD row 19 (`ai_hud_name`) allows at most 11 characters, HUD row 20 (`ai_mood_quip`) allows at most 10 characters, and match
  intro quotes (`ai_vs_quote`) allow at most 24 characters. The title logo in `build_bg_title()` must stay above tile row 7 (`y = 56..63`), where the
  Elo and champion banner renders.
- Open-source and trademark hygiene: keep the `patch-gg/pixelfx` MIT attribution in `assets/pixelfx/NOTICE.md`. Avoid third-party board game
  trademarks, avoid `"16-BIT"` in game UI or the ROM header, and avoid local machine paths.

## Verification Checklist

- Full build and headless test run with `make test`.
- Clean `make lint` run.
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
