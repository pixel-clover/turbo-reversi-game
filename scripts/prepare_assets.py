#!/usr/bin/env python3
"""Generate 16-bit 4bpp indexed PNG assets with exact 9-bit Mega Drive palettes."""

from __future__ import annotations

from pathlib import Path

from PIL import Image, ImageDraw, ImageEnhance, ImageFilter

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "res" / "gen"

# Custom 16-bit 8x8 parlor/arcade bitmap font (ASCII 32..127).
# Each glyph is 7 columns x 7 rows (or 8 rows for descenders), shaded with:
#   index 15 (top 3 rows), index 14 (lower rows), index 13 (1px bottom-right shadow).
FONT_GLYPHS: dict[int, list[str]] = {
    32: [".......", ".......", ".......", ".......", ".......", ".......", "......."],  # ' '
    33: ["..##...", "..##...", "..##...", "..##...", ".......", "..##...", "..##..."],  # '!'
    34: [".##.##.", ".##.##.", ".#..#..", ".......", ".......", ".......", "......."],  # '"'
    35: [".#..#..", "#######", ".#..#..", ".#..#..", "#######", ".#..#..", "......."],  # '#'
    36: ["..#....", ".#####.", "#.#....", ".####..", "..#..#.", "#####..", "..#...."],  # '$'
    37: ["##...#.", "##..#..", "...#...", "..#....", ".#...##", "#....##", "......."],  # '%'
    38: [".###...", "#...#..", "#..#...", ".##.#..", "#..#...", "#...##.", ".###.#."],  # '&'
    39: ["..##...", "..##...", "..#....", ".......", ".......", ".......", "......."],  # '''
    40: ["...##..", "..##...", ".##....", ".##....", ".##....", "..##...", "...##.."],  # '('
    41: ["..##...", "...##..", "....##.", "....##.", "....##.", "...##..", "..##..."],  # ')'
    42: [".......", ".#.#.#.", "..###..", "#######", "..###..", ".#.#.#.", "......."],  # '*'
    43: [".......", "...#...", "...#...", ".#####.", "...#...", "...#...", "......."],  # '+'
    44: [".......", ".......", ".......", ".......", "..##...", "..##...", ".#....."],  # ','
    45: [".......", ".......", ".......", ".#####.", ".......", ".......", "......."],  # '-'
    46: [".......", ".......", ".......", ".......", ".......", "..##...", "..##..."],  # '.'
    47: [".....#.", "....##.", "...##..", "..##...", ".##....", "#......", "......."],  # '/'
    48: [".#####.", "##...##", "##..###", "##.#.##", "###..##", "##...##", ".#####."],  # '0'
    49: ["..###..", ".####..", "...##..", "...##..", "...##..", "...##..", ".######"],  # '1'
    50: [".#####.", "##...##", "....##.", "..###..", ".##....", "##.....", "#######"],  # '2'
    51: [".#####.", "##...##", "....##.", "..####.", "....##.", "##...##", ".#####."],  # '3'
    52: ["...###.", "..####.", ".##.##.", "##..##.", "#######", "....##.", "....##."],  # '4'
    53: ["#######", "##.....", "######.", ".....##", ".....##", "##...##", ".#####."],  # '5'
    54: [".#####.", "##.....", "######.", "##...##", "##...##", "##...##", ".#####."],  # '6'
    55: ["#######", "##...##", "....##.", "...##..", "..##...", "..##...", "..##..."],  # '7'
    56: [".#####.", "##...##", "##...##", ".#####.", "##...##", "##...##", ".#####."],  # '8'
    57: [".#####.", "##...##", "##...##", ".######", ".....##", "....##.", ".####.."],  # '9'
    58: [".......", "..##...", "..##...", ".......", "..##...", "..##...", "......."],  # ':'
    59: [".......", "..##...", "..##...", ".......", "..##...", "..##...", ".#....."],  # ';'
    60: ["....##.", "...##..", "..##...", ".##....", "..##...", "...##..", "....##."],  # '<'
    61: [".......", ".......", ".#####.", ".......", ".#####.", ".......", "......."],  # '='
    62: [".##....", "..##...", "...##..", "....##.", "...##..", "..##...", ".##...."],  # '>'
    63: [".#####.", "##...##", "....##.", "...##..", "...##..", ".......", "...##.."],  # '?'
    64: [".#####.", "#.....#", "#.###.#", "#.#.#.#", "#.###..", "#......", ".#####."],  # '@'
    65: ["..###..", ".##.##.", "##...##", "##...##", "#######", "##...##", "##...##"],  # 'A'
    66: ["######.", "##...##", "##...##", "######.", "##...##", "##...##", "######."],  # 'B'
    67: [".#####.", "##...##", "##.....", "##.....", "##.....", "##...##", ".#####."],  # 'C'
    68: ["#####..", "##..##.", "##...##", "##...##", "##...##", "##..##.", "#####.."],  # 'D'
    69: ["#######", "##.....", "##.....", "######.", "##.....", "##.....", "#######"],  # 'E'
    70: ["#######", "##.....", "##.....", "######.", "##.....", "##.....", "##....."],  # 'F'
    71: [".#####.", "##...##", "##.....", "##..###", "##...##", "##...##", ".#####."],  # 'G'
    72: ["##...##", "##...##", "##...##", "#######", "##...##", "##...##", "##...##"],  # 'H'
    73: [".#####.", "..###..", "..###..", "..###..", "..###..", "..###..", ".#####."],  # 'I'
    74: ["..#####", "....##.", "....##.", "....##.", "##..##.", "##..##.", ".####.."],  # 'J'
    75: ["##...##", "##..##.", "##.##..", "####...", "##.##..", "##..##.", "##...##"],  # 'K'
    76: ["##.....", "##.....", "##.....", "##.....", "##.....", "##.....", "#######"],  # 'L'
    77: ["##...##", "###.###", "#######", "##.#.##", "##...##", "##...##", "##...##"],  # 'M'
    78: ["##...##", "###..##", "####.##", "##.####", "##..###", "##...##", "##...##"],  # 'N'
    79: [".#####.", "##...##", "##...##", "##...##", "##...##", "##...##", ".#####."],  # 'O'
    80: ["######.", "##...##", "##...##", "######.", "##.....", "##.....", "##....."],  # 'P'
    81: [".#####.", "##...##", "##...##", "##...##", "##.#.##", "##..##.", ".####.#"],  # 'Q'
    82: ["######.", "##...##", "##...##", "######.", "##.##..", "##..##.", "##...##"],  # 'R'
    83: [".#####.", "##...##", "##.....", ".#####.", ".....##", "##...##", ".#####."],  # 'S'
    84: ["#######", "...##..", "...##..", "...##..", "...##..", "...##..", "...##.."],  # 'T'
    85: ["##...##", "##...##", "##...##", "##...##", "##...##", "##...##", ".#####."],  # 'U'
    86: ["##...##", "##...##", "##...##", "##...##", ".##.##.", "..###..", "...#..."],  # 'V'
    87: ["##...##", "##...##", "##...##", "##.#.##", "#######", "###.###", "##...##"],  # 'W'
    88: ["##...##", ".##.##.", "..###..", "..###..", "..###..", ".##.##.", "##...##"],  # 'X'
    89: ["##...##", "##...##", ".##.##.", "..###..", "...##..", "...##..", "...##.."],  # 'Y'
    90: ["#######", "....##.", "...##..", "..##...", ".##....", "##.....", "#######"],  # 'Z'
    91: [".####..", ".##....", ".##....", ".##....", ".##....", ".##....", ".####.."],  # '['
    92: ["#......", ".##....", "..##...", "...##..", "....##.", ".....#.", "......."],  # '\'
    93: ["..####.", "....##.", "....##.", "....##.", "....##.", "....##.", "..####."],  # ']'
    94: ["...#...", "..###..", ".##.##.", ".......", ".......", ".......", "......."],  # '^'
    95: [".......", ".......", ".......", ".......", ".......", ".......", "#######"],  # '_'
    96: ["..#....", "...#...", ".......", ".......", ".......", ".......", "......."],  # '`'
    97: [".......", ".......", ".####..", "....##.", ".#####.", "##..##.", ".#####."],  # 'a'
    98: ["##.....", "##.....", "######.", "##...##", "##...##", "##...##", "######."],  # 'b'
    99: [".......", ".......", ".#####.", "##...##", "##.....", "##...##", ".#####."],  # 'c'
    100: [".....##", ".....##", ".######", "##...##", "##...##", "##...##", ".######"],  # 'd'
    101: [".......", ".......", ".#####.", "##...##", "#######", "##.....", ".#####."],  # 'e'
    102: ["...###.", "..##...", ".#####.", "..##...", "..##...", "..##...", "..##..."],  # 'f'
    103: [".......", ".......", ".######", "##...##", "##...##", ".######", ".....##", ".#####."],
    # 'g'
    104: ["##.....", "##.....", "######.", "##...##", "##...##", "##...##", "##...##"],  # 'h'
    105: ["..##...", ".......", ".###...", "..##...", "..##...", "..##...", ".####.."],  # 'i'
    106: ["...##..", ".......", "..###..", "...##..", "...##..", "##.##..", ".###..."],  # 'j'
    107: ["##.....", "##.....", "##..##.", "##.##..", "####...", "##.##..", "##..##."],  # 'k'
    108: [".###...", "..##...", "..##...", "..##...", "..##...", "..##...", ".####.."],  # 'l'
    109: [".......", ".......", "######.", "##.#.##", "##.#.##", "##.#.##", "##...##"],  # 'm'
    110: [".......", ".......", "######.", "##...##", "##...##", "##...##", "##...##"],  # 'n'
    111: [".......", ".......", ".#####.", "##...##", "##...##", "##...##", ".#####."],  # 'o'
    112: [".......", ".......", "######.", "##...##", "##...##", "######.", "##.....", "##....."],
    # 'p'
    113: [".......", ".......", ".######", "##...##", "##...##", ".######", ".....##", ".....##"],
    # 'q'
    114: [".......", ".......", "##.###.", "###..##", "##.....", "##.....", "##....."],  # 'r'
    115: [".......", ".......", ".#####.", "##.....", ".#####.", ".....##", "######."],  # 's'
    116: ["..##...", "..##...", ".#####.", "..##...", "..##...", "..##.#.", "...##.."],  # 't'
    117: [".......", ".......", "##...##", "##...##", "##...##", "##..###", ".###.##"],  # 'u'
    118: [".......", ".......", "##...##", "##...##", ".##.##.", "..###..", "...#..."],  # 'v'
    119: [".......", ".......", "##...##", "##.#.##", "#######", "#######", ".##.##."],  # 'w'
    120: [".......", ".......", "##...##", ".##.##.", "..###..", ".##.##.", "##...##"],  # 'x'
    121: [".......", ".......", "##...##", "##...##", ".######", ".....##", ".#####."],  # 'y'
    122: [".......", ".......", "#######", "...##..", "..##...", ".##....", "#######"],  # 'z'
    123: ["...###.", "..##...", "..##...", ".##....", "..##...", "..##...", "...###."],  # '{'
    124: ["...#...", "...#...", "...#...", ".......", "...#...", "...#...", "...#..."],  # '|'
    125: [".###...", "...##..", "...##..", "....##.", "...##..", "...##..", ".###..."],  # '}'
    126: [".......", ".##..#.", "#..##..", ".......", ".......", ".......", "......."],  # '~'
    127: ["..###..", ".#####.", "#######", ".#####.", "..###..", ".......", "......."],  # diamond
}


