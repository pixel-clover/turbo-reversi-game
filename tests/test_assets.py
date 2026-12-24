import importlib.util
from pathlib import Path
import sys
import unittest

from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
SCRIPTS_DIR = ROOT / "scripts"


def load_prepare_assets():
    spec = importlib.util.spec_from_file_location(
        "prepare_assets", SCRIPTS_DIR / "prepare_assets.py"
    )
    mod = importlib.util.module_from_spec(spec)
    sys.modules["prepare_assets"] = mod
    spec.loader.exec_module(mod)
    return mod


class TestPrepareAssets(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.pa = load_prepare_assets()

    def test_quantize_portrait_low_color_48(self):
        hud_tail = [(255, 219, 109), (219, 182, 73), (182, 109, 36)]
        for colors in (1, 2):
            im = Image.new("RGB", (64, 64), (100, 140, 180))
            if colors == 2:
                for y in range(32):
                    for x in range(64):
                        im.putpixel((x, y), (200, 80, 60))
            out = self.pa.quantize_portrait(im, 48, 12, fixed_tail=hud_tail)
            self.assertEqual(out.size, (48, 48))
            pal = out.getpalette()
            self.assertIsNotNone(pal)
            self.assertGreaterEqual(len(pal), 48)
            for idx, expected in enumerate(hud_tail, start=13):
                got = (pal[idx * 3], pal[idx * 3 + 1], pal[idx * 3 + 2])
                self.assertEqual(got, expected)
            self.assertTrue(all(p < 13 for p in out.tobytes()))

    def test_quantize_portrait_low_color_112(self):
        im = Image.new("RGB", (64, 64), (72, 109, 145))
        out = self.pa.quantize_portrait(im, 112, 14)
        self.assertEqual(out.size, (112, 112))

    def test_generated_hud_portraits_reserve_pal3_tail(self):
        gen_dir = ROOT / "res" / "gen"
        if not gen_dir.exists():
            self.skipTest("res/gen not generated")
        for idx in range(5):
            path = gen_dir / f"port_sm_{idx}.png"
            self.assertTrue(path.exists(), f"Missing {path}")
            faces = Image.open(gen_dir / f"expressions_{idx}.png")
            self.assertEqual(faces.size, (48, 192))
            self.assertLess(max(faces.tobytes()), 13)
            im = Image.open(path)
            self.assertEqual(im.size, (48, 48))
            self.assertTrue(
                all(p < 13 for p in im.tobytes()),
                f"{path} uses reserved PAL3[13..15] indices",
            )


if __name__ == "__main__":
    unittest.main()
