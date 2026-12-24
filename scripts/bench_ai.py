"""Collect the benchmark ROM's untimed setup and timed search results separately."""

import csv
import ctypes
import re
import struct
from pathlib import Path
from statistics import mean

SAMPLES = 36
SYSTEM_RAM = 2


def read_results(lib: ctypes.CDLL, output: Path) -> None:
    symbols = (output / "out/symbol.txt").read_text()
    symbol = re.search(r"^([0-9a-fA-F]+)\s+\w\s+aiBench$", symbols, re.MULTILINE)
    if not symbol:
        raise RuntimeError("Missing aiBench symbol in benchmark ROM")
    offset = int(symbol[1], 16) & 0xffff
    lib.retro_get_memory_data.restype = ctypes.c_void_p
    lib.retro_get_memory_size.restype = ctypes.c_size_t
    ram = lib.retro_get_memory_data(SYSTEM_RAM)
    size = 4 + SAMPLES * 12
    if not ram or offset + size > lib.retro_get_memory_size(SYSTEM_RAM):
        raise RuntimeError("Benchmark requires Genesis Plus GX system RAM access")
    if lib.retro_get_region() != 0:
        raise RuntimeError("Use NTSC timing for comparable results")

    for frame in range(30000):
        lib.retro_run()
        if frame % 30:
            continue
        data = ctypes.string_at(ram + offset, size)
        # Genesis Plus GX exposes native-endian 16-bit words.
        status, count = struct.unpack_from("=HH", data)
        if status == 0xBAD:
            raise RuntimeError(f"Illegal move or modified board at sample {count}")
        if status == 0xA1B0 and count == SAMPLES:
            break
    else:
        raise RuntimeError(f"Timed out after {count}/{SAMPLES} searches")

    rows = list(struct.iter_unpack("=6H", data[4:]))
    with (output / "ai.csv").open("w", newline="") as stream:
        writer = csv.writer(stream)
        writer.writerow(["game", "empty", "legal", "level", "move", "frames"])
        writer.writerows(rows)
    lines = ["| Empty squares | Level | Mean frames | Max frames | Mean ms (60 Hz) |",
             "|---:|---:|---:|---:|---:|"]
    for empty in (32, 12, 10):
        for level in range(1 if empty == 32 else 4, 6):
            times = [r[5] for r in rows if r[1] == empty and r[3] == level]
            if len(times) != 4:
                raise RuntimeError("Unexpected benchmark sample counts")
            avg = mean(times)
            lines.append(f"| {empty} | {level} | {avg:.2f} | {max(times)} | {avg * 1000 / 60:.1f} |")
    summary = "\n".join(lines) + "\n"
    (output / "ai.md").write_text(summary)
    print(summary)