def make_indexed(w: int, h: int, palette_rgb: list[tuple[int, int, int]]) -> Image.Image:
    assert len(palette_rgb) == 16
    out = Image.new("P", (w, h), 0)
    flat: list[int] = []
    for r, g, b in palette_rgb:
        flat.extend([r, g, b])
    while len(flat) < 256 * 3:
        flat.extend([0, 0, 0])
    out.putpalette(flat)
    return out


def to_indexed_exact(img: Image.Image, palette_rgb: list[tuple[int, int, int]],
                     transparent_zero: bool = True) -> Image.Image:
    rgba = img.convert("RGBA")
    w, h = rgba.size
    out = make_indexed(w, h, palette_rgb)
    start_i = 1 if transparent_zero else 0
    src = rgba.load()
    dst = out.load()
    for y in range(h):
        for x in range(w):
            r, g, b, a = src[x, y]
            if transparent_zero and a < 128:
                dst[x, y] = 0
                continue
            best_i = start_i
            best_d = 1 << 30
            for i in range(start_i, 16):
                pr, pg, pb = palette_rgb[i]
                d = (r - pr) ** 2 + (g - pg) ** 2 + (b - pb) ** 2
                if d < best_d:
                    best_d = d
                    best_i = i
            dst[x, y] = best_i
    return out


# Exact 9-bit Mega Drive colors for Theme 0 (PEACOCK — Sanzo Wada #286)
PAL0 = [
    (36, 0, 36),  # 0: deep plum-indigo shadow
    (36, 36, 73),  # 1: deep Violet Blue
    (73, 73, 109),  # 2: Violet Blue damask
    (36, 36, 36),  # 3: dark recessed HUD slate
    (73, 36, 0),  # 4: Burnt Sienna dark
    (182, 73, 36),  # 5: Burnt Sienna mid
    (219, 109, 36),  # 6: Burnt Sienna highlight
    (0, 73, 73),  # 7: Peacock Blue dark
    (0, 109, 109),  # 8: Peacock Blue mid
    (0, 146, 146),  # 9: Peacock Blue light
    (219, 146, 0),  # 10: Orange Yellow brass
    (255, 182, 36),  # 11: Orange Yellow gold
    (146, 146, 182),  # 12: cool silver / disc mid
    (0, 0, 0),  # 13: pure black / font drop shadow
    (182, 182, 182),  # 14: pearl lower shade (font gradient bottom)
    (255, 255, 219),  # 15: warm ivory (font gradient top)
]

PAL1 = [
    (0, 73, 73),  # 0: Peacock Blue dark / grid
    (0, 109, 109),  # 1: Peacock Blue shadow bevel
    (0, 146, 146),  # 2: Peacock Blue mid
    (36, 182, 182),  # 3: Peacock Blue light
    (146, 255, 219),  # 4: seafoam legal-move ring
    (0, 36, 36),  # 5: cast felt shadow
    (0, 0, 36),  # 6: obsidian outline / rim
    (36, 36, 73),  # 7: obsidian body
    (73, 73, 109),  # 8: obsidian mid
    (146, 146, 182),  # 9: obsidian specular
    (109, 109, 146),  # 10: pearl outline / rim
    (182, 182, 219),  # 11: pearl shadow
    (219, 219, 219),  # 12: pearl body
    (255, 255, 255),  # 13: pearl specular
    (219, 73, 36),  # 14: ruby last-move gem
    (255, 219, 73),  # 15: gold last-move glint
]

# Sprite PAL2 + Alert Coral Font (13=shadow, 14=coral bottom, 15=coral top)
PAL2 = [
    (0, 0, 0),  # 0: transparent
    (0, 0, 36),  # 1: obsidian outline
    (36, 36, 73),  # 2: obsidian body
    (73, 73, 109),  # 3: obsidian mid
    (146, 146, 182),  # 4: obsidian specular
    (109, 109, 146),  # 5: pearl outline
    (182, 182, 219),  # 6: pearl shadow
    (219, 219, 219),  # 7: pearl body
    (255, 255, 255),  # 8: pearl specular
    (219, 146, 0),  # 9: cursor amber
    (255, 182, 36),  # 10: cursor gold
    (255, 219, 109),  # 11: cursor bright glint
    (0, 36, 36),  # 12: disc cast shadow
    (0, 0, 0),  # 13: alert font drop shadow
    (219, 73, 73),  # 14: alert coral bottom shade
    (255, 146, 109),  # 15: alert coral top highlight
]

