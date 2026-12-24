#!/usr/bin/env python3
"""Headless verification of Turbo Reversi ROM via a Genesis libretro core."""

from __future__ import annotations

import ctypes
import os
import re
import sys
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
BENCH_AI = sys.argv[1:] == ["--bench-ai"]
ROM_PATH = ROOT / "out" / ("bench/out/rom.bin" if BENCH_AI else "turbo-reversi.smd")
OUT_DIR = ROOT / "out" / ("bench" if BENCH_AI else "verify")


def resolve_core_path() -> Path | None:
    env_core = os.environ.get("LIBRETRO_CORE", "").strip()
    if env_core:
        return Path(env_core).expanduser()
    candidates = [
        Path("/usr/lib/libretro/genesis_plus_gx_libretro.so"),
        Path("/usr/lib/x86_64-linux-gnu/libretro/genesis_plus_gx_libretro.so"),
        Path.home() / ".config/retroarch/cores/genesis_plus_gx_libretro.so",
    ]
    for candidate in candidates:
        if candidate.exists():
            return candidate
    return None


RETRO_DEVICE_JOYPAD = 1
RETRO_JOYPAD_GEN_B = 0  # Libretro B -> Genesis B
RETRO_JOYPAD_GEN_A = 1  # Libretro Y -> Genesis A
RETRO_JOYPAD_START = 3  # Genesis Start
RETRO_JOYPAD_UP = 4  # Genesis Up
RETRO_JOYPAD_DOWN = 5  # Genesis Down
RETRO_JOYPAD_LEFT = 6  # Genesis Left
RETRO_JOYPAD_RIGHT = 7  # Genesis Right
RETRO_JOYPAD_GEN_C = 8  # Libretro A -> Genesis C

RETRO_PIXEL_0RGB1555 = 0
RETRO_PIXEL_XRGB8888 = 1
RETRO_PIXEL_RGB565 = 2


class RetroGameInfo(ctypes.Structure):
    _fields_ = [
        ("path", ctypes.c_char_p),
        ("data", ctypes.c_void_p),
        ("size", ctypes.c_size_t),
        ("meta", ctypes.c_char_p),
    ]


class RetroSystemInfo(ctypes.Structure):
    _fields_ = [
        ("library_name", ctypes.c_char_p),
        ("library_version", ctypes.c_char_p),
        ("valid_extensions", ctypes.c_char_p),
        ("need_fullpath", ctypes.c_bool),
        ("block_extract", ctypes.c_bool),
    ]


