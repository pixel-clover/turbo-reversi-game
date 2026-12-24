## Project Roadmap

This document tracks the implemented features and planned work for Turbo Reversi.

> [!IMPORTANT]
> This roadmap is a work in progress and is subject to change.

### Gameplay and Modes

- [x] Standard 8x8 Reversi rules with flip previews, forced passes, and match clocks
- [x] Single-player mode against five CPU opponents
- [x] Local 2-player mode with two controllers
- [x] Four-stage Tournament mode with an unlockable fifth opponent
- [x] Sixteen tactical puzzles (corner capture, multi-flip, and forced-win goals)
- [x] Arcade mode with three board presets and three once-per-match skills (Shield, Swap, and Smash)
- [x] Standard, XOT (eight balanced openings), and Handicap starting positions
- [x] Four-step undo stack, CPU-vs-CPU demo mode, and in-game pause menu
- [x] Full match replay with step-by-step playback and post-match move analysis
- [x] Blitz, Survival, Puzzle Rush, Boss Battle, and a five-chapter campaign
- [x] Unrated practice from replay analysis
- [x] Custom Arcade rules (skill charge counts and obstacle density)

### AI and Rating

- [x] Five difficulty levels from greedy play to alpha-beta search
- [x] Symmetry-normalized opening book with 24 tournament lines
- [x] Exact endgame solver (up to 10 empty squares on Level 4 and 12 on Level 5)
- [x] Coach explanations and optional corner risk warnings
- [x] Elo rating system (800 to 2400) with five rank tiers and win-streak tracking

### Graphics and UI

- [x] Four color themes (Peacock, Kyoto Zen, Midnight, and Vermilion) and four disc skins
- [x] Custom 8x8 bitmap font with contrast checks
- [x] Rival portraits for match intros, the HUD, and an unlockable Gallery
- [x] Disc-flip animations, placement effects, screen shake, and victory fireworks
- [x] Rival mood reactions during matches
- [x] Rival expressions and blinking during gameplay
- [x] Directional disc flips, fast animation setting, and larger scores
- [x] Separate mode selection and setup screens with an idle demo

### Audio

- [x] Custom YM2612 FM and SN76489 PSG sound driver
- [x] Eight BGM tracks with per-rival themes and low-time hurry music
- [x] Thirteen gameplay and UI sound effects
- [x] Jukebox screen for all music tracks and sound effects

### Hardware, Input, and Saves

- [x] 3-button and 6-button controller support with gameplay shortcuts
- [x] Sega Mouse support for board aiming
- [x] NTSC (60 Hz) and PAL (50 Hz) timing compensation for clocks, animations, and music tempo
- [x] Battery-backed SRAM for stats, preferences, unlocked portraits, and puzzle progress
- [x] Three suspend slots and three saved replay slots with a Save Data manager

### Build and Testing

- [x] Dockerized SGDK 2.11 build pipeline and Nix development shell
- [x] Python asset generator for 4bpp tiles, sprites, font, and portraits
- [x] Host C unit tests and Python asset tests
- [x] Headless emulation tests via Genesis Plus GX (libretro)
- [x] Linting (`ruff`, `clang-format`, and `cppcheck`) and GitHub Actions CI/release workflows

### Future Goals

- [ ] Real hardware verification on NTSC and PAL Sega Genesis and Mega Drive consoles
- [ ] Additional language localizations
- [ ] Link-cable or MegaWiFi multiplayer