# Dialog Box PAL3 + Orange Yellow Gold Font (13=shadow, 14=gold bottom, 15=gold top)
PAL3 = [
    (36, 0, 36),  # 0: deep plum shadow
    (36, 36, 73),  # 1: midnight velvet fill
    (73, 73, 109),  # 2: damask accent
    (73, 36, 0),  # 3: Burnt Sienna dark
    (182, 73, 36),  # 4: Burnt Sienna mid
    (219, 109, 36),  # 5: Burnt Sienna highlight
    (219, 146, 0),  # 6: brass trim
    (255, 182, 36),  # 7: gold corner stud
    (0, 0, 0),  # 8: unused
    (0, 0, 0),  # 9: unused
    (0, 0, 0),  # 10: unused
    (0, 0, 0),  # 11: unused
    (0, 0, 0),  # 12: unused
    (0, 0, 0),  # 13: gold font drop shadow
    (219, 146, 0),  # 14: gold font bottom shade
    (255, 219, 73),  # 15: gold font top highlight
]

MINI_GLYPHS: dict[str, list[str]] = {
    "A": ["01110", "10001", "11111", "10001", "10001"],
    "B": ["11110", "10001", "11110", "10001", "11110"],
    "C": ["01111", "10000", "10000", "10000", "01111"],
    "D": ["11110", "10001", "10001", "10001", "11110"],
    "E": ["11111", "10000", "11110", "10000", "11111"],
    "F": ["11111", "10000", "11110", "10000", "10000"],
    "G": ["01111", "10000", "10011", "10001", "01110"],
    "H": ["10001", "10001", "11111", "10001", "10001"],
    "1": ["00100", "01100", "00100", "00100", "01110"],
    "2": ["01110", "10001", "00110", "01000", "11111"],
    "3": ["11110", "00001", "01110", "00001", "11110"],
    "4": ["10010", "10010", "11111", "00010", "00010"],
    "5": ["11111", "10000", "11110", "00001", "11110"],
    "6": ["01111", "10000", "11110", "10001", "01110"],
    "7": ["11111", "00001", "00010", "00100", "00100"],
    "8": ["01110", "10001", "01110", "10001", "01110"],
}

# Sculpted 11x11 beveled arcade glyphs for "TURBO"
TURBO_GLYPHS: dict[str, list[str]] = {
    "T": [
        "###########",
        "###########",
        "....###....",
        "....###....",
        "....###....",
        "....###....",
        "....###....",
        "....###....",
        "....###....",
        "...#####...",
        "...#####...",
    ],
    "U": [
        "####...####",
        ".###...###.",
        ".###...###.",
        ".###...###.",
        ".###...###.",
        ".###...###.",
        ".###...###.",
        ".###...###.",
        ".###...###.",
        ".#########.",
        "..#######..",
    ],
    "R": [
        "########...",
        "#########..",
        ".###...###.",
        ".###...###.",
        ".###..###..",
        "########...",
        "######.....",
        ".###.###...",
        ".###..###..",
        "####...###.",
        "####....###",
    ],
    "B": [
        "########...",
        "#########..",
        ".###...###.",
        ".###...###.",
        ".#######...",
        ".#######...",
        ".###...###.",
        ".###...###.",
        ".###...###.",
        "#########..",
        "########...",
    ],
    "O": [
        "..#######..",
        ".#########.",
        "###.....###",
        "###.....###",
        "###.....###",
        "###.....###",
        "###.....###",
        "###.....###",
        "###.....###",
        ".#########.",
        "..#######..",
    ],
}

# Sculpted 18x18 beveled 16-bit serif pixel-art glyphs for the "REVERSI" title banner
TITLE_GLYPHS: dict[str, list[str]] = {
    "R": [
        "##############....",
        "################..",
        ".####........####.",
        ".####.........####",
        ".####.........####",
        ".####.........####",
        ".####........####.",
        ".###############..",
        ".###########......",
        ".####...#####.....",
        ".####....#####....",
        ".####.....#####...",
        ".####......#####..",
        ".####.......#####.",
        ".####........#####",
        ".####.........####",
        "######........####",
        "######.......#####",
    ],
    "E": [
        "##################",
        "##################",
        ".#####............",
        ".#####............",
        ".#####............",
        ".#####............",
        ".#####............",
        ".#############....",
        ".#############....",
        ".#####............",
        ".#####............",
        ".#####............",
        ".#####............",
        ".#####............",
        ".#####............",
        ".#####...........#",
        "##################",
        "##################",
    ],
    "V": [
        "######......######",
        "######......######",
        ".####........####.",
        ".####........####.",
        "..####......####..",
        "..####......####..",
        "...####....####...",
        "...####....####...",
        "....####..####....",
        "....####..####....",
        "....####..####....",
        ".....########.....",
        ".....########.....",
        "......######......",
        "......######......",
        ".......####.......",
        ".......####.......",
        "........##........",
    ],
    "S": [
        "...#############..",
        ".################.",
        "#####........#####",
        "####..........####",
        "####..............",
        ".#####............",
        "..########........",
        "....##########....",
        "........##########",
        ".............#####",
        "..............####",
        "..............####",
        "..............####",
        "####..........####",
        "####..........####",
        "#####........#####",
        ".################.",
        "..##############..",
    ],
    "I": [
        "...############...",
        "...############...",
        "......######......",
        "......######......",
        "......######......",
        "......######......",
        "......######......",
        "......######......",
        "......######......",
        "......######......",
        "......######......",
        "......######......",
        "......######......",
        "......######......",
        "......######......",
        "......######......",
        "...############...",
        "...############...",
    ],
}


def draw_mini_glyph(d: ImageDraw.ImageDraw, ch: str, x0: int, y0: int, fg: tuple[int, int, int],
                    sh: tuple[int, int, int]) -> None:
    rows = MINI_GLYPHS[ch]
    for ry, row in enumerate(rows):
        for rx, bit in enumerate(row):
            if bit == "1":
                d.point((x0 + rx + 1, y0 + ry + 1), fill=sh)
    for ry, row in enumerate(rows):
        for rx, bit in enumerate(row):
            if bit == "1":
                d.point((x0 + rx, y0 + ry), fill=fg)


def draw_damask_backdrop(img: Image.Image) -> ImageDraw.ImageDraw:
    d = ImageDraw.Draw(img)
    d.rectangle([0, 0, 319, 223], fill=PAL0[1])
    # Rich 16x16 Victorian diamond-trellis damask brocade (tile-friendly!)
    for y in range(0, 224, 16):
        for x in range(0, 320, 16):
            cx, cy = x + 8, y + 8
            # Outer diamond trellis in PAL0[2]
            for d_i in range(1, 6):
                d.point([(cx - d_i, cy - 6 + d_i), (cx + d_i, cy - 6 + d_i),
                         (cx - d_i, cy + 6 - d_i), (cx + d_i, cy + 6 - d_i)], fill=PAL0[2])
            # Inner floret
            d.point([(cx, cy - 2), (cx, cy + 2), (cx - 2, cy), (cx + 2, cy)], fill=PAL0[2])
            d.point((cx, cy), fill=PAL0[0])
            # Corner filigree pips
            d.point([(x, y), (x + 1, y), (x, y + 1)], fill=PAL0[0])
            d.point([(x + 15, y), (x, y + 15)], fill=PAL0[0])
    return d


def build_damask_tile() -> None:
    """Export 16x16 repeating damask brocade tile (4 tiles) on PAL0."""
    img = Image.new("RGBA", (16, 16), (*PAL0[1], 255))
    d = ImageDraw.Draw(img)
    cx, cy = 8, 8
    for d_i in range(1, 6):
        d.point([(cx - d_i, cy - 6 + d_i), (cx + d_i, cy - 6 + d_i),
                 (cx - d_i, cy + 6 - d_i), (cx + d_i, cy + 6 - d_i)], fill=PAL0[2])
    d.point([(cx, cy - 2), (cx, cy + 2), (cx - 2, cy), (cx + 2, cy)], fill=PAL0[2])
    d.point((cx, cy), fill=PAL0[0])
    d.point([(0, 0), (1, 0), (0, 1), (15, 0), (0, 15)], fill=PAL0[0])
    to_indexed_exact(img, PAL0, transparent_zero=False).save(OUT / "damask_bg.png")


