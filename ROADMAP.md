## Project Roadmap

This document outlines the features implemented in Turbo Reversi and the future goals for the project.

> [!IMPORTANT]
> This roadmap is a work in progress and is subject to change.

### Core Gameplay and Modes

- [x] Standard 8x8 Reversi rules with 8-direction legal move generation, flip previews, forced-pass handling, and game-over detection
- [x] Single-player mode against CPU rivals with selectable disc color (Black or White)
- [x] Local 2-player mode with dual-controller support (`JOY_1` and `JOY_2`)
- [x] 4-stage Tournament ladder unlocking the secret Level 5 boss on completion
- [x] 12 tactical puzzles across corner-capture, multi-flip swing, and forced-win endgame goals
- [x] Arcade mode with 3 obstacle-and-bonus board presets (blocked tiles and golden 2x score squares)
- [x] Three once-per-match Arcade skills (Shield, Swap, and Smash)
- [x] Standard, XOT (8 balanced 4-move openings), and Handicap starting board options
- [x] Configurable match clocks (Off, 5 min, 15 min, and 30 min) with 30-second hurry alerts and time-over detection
- [x] 4-slot undo stack restoring board state, turn order, clocks, and Arcade skill/shield state
- [x] Full match history recording with post-game instant replay (manual stepping and auto-playback)
- [x] CPU-vs-CPU Demo attract mode
- [x] In-game pause menu for match actions, display options, audio toggles, and mid-match suspension
- [ ] Additional puzzle packs and multistep tactical challenge sets
- [ ] Configurable Arcade match rules (custom skill charges and obstacle density)

### Artificial Intelligence and Rivals

- [x] Five distinct CPU rivals (Nyx, Lilith, Morgana, Reina, and unlockable boss Don Ham) with titles, VS quotes, and mood quips
- [x] Five difficulty tiers spanning randomized greedy play (Level 1), depth-limited alpha-beta search (Levels 2 and 3), and endgame-aware search
  (Levels 4 and 5)
- [x] Symmetry-normalized opening book covering 10 classic tournament lines for Levels 3 through 5
- [x] Positional weight evaluation with mobility scoring and Level 5 corner-adjacency stability bonuses
- [x] Exact endgame disc-differential solver triggered at 8 empty squares (Level 4) and 9 empty squares (Level 5)
- [x] Coach hint system suggesting strong moves on demand during gameplay
- [x] Dynamic rival mood reactions (Idle, Thinking, Shocked, and Smug) driven by move swings and corner captures
- [x] Elo rating system (800 to 2400) with five rank tiers (Novice, Club, Expert, Master, and Grandmaster) and win-streak tracking
- [ ] Deeper endgame solver using transposition tables or iterative deepening within the 68000 frame budget
- [ ] Expanded opening book with broader line coverage and randomized equal-strength replies

### Graphics and Presentation

- [x] Four 9-bit Sanzo Wada color themes (Peacock, Kyoto Zen, Midnight, and Vermilion)
- [x] Four selectable disc skins (Classic, Jade, Sakura, and Royal) mirrored onto flip sprites
- [x] Custom 8x8 shaded bitmap font and automated HUD contrast verification
- [x] Splash screen, title screen with Elo and champion banner, VS match intro screen, Rival Gallery, Jukebox, and Save Data screens
- [x] 112x112 rival portraits for VS intros and Gallery (with locked silhouettes) and 48x48 HUD portraits preserving `PAL3[13..15]` gold HUD text
- [x] Smooth cursor interpolation, placement animations, 3D disc-flip sprite animations, and particle effects (burst, critical, and firework)
- [x] Screen-shake feedback, move-momentum sparkline, turning-point highlight, and victory celebration sequence
- [x] Frame-time optimizations caching `BG_B` damask fills, dialog frames, and HUD portrait tilemaps across frames
- [ ] Rival portrait facial expression variants tied to mood state during gameplay
- [ ] Animated background accents for title and tournament victory screens

### Audio Subsystem

- [x] Custom YM2612 FM synthesizer driver with 4-operator patches for electric piano, pad, acoustic bass, vibraphone, percussion, and SFX voices
- [x] SN76489 PSG sound channel integration for UI clicks, noise accents, and harmonic layers
- [x] Five sequenced BGM tracks (Title, Zen, Bossa, Swing, and Hurry) with automatic low-time hurry switching
- [x] Thirteen gameplay and UI sound effects covering cursor movement, disc placement, cascading flips, corners, skills, alerts, and fanfares
- [x] Interactive Jukebox screen for previewing BGM tracks and sound effects
- [x] Persistent sound toggle and in-match BGM selector
- [ ] Dedicated original composition for the Blitz BGM slot (currently sharing the Hurry sequence)
- [ ] Full Jukebox coverage for every BGM track and sound effect
- [ ] Per-rival signature BGM themes for Tournament and VS matches

### Save Data and Persistence

- [x] Battery-backed SRAM persistence (`REV4` format) with checksum validation and safe fallback defaults
- [x] Per-rival win, loss, and draw record tracking alongside Elo, streaks, Tournament clear status, Puzzle bitmask, and Rival Gallery unlocks
- [x] Persistent user preferences for sound, legal-move hints, theme, BGM track, and disc skin
- [x] Mid-match suspend and resume (`SUS1` format) storing full board, clocks, Arcade state, and move history with static `SuspendData` allocation
- [x] Save Data management screen displaying career stats, suspend preview, suspend clearing, and confirmed full reset
- [ ] Multiple suspend slots for keeping separate 1P, Tournament, and 2P matches in progress
- [ ] Saved replay bookmarks for reviewing favorite completed matches after power-off

### Build, Testing, and Tooling

- [x] Dockerized SGDK 2.11 build pipeline producing `out/turbo-reversi.smd` with exact Genesis `ROMHeader` fields
- [x] Deterministic Python asset pipeline (`scripts/prepare_assets.py`) generating 4bpp indexed tiles, sprites, font, and portraits
- [x] Nix development flake providing toolchain, linters, BlastEm, RetroArch, Genesis Plus GX libretro core, and optional Sandopolis shell
- [x] Host C unit and regression test suite (`tests/test_game.c`) with mock SRAM verifying rules, AI, puzzles, openings, undo, and persistence
- [x] Python asset test suite (`tests/test_assets.py`) validating portrait quantization and `PAL3[13..15]` palette preservation
- [x] Headless libretro verification (`scripts/verify_genesis.py`) checking boot progression, screen captures in `out/verify/`, and audio output
- [x] Static analysis and formatting checks via `ruff`, `clang-format`, `cppcheck`, and Git pre-commit/pre-push hooks
- [x] GitHub Actions workflows for linting, testing with screenshot artifact upload, and tagged `.smd`/`.zip`/SHA-256 releases
- [ ] Headless gameplay regression scripts exercising full match play, suspend/resume, and puzzle completion in emulation

### Future Goals

- [ ] PAL 50 Hz timing compensation for clocks, animation cadence, and music tempo
- [ ] 6-button Sega Genesis controller support with quick shortcuts for Undo, Coach/Skill, and Replay controls
- [ ] Sega Mouse peripheral support for direct board cursor aiming
- [ ] Real hardware verification on Sega Genesis and Mega Drive consoles via flash cartridge (NTSC and PAL)
- [ ] Localization support for additional languages (such as Japanese and European region text)
- [ ] Post-match move analysis highlighting blunders and alternative lines from the replay screen
- [ ] Link-cable or MegaWiFi online multiplayer exploration