def main() -> int:
    core_path = resolve_core_path()
    if core_path is None or not core_path.exists():
        print(
            "Missing Genesis libretro core. Set LIBRETRO_CORE=/path/to/genesis_libretro.so",
            file=sys.stderr,
        )
        return 1
    if not ROM_PATH.exists():
        print(f"Missing Genesis ROM: {ROM_PATH}", file=sys.stderr)
        return 1

    OUT_DIR.mkdir(parents=True, exist_ok=True)
    lib = ctypes.CDLL(str(core_path))

    ENV_CB = ctypes.CFUNCTYPE(ctypes.c_bool, ctypes.c_uint, ctypes.c_void_p)
    VIDEO_CB = ctypes.CFUNCTYPE(None, ctypes.c_void_p, ctypes.c_uint, ctypes.c_uint,
                                ctypes.c_size_t)
    AUDIO_SAMPLE_CB = ctypes.CFUNCTYPE(None, ctypes.c_int16, ctypes.c_int16)
    AUDIO_BATCH_CB = ctypes.CFUNCTYPE(ctypes.c_size_t, ctypes.POINTER(ctypes.c_int16),
                                      ctypes.c_size_t)
    INPUT_POLL_CB = ctypes.CFUNCTYPE(None)
    INPUT_STATE_CB = ctypes.CFUNCTYPE(ctypes.c_int16, ctypes.c_uint, ctypes.c_uint, ctypes.c_uint,
                                      ctypes.c_uint)

    state = {
        "pixfmt": RETRO_PIXEL_0RGB1555,
        "width": 0,
        "height": 0,
        "frame_rgb": b"",
        "audio_nonzero": 0,
        "audio_peak": 0,
        "audio_unique": set(),
        "buttons": set(),
    }
    sys_dir = str(OUT_DIR).encode("utf-8")

    @ENV_CB
    def env_cb(cmd: int, data: int) -> bool:
        if cmd == 10 and data:
            state["pixfmt"] = ctypes.cast(data, ctypes.POINTER(ctypes.c_uint)).contents.value
            return True
        if cmd in (9, 31) and data:
            ctypes.cast(data, ctypes.POINTER(ctypes.c_char_p)).contents.value = sys_dir
            return True
        if cmd == 17 and data:
            ctypes.cast(data, ctypes.POINTER(ctypes.c_bool)).contents.value = False
            return True
        if cmd in (8, 11, 18, 32, 35, 37, 55):
            return True
        return False

    @VIDEO_CB
    def video_cb(data: int, width: int, height: int, pitch: int) -> None:
        if BENCH_AI:
            return
        if not data or width == 0 or height == 0:
            return
        pixfmt = state["pixfmt"]
        buf = (ctypes.c_uint8 * (height * pitch)).from_address(data)
        out = bytearray(width * height * 3)
        idx = 0
        for y in range(height):
            row_off = y * pitch
            if pixfmt == RETRO_PIXEL_XRGB8888:
                for x in range(width):
                    o = row_off + x * 4
                    out[idx] = buf[o + 2]
                    out[idx + 1] = buf[o + 1]
                    out[idx + 2] = buf[o]
                    idx += 3
            elif pixfmt == RETRO_PIXEL_RGB565:
                for x in range(width):
                    o = row_off + x * 2
                    px = buf[o] | (buf[o + 1] << 8)
                    out[idx] = ((px >> 11) & 0x1F) << 3
                    out[idx + 1] = ((px >> 5) & 0x3F) << 2
                    out[idx + 2] = (px & 0x1F) << 3
                    idx += 3
            else:
                for x in range(width):
                    o = row_off + x * 2
                    px = buf[o] | (buf[o + 1] << 8)
                    out[idx] = ((px >> 10) & 0x1F) << 3
                    out[idx + 1] = ((px >> 5) & 0x1F) << 3
                    out[idx + 2] = (px & 0x1F) << 3
                    idx += 3
        state["width"] = width
        state["height"] = height
        state["frame_rgb"] = bytes(out)

    @AUDIO_SAMPLE_CB
    def audio_sample_cb(left: int, right: int) -> None:
        if left != 0 or right != 0:
            state["audio_nonzero"] += 1

    @AUDIO_BATCH_CB
    def audio_batch_cb(data, frames: int) -> int:
        has_nonzero = False
        uniq = state["audio_unique"]
        peak = state["audio_peak"]
        for i in range(min(frames * 2, 128)):
            s = data[i]
            if s != 0:
                has_nonzero = True
                a = abs(s)
                if a > peak:
                    peak = a
                if len(uniq) < 4096:
                    uniq.add(s)
        if has_nonzero:
            state["audio_nonzero"] += 1
        state["audio_peak"] = peak
        return frames

    @INPUT_POLL_CB
    def input_poll_cb() -> None:
        pass

    @INPUT_STATE_CB
    def input_state_cb(port: int, device: int, index: int, btn_id: int) -> int:
        if port == state.get("port", 0) and device == RETRO_DEVICE_JOYPAD and btn_id in state["buttons"]:
            return 1
        return 0

    lib.retro_get_system_info.argtypes = [ctypes.POINTER(RetroSystemInfo)]
    lib.retro_set_environment.argtypes = [ENV_CB]
    lib.retro_set_video_refresh.argtypes = [VIDEO_CB]
    lib.retro_set_audio_sample.argtypes = [AUDIO_SAMPLE_CB]
    lib.retro_set_audio_sample_batch.argtypes = [AUDIO_BATCH_CB]
    lib.retro_set_input_poll.argtypes = [INPUT_POLL_CB]
    lib.retro_set_input_state.argtypes = [INPUT_STATE_CB]
    lib.retro_load_game.argtypes = [ctypes.POINTER(RetroGameInfo)]
    lib.retro_load_game.restype = ctypes.c_bool

    sys_info = RetroSystemInfo()
    lib.retro_get_system_info(ctypes.byref(sys_info))
    print(f"Core: {sys_info.library_name.decode()} {sys_info.library_version.decode()}")

    lib.retro_set_environment(env_cb)
    lib.retro_set_video_refresh(video_cb)
    lib.retro_set_audio_sample(audio_sample_cb)
    lib.retro_set_audio_sample_batch(audio_batch_cb)
    lib.retro_set_input_poll(input_poll_cb)
    lib.retro_set_input_state(input_state_cb)
    lib.retro_init()

    rom_bytes = ROM_PATH.read_bytes()
    ver_header = (ROOT / "src" / "version.h").read_text(encoding="utf-8")
    ver_m = re.search(r'#define\s+GAME_VERSION_STR\s+"([^"]+)"', ver_header)
    rev_m = re.search(r'#define\s+GAME_ROM_REVISION\s+"([^"]+)"', ver_header)
    assert ver_m and rev_m, "Failed to parse version metadata from src/version.h"
    ver_str = ver_m.group(1)
    rev_str = rev_m.group(1)
    assert rom_bytes[0x180:0x18E] == f"GM 00000002-{rev_str}".encode("ascii"), (
        f"Unexpected ROM serial: {rom_bytes[0x180:0x18E]!r}"
    )
    notes = rom_bytes[0x1C8:0x1F0]
    assert len(notes) == 40 and f"V{ver_str}".encode("ascii") in notes, (
        f"Unexpected ROM notes: {notes!r}"
    )

    rom_buf = ctypes.create_string_buffer(rom_bytes, len(rom_bytes))
    game_info = RetroGameInfo(
        path=str(ROM_PATH).encode("utf-8"),
        data=ctypes.cast(rom_buf, ctypes.c_void_p),
        size=len(rom_bytes),
        meta=None,
    )
    if not lib.retro_load_game(ctypes.byref(game_info)):
        print("retro_load_game failed!", file=sys.stderr)
        return 1

    if BENCH_AI:
        from bench_ai import read_results
        try:
            read_results(lib, OUT_DIR)
        finally:
            lib.retro_unload_game()
            lib.retro_deinit()
        return 0

    def run_frames(n: int, buttons: set[int] | None = None) -> None:
        state["buttons"] = set(buttons or ())
        for _ in range(n):
            lib.retro_run()

    def tap(btn: int, wait: int = 4) -> None:
        run_frames(3, {btn})
        run_frames(wait)

    def save_snap(name: str) -> bytes:
        w, h, rgb = state["width"], state["height"], state["frame_rgb"]
        assert w > 0 and h > 0 and len(rgb) == w * h * 3, f"Invalid frame {w}x{h}"
        assert len(set(rgb)) > 3, f"Frame {name} looks blank!"
        Image.frombytes("RGB", (w, h), rgb).save(OUT_DIR / name)
        return rgb

    # 0. Pixel Clover boot splash screen -> skip to Title screen
    run_frames(80)
    f_splash = save_snap("00_splash.png")

    # 1. Title screen (allow smooth fade-out/fade-in to complete)
    tap(RETRO_JOYPAD_START, wait=55)
    f_title = save_snap("01_title.png")
    assert f_title != f_splash, "Did not transition from Splash to Title!"

    def thumb_position(height: int = 18) -> int:
        image = Image.frombytes("RGB", (state["width"], state["height"]), state["frame_rgb"])
        rows = [y for y in range(96, 152) if image.getpixel((194, y))[0] > 150]
        assert len(rows) == height, "Expected a visible gold scrollbar thumb"
        return rows[0]

    assert thumb_position() == 96
    tap(RETRO_JOYPAD_UP, wait=8)
    save_snap("01a_title_wrap.png")
    assert thumb_position() == 134
    tap(RETRO_JOYPAD_GEN_A, wait=10)
    settings = save_snap("01c_settings.png")
    tap(RETRO_JOYPAD_RIGHT, wait=10)
    assert save_snap("01d_settings_theme.png") != settings
    tap(RETRO_JOYPAD_UP)
    tap(RETRO_JOYPAD_UP)
    tap(RETRO_JOYPAD_GEN_A)
    save_snap("01e_settings_reset.png")
    tap(RETRO_JOYPAD_GEN_A, wait=10)
    tap(RETRO_JOYPAD_DOWN)
    tap(RETRO_JOYPAD_DOWN, wait=10)
    restored = save_snap("01f_settings_defaults.png")
    assert restored[320 * 80 * 3:] == settings[320 * 80 * 3:]
    tap(RETRO_JOYPAD_GEN_B, wait=8)
    tap(RETRO_JOYPAD_DOWN, wait=8)
    assert thumb_position() == 96
    returned = save_snap("01g_title_restored.png")
    portrait = (208, 96, 256, 144)
    before = Image.frombytes("RGB", (320, 224), f_title).crop(portrait)
    after = Image.frombytes("RGB", (320, 224), returned).crop(portrait)
    assert before == after, "Theme change corrupted the title portrait"

    def toggle_title_sound() -> None:
        tap(RETRO_JOYPAD_GEN_A, wait=10)
        tap(RETRO_JOYPAD_UP)
        tap(RETRO_JOYPAD_UP)
        tap(RETRO_JOYPAD_RIGHT, wait=10)
        tap(RETRO_JOYPAD_GEN_B, wait=10)

    # Reboot with muted SRAM. Only the startup chime should be audible.
    toggle_title_sound()
    lib.retro_reset()
    run_frames(12)
    state["audio_peak"] = 0
    run_frames(68)
    assert state["audio_peak"] > 500, "Muted save suppressed the startup chime"
    tap(RETRO_JOYPAD_START, wait=65)
    state["audio_peak"] = 0
    run_frames(30)
    assert state["audio_peak"] < 100, "Muted title music played after the splash"
    toggle_title_sound()

    # 2. Start match -> VS splash (112x112 Lilith portrait), then enter Board on Theme 3: VERMILION
    tap(RETRO_JOYPAD_START, wait=55)
    f_vs = save_snap("01b_vs_screen.png")
    assert f_vs != f_title, "Did not transition from Title to VS Screen!"
    tap(RETRO_JOYPAD_START, wait=40)
    f_board = save_snap("02_theme_vermilion.png")
    assert f_board != f_vs, "Did not transition from VS Screen to Board!"

    center = Image.frombytes("RGB", (320, 224), f_board).crop((88, 88, 136, 136))
    assert len(center.getcolors()) >= 4, "Opening discs are missing"

    # 3. Coach Hint (Gen C) -> capture sparkle + COACH!
    tap(RETRO_JOYPAD_GEN_C, wait=24)
    f_coach = save_snap("03_coach_hint.png")
    assert f_coach != f_board, "Coach hint did not appear!"

    # 4. Place disc (Gen A) -> wait for CPU turn
    run_frames(3, {RETRO_JOYPAD_GEN_A})
    run_frames(85)
    f_ai = save_snap("04_after_ai_turn.png")
    assert f_ai != f_coach, "CPU did not complete its turn!"

    # 4b. Pause -> switch BGM from BOSSA 115 to SWING 150, capture & resume
    tap(RETRO_JOYPAD_START, wait=6)
    tap(RETRO_JOYPAD_DOWN, wait=3)
    tap(RETRO_JOYPAD_DOWN, wait=3)
    tap(RETRO_JOYPAD_DOWN, wait=3)
    tap(RETRO_JOYPAD_DOWN, wait=3)
    tap(RETRO_JOYPAD_RIGHT, wait=12)
    save_snap("04b_pause_bgm.png")
    tap(RETRO_JOYPAD_START, wait=8)

    # 5. Pause -> switch Theme to PEACOCK (Wada #286), resume & capture
    tap(RETRO_JOYPAD_START, wait=4)
    tap(RETRO_JOYPAD_DOWN, wait=3)
    tap(RETRO_JOYPAD_DOWN, wait=3)
    tap(RETRO_JOYPAD_DOWN, wait=3)
    tap(RETRO_JOYPAD_RIGHT, wait=4)
    tap(RETRO_JOYPAD_START, wait=6)
    f_peacock = save_snap("05_theme_peacock.png")

    # 6. Pause -> switch Theme to KYOTO ZEN (Wada #243), resume & capture
    tap(RETRO_JOYPAD_START, wait=4)
    tap(RETRO_JOYPAD_DOWN, wait=3)
    tap(RETRO_JOYPAD_DOWN, wait=3)
    tap(RETRO_JOYPAD_DOWN, wait=3)
    tap(RETRO_JOYPAD_RIGHT, wait=4)
    tap(RETRO_JOYPAD_START, wait=6)
    f_kyoto = save_snap("06_theme_kyoto.png")
    assert f_kyoto != f_peacock, "Kyoto Zen theme did not apply!"

    # 7. Pause -> switch Theme to MIDNIGHT (Wada #344), resume & capture
    tap(RETRO_JOYPAD_START, wait=4)
    tap(RETRO_JOYPAD_DOWN, wait=3)
    tap(RETRO_JOYPAD_DOWN, wait=3)
    tap(RETRO_JOYPAD_DOWN, wait=3)
    tap(RETRO_JOYPAD_RIGHT, wait=4)
    tap(RETRO_JOYPAD_START, wait=6)
    f_midnight = save_snap("07_theme_midnight.png")
    assert f_midnight != f_kyoto, "Midnight theme did not apply!"

    # 8. Return to Title (Start -> Up x1 -> Gen A), switch Mode to PUZZLES (Right x2), start Puzzle 0
    tap(RETRO_JOYPAD_START, wait=6)
    tap(RETRO_JOYPAD_UP, wait=4)
    tap(RETRO_JOYPAD_GEN_A, wait=40)
    tap(RETRO_JOYPAD_RIGHT, wait=4)
    tap(RETRO_JOYPAD_RIGHT, wait=4)
    tap(RETRO_JOYPAD_START, wait=40)
    f_puz_start = save_snap("08_puzzle_mode.png")

    # 8b. Solve Puzzle 0 (CORNER TRAP: move cursor from D3 to A1, press Gen A)
    tap(RETRO_JOYPAD_UP, wait=3)
    tap(RETRO_JOYPAD_UP, wait=3)
    tap(RETRO_JOYPAD_LEFT, wait=3)
    tap(RETRO_JOYPAD_LEFT, wait=3)
    tap(RETRO_JOYPAD_LEFT, wait=3)
    run_frames(3, {RETRO_JOYPAD_GEN_A})
    run_frames(95)
    f_puz_solved = save_snap("08b_puzzle_solved.png")
    assert f_puz_solved != f_puz_start, "Puzzle 0 did not complete!"

    # 8c. Save replay bookmark (Down), enter Replay (Gen C), analyze move (Gen C), return to Title (Gen B)
    tap(RETRO_JOYPAD_DOWN, wait=6)
    tap(RETRO_JOYPAD_GEN_C, wait=55)
    tap(RETRO_JOYPAD_LEFT, wait=6)
    tap(RETRO_JOYPAD_GEN_C, wait=40)
    f_replay = save_snap("08c_replay.png")
    assert f_replay != f_puz_solved, "Did not enter Instant Replay from Puzzle Game Over!"
    tap(RETRO_JOYPAD_GEN_B, wait=55)

    # 9. Title (at PUZZLES) -> ARCADE (Right x1) -> skip VS -> activate SHIELD on E4 (Gen C)
    tap(RETRO_JOYPAD_RIGHT, wait=4)
    tap(RETRO_JOYPAD_START, wait=55)
    tap(RETRO_JOYPAD_START, wait=40)
    tap(RETRO_JOYPAD_RIGHT, wait=3)
    tap(RETRO_JOYPAD_DOWN, wait=3)
    tap(RETRO_JOYPAD_GEN_C, wait=6)
    save_snap("09_arcade_mode.png")

    # Swap D4 to trigger a startled look followed by a focused expression.
    tap(RETRO_JOYPAD_START, wait=8)
    tap(RETRO_JOYPAD_UP, wait=5)
    tap(RETRO_JOYPAD_GEN_A, wait=55)
    tap(RETRO_JOYPAD_GEN_A, wait=10)
    tap(RETRO_JOYPAD_DOWN)
    tap(RETRO_JOYPAD_DOWN)
    tap(RETRO_JOYPAD_RIGHT)
    tap(RETRO_JOYPAD_START, wait=55)
    tap(RETRO_JOYPAD_START, wait=40)
    tap(RETRO_JOYPAD_DOWN)
    tap(RETRO_JOYPAD_GEN_C, wait=6)
    surprised = save_snap("09b_surprised.png")
    run_frames(32)
    focused = save_snap("09c_focused.png")
    hud_face = (240, 96, 288, 144)
    assert (Image.frombytes("RGB", (320, 224), surprised).crop(hud_face) !=
            Image.frombytes("RGB", (320, 224), focused).crop(hud_face)), "Rival did not react"

    # 10. Return to Title -> GALLERY (Right x3 from ARCADE) -> capture 112x112 portrait gallery
    tap(RETRO_JOYPAD_START, wait=6)
    tap(RETRO_JOYPAD_UP, wait=4)
    tap(RETRO_JOYPAD_GEN_A, wait=55)
    for _ in range(3):
        tap(RETRO_JOYPAD_RIGHT, wait=4)
    tap(RETRO_JOYPAD_START, wait=55)
    save_snap("10_gallery.png")

    # 11. Back to Title (Gen B) -> JUKEBOX (Right x1 from GALLERY) -> test BLITZ RUSH + SFX
    tap(RETRO_JOYPAD_GEN_B, wait=55)
    tap(RETRO_JOYPAD_RIGHT, wait=4)
    tap(RETRO_JOYPAD_START, wait=55)
    for _ in range(4):
        tap(RETRO_JOYPAD_RIGHT, wait=6)
    tap(RETRO_JOYPAD_DOWN, wait=4)
    tap(RETRO_JOYPAD_GEN_A, wait=8)
    save_snap("11_jukebox.png")

    # 12. Back to Title -> SAVE DATA (Right x1 from JUKEBOX) -> Save Data Manager & 2-step Reset prompt
    tap(RETRO_JOYPAD_GEN_B, wait=55)
    tap(RETRO_JOYPAD_RIGHT, wait=4)
    tap(RETRO_JOYPAD_START, wait=55)
    save_snap("12_savedata.png")
    tap(RETRO_JOYPAD_DOWN, wait=4)
    tap(RETRO_JOYPAD_DOWN, wait=4)
    tap(RETRO_JOYPAD_DOWN, wait=4)
    tap(RETRO_JOYPAD_GEN_A, wait=6)
    save_snap("12b_reset_confirm.png")
    tap(RETRO_JOYPAD_GEN_B, wait=4)
    tap(RETRO_JOYPAD_GEN_B, wait=55)

    # 13. Mid-Match Suspend & Resume: wrap to 1P FREE -> play 1 move -> Pause -> SAVE & QUIT -> CONTINUE -> Resume
    for _ in range(8):
        tap(RETRO_JOYPAD_RIGHT, wait=4)
    tap(RETRO_JOYPAD_START, wait=55)
    tap(RETRO_JOYPAD_START, wait=55)
    run_frames(3, {RETRO_JOYPAD_GEN_A})
    run_frames(85)
    tap(RETRO_JOYPAD_START, wait=6)
    tap(RETRO_JOYPAD_UP, wait=3)
    tap(RETRO_JOYPAD_UP, wait=3)
    tap(RETRO_JOYPAD_GEN_A, wait=55)
    f_cont = save_snap("13_title_continue.png")
    assert thumb_position(16) == 118
    tap(RETRO_JOYPAD_START, wait=55)
    f_resumed = save_snap("13b_resumed_match.png")
    assert f_resumed != f_cont, "Did not resume suspended match from CONTINUE!"

    # 13c. Play a move via Coach snap (Gen C x2 -> Gen A) after resume, then Undo (Gen B)
    tap(RETRO_JOYPAD_GEN_C, wait=35)
    tap(RETRO_JOYPAD_GEN_C, wait=8)
    run_frames(3, {RETRO_JOYPAD_GEN_A})
    run_frames(85)
    f_resumed_move = save_snap("13c_resumed_move.png")
    assert f_resumed_move != f_resumed, "Did not play move after resuming match!"

    tap(RETRO_JOYPAD_GEN_B, wait=12)
    f_after_undo = save_snap("13d_after_undo.png")
    assert f_after_undo != f_resumed_move, "Undo did not update board after move!"

    def score_pixels(frame: bytes) -> bytes:
        width = state["width"]
        return b"".join(frame[(y * width + 288) * 3:(y * width + 304) * 3]
                        for y in (*range(32, 48), *range(56, 72)))

    assert score_pixels(f_after_undo) == score_pixels(f_resumed), "Undo did not restore scores"
    assert score_pixels(f_resumed_move) != score_pixels(f_resumed), "Scores never changed"

    def quit_match() -> None:
        tap(RETRO_JOYPAD_START, wait=8)
        tap(RETRO_JOYPAD_UP, wait=5)
        tap(RETRO_JOYPAD_GEN_A, wait=55)

    quit_match()
    # After Black plays D3, only the second pad may answer with C3.
    for _ in range(4):
        tap(RETRO_JOYPAD_DOWN)
    tap(RETRO_JOYPAD_START, wait=55)
    tap(RETRO_JOYPAD_GEN_A, wait=45)
    black = score_pixels(save_snap("13e_black.png"))
    tap(RETRO_JOYPAD_LEFT)
    tap(RETRO_JOYPAD_GEN_A, wait=45)
    assert score_pixels(state["frame_rgb"]) == black, "First pad played for White"
    state["port"] = 1
    tap(RETRO_JOYPAD_LEFT)
    tap(RETRO_JOYPAD_GEN_A, wait=45)
    assert score_pixels(save_snap("13f_white.png")) != black, "Second pad failed to move"
    state["port"] = 0
    quit_match()
    for _ in range(4):
        tap(RETRO_JOYPAD_UP)
    tap(RETRO_JOYPAD_GEN_A, wait=12)
    save_snap("14_setup.png")
    tap(RETRO_JOYPAD_GEN_B, wait=8)
    tap(RETRO_JOYPAD_UP, wait=8)
    tap(RETRO_JOYPAD_UP, wait=8)
    tap(RETRO_JOYPAD_GEN_A, wait=12)
    save_snap("15_custom.png")
    tap(RETRO_JOYPAD_GEN_B, wait=8)
    challenge_frames = set()
    for mode in ("campaign", "boss", "rush", "survival", "blitz"):
        tap(RETRO_JOYPAD_UP, wait=8)
        tap(RETRO_JOYPAD_START, wait=55)
        if mode != "rush":
            if mode == "campaign":
                save_snap("16_chapter.png")
            tap(RETRO_JOYPAD_START, wait=45)
        challenge_frames.add(save_snap(f"17_{mode}.png"))
        quit_match()
    assert len(challenge_frames) == 5, "Challenge screens did not change"

    assert state["audio_nonzero"] > 0, "No non-zero YM2612/PSG audio received from libretro core!"
    assert state["audio_peak"] > 500, f"Audio peak too low: {state['audio_peak']}"
    assert len(state[
                   "audio_unique"]) > 100, f"Audio sample diversity too low: {len(state['audio_unique'])}"

    lib.retro_unload_game()
    lib.retro_deinit()
    print(
        f"Turbo Reversi Genesis PASSED! Snapshots in {OUT_DIR}, "
        f"audio_nonzero={state['audio_nonzero']}, peak={state['audio_peak']}, "
        f"unique_samples={len(state['audio_unique'])}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