def draw_bevel_box(
    d: ImageDraw.ImageDraw,
    x0: int,
    y0: int,
    x1: int,
    y1: int,
    fill: tuple[int, int, int],
    hi: tuple[int, int, int],
    lo: tuple[int, int, int],
    border: tuple[int, int, int],
) -> None:
    d.rectangle([x0, y0, x1, y1], fill=fill, outline=border)
    d.line([x0 + 1, y0 + 1, x1 - 1, y0 + 1], fill=hi)
    d.line([x0 + 1, y0 + 1, x0 + 1, y1 - 1], fill=hi)
    d.line([x0 + 1, y1 - 1, x1 - 1, y1 - 1], fill=lo)
    d.line([x1 - 1, y0 + 1, x1 - 1, y1 - 1], fill=lo)


def draw_mini_hud_disc(d: ImageDraw.ImageDraw, cx: int, cy: int, is_white: bool) -> None:
    r = 4
    d.ellipse([cx - r + 1, cy - r + 1, cx + r + 1, cy + r + 1], fill=PAL0[13])
    if is_white:
        d.ellipse([cx - r, cy - r, cx + r, cy + r], fill=PAL0[14], outline=PAL0[13])
        d.ellipse([cx - r + 1, cy - r + 1, cx + r - 1, cy + r - 1], fill=PAL0[15])
    else:
        d.ellipse([cx - r, cy - r, cx + r, cy + r], fill=PAL0[3], outline=PAL0[13])
        d.point([(cx - 2, cy - 2), (cx - 1, cy - 2), (cx - 2, cy - 1)], fill=PAL0[12])


def build_bg_table() -> None:
    img = Image.new("RGBA", (320, 224), (*PAL0[1], 255))
    d = draw_damask_backdrop(img)

    # Cast drop shadows for board & HUD plaque
    d.rectangle([10, 10, 217, 217], fill=PAL0[0])
    d.rectangle([220, 10, 317, 217], fill=PAL0[0])

    # Carved mahogany board frame (8..215, 8..215) -> tiles (1,1)..(26,26)
    draw_bevel_box(d, 8, 8, 215, 215, PAL0[5], PAL0[6], PAL0[4], PAL0[13])
    # Layered horizontal & vertical wood-grain highlights/shadows (clear of A..H / 1..8)
    for x in range(18, 206, 20):
        d.line([x, 211, x + 10, 211], fill=PAL0[4])
        d.line([x + 2, 213, x + 11, 213], fill=PAL0[6])
    for y in range(18, 206, 20):
        d.line([211, y, 211, y + 9], fill=PAL0[4])
        d.line([213, y + 2, 213, y + 10], fill=PAL0[6])
    for i in range(7):
        gx = 16 + i * 24 + 17
        gy = 16 + i * 24 + 17
        d.line([gx, 10, gx + 6, 10], fill=PAL0[4])
        d.line([gx + 1, 12, gx + 7, 12], fill=PAL0[6])
        d.line([10, gy, 10, gy + 6], fill=PAL0[4])
        d.line([12, gy + 1, 12, gy + 7], fill=PAL0[6])
    # Inner dark-emerald felt well (16..207, 16..207) with double-bevel brass trim
    d.rectangle([14, 14, 209, 209], outline=PAL0[10])
    d.rectangle([15, 15, 208, 208], fill=PAL0[7], outline=PAL0[4])

    # Ornate 5x5 embossed brass corner rosettes
    for sx, sy in [(9, 9), (210, 9), (9, 210), (210, 210)]:
        d.rectangle([sx, sy, sx + 4, sy + 4], fill=PAL0[4], outline=PAL0[13])
        d.rectangle([sx + 1, sy + 1, sx + 3, sy + 3], fill=PAL0[10])
        d.point((sx + 2, sy + 2), fill=PAL0[11])

    # Drop-shadowed gold A..H & 1..8 coordinates
    for i in range(8):
        draw_mini_glyph(d, chr(ord("A") + i), 16 + i * 24 + 9, 9, PAL0[11], PAL0[4])
        draw_mini_glyph(d, str(i + 1), 9, 16 + i * 24 + 9, PAL0[11], PAL0[4])

    # Right-side tournament scoreboard plaque (218..315, 8..215)
    draw_bevel_box(d, 218, 8, 315, 215, PAL0[5], PAL0[6], PAL0[4], PAL0[13])
    d.rectangle([221, 11, 312, 212], fill=PAL0[3], outline=PAL0[10])
    # Recessed header well (row 2)
    d.rectangle([223, 13, 310, 26], fill=PAL0[1], outline=PAL0[10])
    # Compact score bays with subtle inner bevel (Black rows 4-5, White rows 7-8)
    d.rectangle([223, 29, 310, 49], fill=PAL0[1], outline=PAL0[4])
    d.line([224, 30, 309, 30], fill=PAL0[0])
    d.rectangle([223, 52, 310, 72], fill=PAL0[1], outline=PAL0[4])
    d.line([224, 53, 309, 53], fill=PAL0[0])
    draw_mini_hud_disc(d, 230, 38, is_white=False)
    draw_mini_hud_disc(d, 230, 62, is_white=True)
    # Ornate brass-framed Portrait Well: inner 48x48 at (240,96)..(287,143) -> tiles (30,12)..(35,17)
    d.rectangle([237, 93, 290, 146], fill=PAL0[4], outline=PAL0[13])
    d.rectangle([238, 94, 289, 145], fill=PAL0[4], outline=PAL0[10])
    d.rectangle([239, 95, 288, 144], fill=PAL0[13], outline=PAL0[11])
    d.rectangle([240, 96, 287, 143], fill=PAL0[1])
    for px, py in [(237, 93), (288, 93), (237, 144), (288, 144)]:
        d.rectangle([px, py, px + 2, py + 2], fill=PAL0[11])
    # Brass divider above footer
    d.line([223, 180, 310, 180], fill=PAL0[10])

    to_indexed_exact(img, PAL0, transparent_zero=False).save(OUT / "bg_table.png")


