## Turbo Reversi

[![Tests](https://img.shields.io/github/actions/workflow/status/pixel-clover/turbo-reversi-game/tests.yml?label=tests&style=flat&labelColor=282c34&logo=github)](https://github.com/pixel-clover/turbo-reversi-game/actions/workflows/tests.yml)
[![Lints](https://img.shields.io/github/actions/workflow/status/pixel-clover/turbo-reversi-game/lints.yml?label=lints&style=flat&labelColor=282c34&logo=github)](https://github.com/pixel-clover/turbo-reversi-game/actions/workflows/lints.yml)
[![Code License](https://img.shields.io/badge/code-GPLv3-507ec6?style=flat&labelColor=282c34&logo=open-source-initiative)](https://github.com/pixel-clover/turbo-reversi-game/blob/main/LICENSE)
[![Asset License](https://img.shields.io/badge/assets-CC%20BY--SA%204.0-507ec6?style=flat&labelColor=282c34&logo=creativecommons)](https://github.com/pixel-clover/turbo-reversi-game/blob/main/LICENSE-ASSETS.md)
[![Release](https://img.shields.io/github/v/release/pixel-clover/turbo-reversi-game?include_prereleases&label=ROM%20release&style=flat&labelColor=282c34&logo=github&sort=semver)](https://github.com/pixel-clover/turbo-reversi-game/releases)

---

Turbo Reversi is a modern Reversi game for the Sega Genesis/Mega Drive made using [SGDK](https://github.com/Stephane-D/SGDK).

<div align="center">
  <img alt="Turbo Reversi - Gameplay Demo" src="docs/assets/recordings/turbo-reversi-0.1.0-1.gif" width="80%">
</div>

### Features

- Support for various play modes, including single-player, two-player, and tournament
- Five opponents with different Elo ratings and play styles
- Support for different color themes and battery-backed SRAM for saving game state
- Custom YM2612 FM and PSG soundtrack with eight music tracks and thirteen sound effects
- Support for 3-button and 6-button controllers, Sega Mouse, and NTSC or PAL timing modes

See [ROADMAP.md](ROADMAP.md) for the full feature list and planned work.

### Quickstart

#### A. Download the pre-built ROM

You can download the pre-built ROM file from the [latest release](https://github.com/pixel-clover/turbo-reversi-game/releases/latest)
and play it on your Sega Genesis/Mega Drive emulator of choice
like [Genesis Plus GX](https://github.com/ekeeke/Genesis-Plus-GX) or [Sandopolis](https://github.com/pixel-clover/sandopolis).

#### B. Build the ROM from source

Or alternatively, you can build the ROM file from source by following steps below.

> [!IMPORTANT]
> To follow the steps below, you need to have Git, Docker, and [Nix](https://nixos.org/download/) (with flakes enabled) installed on your machine.
> Note that building the ROM file for the Turbo Reversi game is only supported on Linux and macOS environments.


##### B.1 Clone the repository

```shell
git clone --depth=1 --recursive https://github.com/pixel-clover/turbo-reversi-game.git
cd turbo-reversi-game
```

##### B.2 Set up the Nix environment

```shell
nix develop path:.
```

##### B.3 Build the ROM

```bash
make rom

# After a successful run, an `out/turbo-reversi.smd` file (the ROM file) will be generated
```

##### B.4 Run the game (Optional)

```bash
make play
```

<div align="center">
  <img alt="Turbo Reversi - Main Menu" src="docs/assets/images/turbo-reversi-v0.1.0-ss-2.png" width="80%">
</div>

<details>
<summary>Show more screenshots</summary>

<div align="center">
  <img alt="Turbo Reversi - Demo 1" src="docs/assets/images/turbo-reversi-v0.1.0-demo-1.png" width="80%">
  <img alt="Turbo Reversi - Demo 2" src="docs/assets/images/turbo-reversi-v0.1.0-demo-2.png" width="80%">
</div>

</details>

---

### Contributing

See [CONTRIBUTING.md](CONTRIBUTING.md) for details on how to make a contribution.

### License

- The source code is licensed under the GNU General Public License v3.0 (see [LICENSE](LICENSE)).
- The game assets (like the artwork and portraits) are licensed under CC BY-SA 4.0 (see [LICENSE-ASSETS.md](LICENSE-ASSETS.md)).

### Acknowledgements

* This project uses material and tools from the following projects and resources:
    * [SGDK](https://github.com/Stephane-D/SGDK) for developing and building the ROM file
    * [patch-gg/pixelfx](https://github.com/patch-gg/pixelfx) for visual effects
    * [Genesis Plus GX](https://github.com/ekeeke/Genesis-Plus-GX) to verify the ROM file plays
    * [DCC skill](https://github.com/habedi/dcc-skill) for picking the in-game UI color palettes
