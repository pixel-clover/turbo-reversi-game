## Turbo Reversi

[![Tests](https://img.shields.io/github/actions/workflow/status/pixel-clover/turbo-reversi-game/tests.yml?label=tests&style=flat&labelColor=282c34&logo=github)](https://github.com/pixel-clover/turbo-reversi-game/actions/workflows/tests.yml)
[![Lints](https://img.shields.io/github/actions/workflow/status/pixel-clover/turbo-reversi-game/lints.yml?label=lints&style=flat&labelColor=282c34&logo=github)](https://github.com/pixel-clover/turbo-reversi-game/actions/workflows/lints.yml)
[![Code License](https://img.shields.io/badge/code-GPLv3-507ec6?style=flat&labelColor=282c34&logo=open-source-initiative)](https://github.com/pixel-clover/turbo-reversi-game/blob/main/LICENSE)
[![Asset License](https://img.shields.io/badge/assets-CC%20BY--SA%204.0-507ec6?style=flat&labelColor=282c34&logo=creativecommons)](https://github.com/pixel-clover/turbo-reversi-game/blob/main/LICENSE-ASSETS.md)
[![Release](https://img.shields.io/github/v/release/pixel-clover/turbo-reversi-game?include_prereleases&label=firmware-release&style=flat&labelColor=282c34&logo=github&sort=semver)](https://github.com/pixel-clover/turbo-reversi-game/releases)

---

Turbo Reversi is a modern Reversi game for the Sega Genesis/Mega Drive made using [SGDK](https://github.com/Stephane-D/SGDK).

### Features

- Single-player, local 2-player, 4-stage Tournament, Arcade (obstacles, 2x bonus tiles, and three skills), 16 tactical puzzles, and Demo modes.
- Five CPU rivals (Nyx, Lilith, Morgana, Reina, and unlockable boss Don Ham) with a 24-line opening book, alpha-beta search, and an exact endgame
  solver.
- Four 9-bit Sanzo Wada color themes (Peacock, Kyoto Zen, Midnight, and Vermilion) and four selectable disc skins.
- Custom YM2612 FM and SN76489 PSG audio driver with per-rival signature BGM themes, Blitz and Hurry tracks, 13 sound effects, and a Jukebox.
- Battery-backed SRAM saving career stats, Elo ratings, 3 suspend slots, and 3 saved replay bookmarks with post-match move analysis.
- NTSC 60 Hz and PAL 50 Hz timing compensation, 3-button and 6-button controller shortcuts, and Sega Mouse support.

See [ROADMAP.md](ROADMAP.md) for the full feature list and planned work.

### Quickstart

Use Nix and Docker on the host machine to build and run the ROM:

```bash
nix develop -c make all
nix develop -c make test
nix develop -c make play
```

During gameplay, press D-pad (or Sega Mouse) to move, `A` to place a disc, `B` or `Y` to undo, `C` for Coach or Arcade skill, `X` for Coach, `Z` to
toggle hints, `MODE` to cycle themes, and `START` to pause.

---

### Contributing

See [CONTRIBUTING.md](CONTRIBUTING.md) for details on how to make a contribution.

### License

- The source code is licensed under the GNU General Public License v3.0 (see [LICENSE](LICENSE)).
- The game assets (like the artwork and portraits) are licensed under CC BY-SA 4.0 (see [LICENSE-ASSETS.md](LICENSE-ASSETS.md)).