def build_bg_title() -> None:
    img = Image.new("RGBA", (320, 224), (*PAL0[1], 255))
    d = draw_damask_backdrop(img)

    # Shadows
    d.rectangle([18, 8, 305, 75], fill=PAL0[0])
    d.rectangle([42, 81, 281, 219], fill=PAL0[0])

    # Ornate mahogany + woven emerald baize header plaque
    draw_bevel_box(d, 16, 6, 303, 73, PAL0[5], PAL0[6], PAL0[4], PAL0[13])
    draw_bevel_box(d, 21, 11, 298, 68, PAL0[7], PAL0[8], PAL0[0], PAL0[10])
    draw_fabric_weave(d, 23, 13, 296, 66, PAL0[7], PAL0[7], PAL0[8])
    for sx, sy in [(17, 7), (298, 7), (17, 68), (298, 68)]:
        d.rectangle([sx, sy, sx + 3, sy + 3], fill=PAL0[10], outline=PAL0[4])
        d.rectangle([sx + 1, sy + 1, sx + 2, sy + 2], fill=PAL0[11])

    # Top tier: sculpted 11px-tall "TURBO" with flanking arcade speed-lines (y = 14..26)
    turbo_word = "TURBO"
    t_w = 11
    t_gap = 4
    t_total = len(turbo_word) * t_w + (len(turbo_word) - 1) * t_gap  # 71px
    tx0 = 160 - t_total // 2  # 125
    ty0 = 15

    # Speed-line wings flanking TURBO (x=92..118 and x=201..227)
    for row_idx, sy in enumerate((18, 21, 24)):
        wing_len = 26 - row_idx * 5
        lx0, lx1 = 118 - wing_len, 118
        rx0, rx1 = 201, 201 + wing_len
        w_col = PAL0[11] if row_idx < 2 else PAL0[10]
        d.line([lx0 + 1, sy + 1, lx1 + 1, sy + 1], fill=PAL0[13])
        d.line([rx0 + 1, sy + 1, rx1 + 1, sy + 1], fill=PAL0[13])
        d.line([lx0, sy, lx1, sy], fill=w_col)
        d.line([rx0, sy, rx1, sy], fill=w_col)

    for idx, ch in enumerate(turbo_word):
        gx = tx0 + idx * (t_w + t_gap)
        glyph = TURBO_GLYPHS[ch]
        for ry, row in enumerate(glyph):
            for rx, bit in enumerate(row):
                if bit == "#":
                    px, py = gx + rx, ty0 + ry
                    d.rectangle([px - 1, py - 1, px + 1, py + 1], fill=PAL0[13])

    for idx, ch in enumerate(turbo_word):
        gx = tx0 + idx * (t_w + t_gap)
        glyph = TURBO_GLYPHS[ch]
        th = len(glyph)
        for ry, row in enumerate(glyph):
            for rx, bit in enumerate(row):
                if bit == "#":
                    px, py = gx + rx, ty0 + ry
                    is_top = (ry == 0) or (glyph[ry - 1][rx] != "#")
                    is_bot = (ry == th - 1) or (glyph[ry + 1][rx] != "#")
                    if is_top or ry < 4:
                        col = PAL0[11]
                    elif is_bot or ry >= 8:
                        col = PAL0[6]
                    else:
                        col = PAL0[10]
                    d.point((px, py), fill=col)

    # Bottom tier: sculpted 18px-tall beveled "REVERSI" logo (y = 29..49)
    word = "REVERSI"
    char_w = 18
    gap = 6
    total_w = len(word) * char_w + (len(word) - 1) * gap
    start_x = 160 - total_w // 2
    start_y = 30

    # Pass 1: 1px outline + 2px bottom-right cast drop shadow (PAL0[13])
    for idx, ch in enumerate(word):
        gx = start_x + idx * (char_w + gap)
        glyph = TITLE_GLYPHS[ch]
        for ry, row in enumerate(glyph):
            for rx, bit in enumerate(row):
                if bit == "#":
                    px, py = gx + rx, start_y + ry
                    d.rectangle([px - 1, py - 1, px + 2, py + 2], fill=PAL0[13])

    # Pass 2: Beveled metallic/ivory face gradient
    for idx, ch in enumerate(word):
        gx = start_x + idx * (char_w + gap)
        glyph = TITLE_GLYPHS[ch]
        h = len(glyph)
        for ry, row in enumerate(glyph):
            for rx, bit in enumerate(row):
                if bit == "#":
                    px, py = gx + rx, start_y + ry
                    is_top = (ry == 0) or (glyph[ry - 1][rx] != "#")
                    is_bot = (ry == h - 1) or (glyph[ry + 1][rx] != "#")
                    if is_top:
                        col = PAL0[11]
                    elif is_bot:
                        col = PAL0[10]
                    elif ry < 5:
                        col = PAL0[11]
                    elif ry < 11:
                        col = PAL0[15]
                    else:
                        col = PAL0[14]
                    d.point((px, py), fill=col)

    # Gold trim rule under logo with gilded diamond end-flourishes (clear of row 7 ELO text y=56..63)
    d.line([70, 52, 249, 52], fill=PAL0[10])
    for fx in (68, 251):
        d.polygon([(fx, 50), (fx + 2, 52), (fx, 54), (fx - 2, 52)], fill=PAL0[11])

    # Parlor menu card below (40..279, 79..217)
    draw_bevel_box(d, 40, 79, 279, 217, PAL0[5], PAL0[6], PAL0[4], PAL0[13])
    d.rectangle([44, 83, 275, 213], fill=PAL0[3], outline=PAL0[10])
    d.line([54, 195, 265, 195], fill=PAL0[10])

    to_indexed_exact(img, PAL0, transparent_zero=False).save(OUT / "bg_title.png")


def draw_fabric_weave(
    d: ImageDraw.ImageDraw,
    x0: int,
    y0: int,
    x1: int,
    y1: int,
    base_col: tuple[int, int, int],
    dark_col: tuple[int, int, int],
    light_col: tuple[int, int, int],
) -> None:
    """Render a plush interlocking warp-and-weft wool baize micro-weave."""
    d.rectangle([x0, y0, x1, y1], fill=base_col)
    for yy in range(y0, y1 + 1):
        row_phase = (yy - y0) & 3
        for xx in range(x0, x1 + 1):
            col_phase = (xx - x0) & 3
            # Staggered horizontal weft & sparse vertical warp threads (~20% coverage)
            if row_phase == 0 and (col_phase == 0 or col_phase == 1):
                d.point((xx, yy), fill=dark_col)
            elif row_phase == 2 and col_phase == 2:
                d.point((xx, yy), fill=light_col)
            elif row_phase == 3 and col_phase == 0 and ((xx + yy) & 7) == 3:
                d.point((xx, yy), fill=dark_col)
            elif row_phase == 1 and col_phase == 3 and ((xx ^ yy) & 7) == 2:
                d.point((xx, yy), fill=light_col)


def draw_felt_cell(d: ImageDraw.ImageDraw, x0: int, y0: int) -> None:
    d.rectangle([x0, y0, x0 + 23, y0 + 23], fill=PAL1[2])
    d.line([(x0, y0 + 23), (x0, y0), (x0 + 23, y0)], fill=PAL1[1])
    d.line([(x0 + 2, y0 + 23), (x0 + 23, y0 + 23), (x0 + 23, y0 + 2)], fill=PAL1[3])
    d.point([(x0 + 1, y0 + 1), (x0 + 2, y0 + 1), (x0 + 1, y0 + 2)], fill=PAL1[5])


def draw_board_disc(d: ImageDraw.ImageDraw, x0: int, y0: int, is_white: bool,
                    last_move: bool) -> None:
    cx, cy = x0 + 12, y0 + 11
    # Grounded cast shadow pressing into the fabric
    d.ellipse([cx - 8, cy - 6, cx + 10, cy + 12], fill=PAL1[0])
    d.ellipse([cx - 8, cy - 6, cx + 10, cy + 11], fill=PAL1[5])
    if is_white:
        # Sculpted 3D pearl stone with turned rim & glossy specular crescent
        d.ellipse([cx - 9, cy - 7, cx + 9, cy + 10], fill=PAL1[10], outline=PAL1[6])
        d.ellipse([cx - 9, cy - 9, cx + 9, cy + 8], fill=PAL1[11], outline=PAL1[10])
        d.ellipse([cx - 8, cy - 8, cx + 7, cy + 6], fill=PAL1[12])
        d.arc([cx - 7, cy - 7, cx + 7, cy + 6], start=35, end=125, fill=PAL1[10])
        d.ellipse([cx - 6, cy - 7, cx + 3, cy + 1], fill=PAL1[13])
        d.point([(cx - 4, cy - 5), (cx - 3, cy - 5), (cx - 4, cy - 4)], fill=PAL1[13])
    else:
        # Sculpted 3D obsidian stone with rim highlight & subtle bounce reflection
        d.ellipse([cx - 9, cy - 7, cx + 9, cy + 10], fill=PAL1[6])
        d.ellipse([cx - 9, cy - 9, cx + 9, cy + 8], fill=PAL1[7], outline=PAL1[6])
        d.ellipse([cx - 7, cy - 8, cx + 7, cy + 6], fill=PAL1[8])
        d.arc([cx - 6, cy - 7, cx + 4, cy + 3], start=200, end=310, fill=PAL1[9], width=2)
        d.arc([cx - 6, cy - 6, cx + 6, cy + 5], start=35, end=110, fill=PAL1[8])

    d.arc([cx - 8, cy - 8, cx + 8, cy + 7], 197, 271, fill=PAL1[13 if is_white else 9])
    d.arc([cx - 7, cy - 7, cx + 7, cy + 7], 17, 88, fill=PAL1[11 if is_white else 7])
    d.line([cx - 5, cy - 5, cx - 3, cy - 5], fill=PAL1[13])
    if last_move:
        d.ellipse([cx - 4, cy - 4, cx + 4, cy + 4], outline=PAL1[6])
        d.ellipse([cx - 3, cy - 3, cx + 3, cy + 3], outline=PAL1[15], width=2)


def build_board_cells(theme: int) -> None:
    img = Image.new("RGBA", (24, 288), (*PAL1[2], 255))
    d = ImageDraw.Draw(img)

    for block in range(12):
        y0 = block * 24
        draw_felt_cell(d, 0, y0)
        if theme == 0:  # Felt
            for x, y in ((4, 6), (5, 5), (16, 18), (17, 17)):
                d.point((x, y0 + y), fill=PAL1[1])
        elif theme == 1:  # Bamboo grain
            d.line([(3, y0 + 7), (8, y0 + 7), (11, y0 + 6), (19, y0 + 6)], fill=PAL1[3])
            d.line((10, y0 + 19, 21, y0 + 19), fill=PAL1[1])
        elif theme == 2:  # Glass
            d.line((2, y0 + 7, 7, y0 + 2), fill=PAL1[3])
            d.line((2, y0 + 10, 10, y0 + 2), fill=PAL1[3])
        else:  # Lacquer
            d.line((3, y0 + 2, 12, y0 + 2), fill=PAL1[3])
            d.line((17, y0 + 21, 21, y0 + 21), fill=PAL1[1])
        cx, cy = 12, y0 + 12
        if block == 1:
            for dx, dy in ((0, 3), (2, 2), (3, 0), (2, -2), (0, -3), (-2, -2), (-3, 0), (-2, 2)):
                d.point((cx + dx, cy + dy + 1), fill=PAL1[5])
                d.line((cx + dx, cy + dy, cx + dx + 1, cy + dy), fill=PAL1[4])
        elif block == 2:
            draw_board_disc(d, 0, y0, is_white=False, last_move=False)
        elif block == 3:
            draw_board_disc(d, 0, y0, is_white=True, last_move=False)
        elif block == 4:
            draw_board_disc(d, 0, y0, is_white=False, last_move=True)
        elif block == 5:
            draw_board_disc(d, 0, y0, is_white=True, last_move=True)
        elif block == 6:
            # Live flip preview on black disc
            draw_board_disc(d, 0, y0, is_white=False, last_move=False)
            d.ellipse([cx - 10, cy - 10, cx + 10, cy + 9], outline=PAL1[15])
            d.ellipse([cx - 9, cy - 9, cx + 9, cy + 8], outline=PAL1[4])
        elif block == 7:
            # Live flip preview on white disc
            draw_board_disc(d, 0, y0, is_white=True, last_move=False)
            d.ellipse([cx - 10, cy - 10, cx + 10, cy + 9], outline=PAL1[15])
            d.ellipse([cx - 9, cy - 9, cx + 9, cy + 8], outline=PAL1[4])
        elif block == 8:
            # Ornate carved temple plinth Obstacle Stone (CELL_BLOCKED)
            d.rectangle([4, y0 + 4, 21, y0 + 21], fill=PAL1[5])
            d.rectangle([3, y0 + 3, 20, y0 + 20], fill=PAL1[8], outline=PAL1[6])
            d.rectangle([4, y0 + 4, 19, y0 + 19], fill=PAL1[9], outline=PAL1[11])
            d.line([5, y0 + 19, 19, y0 + 19], fill=PAL1[7])
            d.line([19, y0 + 5, 19, y0 + 19], fill=PAL1[7])
            # Recessed cross-carved relief emblem
            d.line([cx - 4, cy, cx + 4, cy], fill=PAL1[7])
            d.line([cx, cy - 4, cx, cy + 4], fill=PAL1[7])
            d.line([cx - 3, cy - 1, cx + 3, cy - 1], fill=PAL1[11])
            d.line([cx - 1, cy - 3, cx - 1, cy + 3], fill=PAL1[11])
            for rx, ry in [(5, y0 + 5), (17, y0 + 5), (5, y0 + 17), (17, y0 + 17)]:
                d.point((rx, ry), fill=PAL1[15])
        elif block == 9:
            # Empty Golden 2x Multiplier Square: gold-thread embroidery stitches + embossed "2X"
            for i in range(4, 20, 3):
                d.point([(i, y0 + 3), (i + 1, y0 + 3)], fill=PAL1[15])
                d.point([(i, y0 + 20), (i + 1, y0 + 20)], fill=PAL1[14])
                d.point([(3, y0 + i), (3, y0 + i + 1)], fill=PAL1[15])
                d.point([(20, y0 + i), (20, y0 + i + 1)], fill=PAL1[14])
            for kx, ky in [(3, y0 + 3), (20, y0 + 3), (3, y0 + 20), (20, y0 + 20)]:
                d.point((kx, ky), fill=PAL1[15])
            # "2" at (8..10, y0+10..y0+14) and "X" at (13..15, y0+10..y0+14)
            glyph_2x = [
                "###..#.#",
                "..#..#.#",
                "###...#.",
                "#....#.#",
                "###..#.#",
            ]
            for gy, row in enumerate(glyph_2x):
                for gx, ch in enumerate(row):
                    if ch == "#":
                        d.point((8 + gx + 1, y0 + 10 + gy + 1), fill=PAL1[6])
                        d.point((8 + gx, y0 + 10 + gy), fill=PAL1[15])
        elif block == 10:
            # Black disc on Golden 2x / Shielded square with double laurel halo
            draw_board_disc(d, 0, y0, is_white=False, last_move=False)
            d.ellipse([cx - 10, cy - 10, cx + 10, cy + 9], outline=PAL1[14])
            d.ellipse([cx - 11, cy - 11, cx + 11, cy + 10], outline=PAL1[15])
        elif block == 11:
            # White disc on Golden 2x / Shielded square with double laurel halo
            draw_board_disc(d, 0, y0, is_white=True, last_move=False)
            d.ellipse([cx - 10, cy - 10, cx + 10, cy + 9], outline=PAL1[14])
            d.ellipse([cx - 11, cy - 11, cx + 11, cy + 10], outline=PAL1[15])

    filename = f"board_cells_{theme}.png" if theme else "board_cells.png"
    to_indexed_exact(img, PAL1, transparent_zero=False).save(OUT / filename)


def build_sprites() -> None:
    # 13-frame 60 FPS 3D flip (312x24) with cosine-eased width and lift arc
    flip = Image.new("RGBA", (312, 24), (0, 0, 0, 0))
    fd = ImageDraw.Draw(flip)
    widths = [9, 9, 8, 7, 5, 3, 1, 3, 5, 7, 8, 9, 9]
    lifts = [0, 1, 2, 2, 3, 3, 3, 3, 3, 2, 2, 1, 0]
    for idx, rx in enumerate(widths):
        cx = idx * 24 + 12
        cy = 11 - lifts[idx]
        ry = 9
        # Grounded cast shadow on felt
        fd.ellipse([cx - rx + 1, 13 - ry, cx + rx + 1, 13 + ry], fill=(*PAL2[12], 255))
        if idx < 6:
            fd.ellipse([cx - rx, cy - ry, cx + rx, cy + ry], fill=(*PAL2[2], 255),
                       outline=(*PAL2[1], 255))
            if rx >= 4:
                fd.ellipse([cx - rx + 1, cy - ry + 1, cx + rx - 1, cy + ry - 1],
                           fill=(*PAL2[3], 255))
            if rx >= 7:
                fd.line([cx - rx + 2, cy - 5, cx + 1, cy - 6], fill=(*PAL2[4], 255))
        elif idx == 6:
            # Edge-on metallic two-tone rim
            fd.rectangle([cx - 1, cy - ry, cx + 1, cy + ry], fill=(*PAL2[6], 255),
                         outline=(*PAL2[1], 255))
            fd.line([cx, cy - ry + 1, cx, cy + ry - 1], fill=(*PAL2[8], 255))
        else:
            fd.ellipse([cx - rx, cy - ry, cx + rx, cy + ry], fill=(*PAL2[6], 255),
                       outline=(*PAL2[5], 255))
            if rx >= 4:
                fd.ellipse([cx - rx + 1, cy - ry + 1, cx + rx - 1, cy + ry - 1],
                           fill=(*PAL2[7], 255))
            if rx >= 7:
                fd.line([cx - rx + 2, cy - 5, cx + 1, cy - 6], fill=(*PAL2[8], 255))
    to_indexed_exact(flip, PAL2, transparent_zero=True).save(OUT / "spr_disc_flip.png")

    # 6-frame smooth breathing golden corner reticle (144x24)
    cur = Image.new("RGBA", (144, 24), (0, 0, 0, 0))
    cd = ImageDraw.Draw(cur)
    pads = [1, 1, 2, 2, 2, 1]
    hi_colors = [PAL2[11], PAL2[11], PAL2[10], PAL2[9], PAL2[10], PAL2[10]]
    lo_colors = [PAL2[10], PAL2[9], PAL2[9], PAL2[9], PAL2[9], PAL2[10]]
    for frame in range(6):
        x0 = frame * 24
        pad = pads[frame]
        col = (*hi_colors[frame], 255)
        sh = (*lo_colors[frame], 255)
        arm = 6
        # Top-left
        cd.line([x0 + pad, pad, x0 + pad + arm, pad], fill=col)
        cd.line([x0 + pad, pad, x0 + pad, pad + arm], fill=col)
        # Top-right
        cd.line([x0 + 23 - pad - arm, pad, x0 + 23 - pad, pad], fill=col)
        cd.line([x0 + 23 - pad, pad, x0 + 23 - pad, pad + arm], fill=col)
        # Bottom-left
        cd.line([x0 + pad, 23 - pad, x0 + pad + arm, 23 - pad], fill=sh)
        cd.line([x0 + pad, 23 - pad - arm, x0 + pad, 23 - pad], fill=col)
        # Bottom-right
        cd.line([x0 + 23 - pad - arm, 23 - pad, x0 + 23 - pad, 23 - pad], fill=sh)
        cd.line([x0 + 23 - pad, 23 - pad - arm, x0 + 23 - pad, 23 - pad], fill=sh)
    to_indexed_exact(cur, PAL2, transparent_zero=True).save(OUT / "spr_cursor.png")

    # 4 pixelfx procedural VFX strips quantized to PAL2 luminous indices
    quantize_fx_strip("fx_burst.png", "spr_fx.png")
    quantize_fx_strip("fx_shield.png", "spr_shield.png")
    quantize_fx_strip("fx_crit.png", "spr_crit.png")
    quantize_fx_strip("fx_firework.png", "spr_firework.png")


def quantize_fx_strip(src_name: str, dst_name: str, alpha_thresh: int = 72) -> None:
    """Quantize an RGBA pixelfx sprite strip into PAL2 luminous VFX indices [8, 9, 10, 11, 14, 15]."""
    im = Image.open(ROOT / "assets" / "pixelfx" / src_name).convert("RGBA")
    w, h = im.size
    out = make_indexed(w, h, PAL2)
    src = im.load()
    dst = out.load()
    vfx_indices = [8, 9, 10, 11, 14, 15]
    for y in range(h):
        for x in range(w):
            r, g, b, a = src[x, y]
            if a < alpha_thresh:
                dst[x, y] = 0
                continue
            if a < 180:
                r = min(255, int(r * 1.15 + 24))
                g = min(255, int(g * 1.15 + 24))
                b = min(255, int(b * 1.15 + 24))
            best_i = 11
            best_d = 1 << 30
            for idx in vfx_indices:
                pr, pg, pb = PAL2[idx]
                d = (r - pr) ** 2 + (g - pg) ** 2 + (b - pb) ** 2
                if d < best_d:
                    best_d = d
                    best_i = idx
            dst[x, y] = best_i
    out.save(OUT / dst_name)


def build_scrollbar() -> None:
    strip = make_indexed(8, 56, PAL0)
    d = ImageDraw.Draw(strip)
    # Track and four partial fills. Flip vertically for the bottom edge.
    for tile in range(5):
        y = tile * 8
        d.line((3, y, 3, y + 7), fill=14)
        if tile:
            top = y + 8 - tile * 2
            d.rectangle((1, top, 5, y + 7), fill=14)
            d.rectangle((2, top, 4, y + 7), fill=15)
    for y, color in ((40, 14), (48, 15)):
        d.polygon([(3, y + 1), (0, y + 5), (6, y + 5)], fill=color)
    strip.save(OUT / "scrollbar.png")


def build_font() -> None:
    """Build 128x48 16-bit shaded font (index 0=transparent, 13=shadow, 14=bottom, 15=top)."""
    out = make_indexed(128, 48, PAL0)
    dst = out.load()

    for idx in range(96):
        ascii_code = 32 + idx
        tx = (idx % 16) * 8
        ty = (idx // 16) * 8
        glyph = FONT_GLYPHS[ascii_code]
        # Pass 1: 1px bottom-right drop shadow (index 13)
        for y, row in enumerate(glyph):
            for x, bit in enumerate(row):
                if bit == "#" and x + 1 < 8 and y + 1 < 8:
                    dst[tx + x + 1, ty + y + 1] = 13
        # Pass 2: 2-tone vertical gradient (15 top, 14 bottom)
        for y, row in enumerate(glyph):
            col = 15 if y < 3 else 14
            for x, bit in enumerate(row):
                if bit == "#":
                    dst[tx + x, ty + y] = col

    out.save(OUT / "font_16bit.png")
    digits = out.crop((0, 8, 80, 16))
    digits.resize((80, 16), Image.Resampling.NEAREST).save(OUT / "scores.png")


def build_dialog_box() -> None:
    """Build 24x24 (3x3 tiles) 9-slice mahogany & gold dialog border on PAL0."""
    img = Image.new("RGBA", (24, 24), (*PAL0[7], 255))
    d = ImageDraw.Draw(img)

    # Interior (tiles 1,1) uses PAL0[7] deep emerald well so text stays high-contrast
    d.rectangle([0, 0, 23, 23], fill=PAL0[7])

    # Outer mahogany frame along perimeter of 24x24
    d.rectangle([0, 0, 23, 23], outline=PAL0[13])
    d.rectangle([1, 1, 22, 22], outline=PAL0[5])
    d.rectangle([2, 2, 21, 21], outline=PAL0[6])
    d.rectangle([3, 3, 20, 20], outline=PAL0[4])
    d.rectangle([4, 4, 19, 19], outline=PAL0[10])

    # Gold corner studs
    for sx, sy in [(2, 2), (19, 2), (2, 19), (19, 19)]:
        d.rectangle([sx, sy, sx + 2, sy + 2], fill=PAL0[11])

    to_indexed_exact(img, PAL0, transparent_zero=False).save(OUT / "dialog_box.png")


GENESIS_9BIT = [0, 36, 73, 109, 146, 182, 219, 255]
BAYER_4X4 = [
    [0, 8, 2, 10],
    [12, 4, 14, 6],
    [3, 11, 1, 9],
    [15, 7, 13, 5],
]


def snap_9bit(rgb: tuple[int, int, int]) -> tuple[int, int, int]:
    return tuple(
        min(GENESIS_9BIT, key=lambda v: abs(v - c)) for c in rgb)  # type: ignore[return-value]


def quantize_portrait(
    src: Image.Image,
    size: int,
    n_colors: int,
    tight_crop: bool = False,
    fixed_tail: list[tuple[int, int, int]] | None = None,
) -> Image.Image:
    im = src.convert("RGB")
    if tight_crop:
        w, h = im.size
        pad_x = int(w * 0.08)
        pad_top = int(h * 0.05)
        pad_bot = int(h * 0.11)
        im = im.crop((pad_x, pad_top, w - pad_x, h - pad_bot))

    # Crisp edge sharpening & mild contrast/color lift before downscaling
    if size >= 96:
        im = im.filter(ImageFilter.UnsharpMask(radius=0.8, percent=80, threshold=2))
        im = ImageEnhance.Contrast(im).enhance(1.05)
    else:
        im = ImageEnhance.Color(im).enhance(1.12)
    im = im.resize((size, size), Image.Resampling.LANCZOS)

    px = im.load()
    bg_r, bg_g, bg_b = px[1, 1]

    # Suppress dithering on flat background pixels; apply subtle 4x4 Bayer only on shaded foreground
    for y in range(size):
        for x in range(size):
            r, g, b = px[x, y]
            if abs(r - bg_r) + abs(g - bg_g) + abs(b - bg_b) < 28:
                continue
            bias = (BAYER_4X4[y & 3][x & 3] - 7.5) * 0.9
            px[x, y] = (
                max(0, min(255, int(r + bias))),
                max(0, min(255, int(g + bias))),
                max(0, min(255, int(b + bias))),
            )

    if size >= 96:
        # Reserve 1 slot for crisp near-black anime outline (0, 0, 36)
        q_colors = max(2, n_colors - 1)
        q = im.quantize(colors=q_colors, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
        raw_pal = q.getpalette() or []
        pal: list[tuple[int, int, int]] = [(0, 0, 0), (0, 0, 36)]
        for i in range(min(q_colors, len(raw_pal) // 3)):
            rgb = (raw_pal[i * 3], raw_pal[i * 3 + 1], raw_pal[i * 3 + 2])
            pal.append(snap_9bit(rgb))
        if fixed_tail:
            while len(pal) < 16 - len(fixed_tail):
                pal.append((0, 0, 0))
            pal.extend(fixed_tail)
        while len(pal) < 16:
            pal.append((0, 0, 0))

        out = make_indexed(size, size, pal[:16])
        q_px = q.load()
        out_px = out.load()
        for y in range(size):
            for x in range(size):
                r, g, b = px[x, y]
                if r < 40 and g < 40 and b < 56:
                    out_px[x, y] = 1
                else:
                    out_px[x, y] = q_px[x, y] + 2
        return out

    # For 48x48 HUD portraits, use all n_colors MEDIANCUT slots to preserve facial detail & outfit hue
    q = im.quantize(colors=n_colors, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
    raw_pal = q.getpalette() or []
    pal = [(0, 0, 0)]
    for i in range(min(n_colors, len(raw_pal) // 3)):
        rgb = (raw_pal[i * 3], raw_pal[i * 3 + 1], raw_pal[i * 3 + 2])
        pal.append(snap_9bit(rgb))
    if fixed_tail:
        while len(pal) < 16 - len(fixed_tail):
            pal.append((0, 0, 0))
        pal.extend(fixed_tail)
    while len(pal) < 16:
        pal.append((0, 0, 0))

    out = make_indexed(size, size, pal[:16])
    q_px = q.load()
    out_px = out.load()
    for y in range(size):
        for x in range(size):
            out_px[x, y] = q_px[x, y] + 1
    return out


def build_splash_clover() -> None:
    """Build 96x96 (12x12 tiles) Pixel Clover boot splash with 5 diagonal shimmer zones."""
    src = Image.open(ROOT / "assets" / "pixel_clover.png").convert("RGBA")
    px = src.load()
    w, h = src.size

    xs: list[int] = []
    ys: list[int] = []
    for y in range(h):
        for x in range(w):
            r, g, b, a = px[x, y]
            if a > 128 and not (r > 230 and g > 230 and b > 230):
                xs.append(x)
                ys.append(y)

    x0, x1 = min(xs), max(xs)
    y0, y1 = min(ys), max(ys)
    span_x = x1 - x0 + 1
    span_y = y1 - y0 + 1

    cols, rows = 20, 21
    dark = (36, 109, 36)
    mid = (109, 182, 36)
    lime = (182, 219, 73)

    pal: list[tuple[int, int, int]] = [(255, 255, 255)]
    for _ in range(5):
        pal.extend([dark, mid, lime])

    out = make_indexed(96, 96, pal)
    dst = out.load()

    ox, oy = 8, 6
    for row in range(rows):
        sy = int(round(y0 + (row + 0.5) * (span_y / float(rows))))
        sy = max(0, min(h - 1, sy))
        for col in range(cols):
            sx = int(round(x0 + (col + 0.5) * (span_x / float(cols))))
            sx = max(0, min(w - 1, sx))
            r, g, b, a = px[sx, sy]
            if a < 180 or (r > 215 and g > 215 and b > 215):
                continue

            if r > 140 and g > 190:
                shade = 2
            elif g > 145:
                shade = 1
            else:
                shade = 0

            zone = min(4, ((col + row) * 5) // 40)
            idx = 1 + zone * 3 + shade
            bx = ox + col * 4
            by = oy + row * 4
            for dy in range(4):
                for dx in range(4):
                    dst[bx + dx, by + dy] = idx

    out.save(OUT / "splash_clover.png")


def build_expressions(sm: Image.Image, idx: int) -> None:
    # Eye centers, mouth, brow shade, and lip shade in each portrait's palette.
    left, right, mouth, brow, lip = [
        ((18, 23), (28, 22), (23, 31), 3, 2),
        ((16, 25), (27, 23), (22, 32), 8, 7),
        ((17, 22), (27, 21), (22, 30), 4, 3),
        ((15, 25), (26, 23), (21, 33), 5, 3),
        ((0, 0), (0, 0), (24, 30), 6, 5),
    ][idx]
    strip = Image.new("P", (48, 192))
    strip.putpalette(sm.getpalette())
    for frame in range(4):
        face = sm.copy()
        d = ImageDraw.Draw(face)
        if idx == 4:  # Don Ham wears sunglasses.
            if frame == 3:
                for x in (15, 32):
                    d.line((x, 21, x + 3, 18), fill=1)
        else:
            for (x, y), direction in ((left, 1), (right, -1)):
                if frame == 3:
                    d.ellipse((x - 3, y - 2, x + 3, y + 2), fill=1)
                    d.line((x - 2, y - 1, x + 2, y - 1), fill=2)
                    d.line([(x - 2, y), (x, y + 1), (x + 2, y)], fill=brow)
                elif frame == 1:
                    # Lift the brow without replacing the original iris or lashes.
                    d.line([(x - 2 * direction, y - 4), (x, y - 5),
                            (x + 2 * direction, y - 5)], fill=brow)
                else:
                    slope = 1 if frame == 0 else -1
                    d.line((x - 2 * direction, y - 3, x + 2 * direction, y - 3 + slope),
                           fill=brow)
        x, y = mouth
        if frame == 1:
            d.line((x - 1, y, x + 1, y), fill=lip)
            d.line((x, y + 1, x + 1, y + 1), fill=lip)
        elif frame == 0:
            d.line([(x - 2, y + 1), (x - 1, y), (x + 2, y)], fill=lip)
        elif frame == 2:
            d.line([(x - 2, y), (x + 1, y), (x + 3, y - 1)], fill=lip)
        strip.paste(face, (0, frame * 48))
    strip.save(OUT / f"expressions_{idx}.png")


def build_portraits() -> None:
    src_dir = ROOT / "assets" / "portraits"
    names = ["nyx", "lilith", "morgana", "reina", "donham"]
    # PAL3 fixed tail indices 13..15 so HUD gold text stays intact
    hud_tail = [(0, 0, 0), (219, 146, 0), (255, 219, 73)]
    for idx, name in enumerate(names):
        im = Image.open(src_dir / f"{name}.png")
        lg = quantize_portrait(im, 112, 15, tight_crop=False)
        lg.save(OUT / f"port_lg_{idx}.png")
        sm = quantize_portrait(im, 48, 12, tight_crop=True, fixed_tail=hud_tail)
        sm.save(OUT / f"port_sm_{idx}.png")
        build_expressions(sm, idx)


def rel_luminance(rgb: tuple[int, int, int]) -> float:
    def ch(v: int) -> float:
        s = v / 255.0
        return s / 12.92 if s <= 0.04045 else ((s + 0.055) / 1.055) ** 2.4

    return 0.2126 * ch(rgb[0]) + 0.7152 * ch(rgb[1]) + 0.0722 * ch(rgb[2])


def contrast_ratio(a: tuple[int, int, int], b: tuple[int, int, int]) -> float:
    la, lb = rel_luminance(a), rel_luminance(b)
    if la < lb:
        la, lb = lb, la
    return (la + 0.05) / (lb + 0.05)


def main() -> None:
    OUT.mkdir(parents=True, exist_ok=True)
    build_bg_table()
    build_bg_title()
    for theme in range(4):
        build_board_cells(theme)
    build_sprites()
    build_font()
    build_scrollbar()
    build_dialog_box()
    build_damask_tile()
    build_portraits()
    build_splash_clover()
    cr = contrast_ratio(PAL0[15], PAL0[3])
    assert cr >= 4.5, f"PAL0 text/HUD contrast too low: {cr:.2f}"
    print(f"Generated Sanzo Wada 9-bit Turbo Reversi assets in {OUT} (HUD contrast={cr:.2f}:1)")


if __name__ == "__main__":
    main()
