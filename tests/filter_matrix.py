"""Independent full-image reference checks, run against the actual command-line editor."""
from fractions import Fraction
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

APP = Path(sys.argv.pop(1)).resolve()
BLACK, WHITE = (0, 0, 0), (255, 255, 255)
COLOR = (13, 9, 216)
FIXTURES = {
    "one": [[COLOR]],
    "uniform": [[COLOR] * 3 for _ in range(2)],
    "black": [[BLACK] * 3 for _ in range(2)],
    "white": [[WHITE] * 3 for _ in range(2)],
    "checker": [[BLACK, WHITE, BLACK], [WHITE, BLACK, WHITE]],
    "corners": [[(7,9,216), (15,30,45), WHITE], [BLACK, (200,51,254), (13,13,13)]],
}


def quantize(value):
    """Nearest integer after clipping. Fraction avoids floating-point ties."""
    return int(max(0, min(255, value)) + Fraction(1, 2))


def point(name, amount, pixel):
    lum = sum(w*c for w,c in zip((299,587,114), pixel)) / Fraction(1000)
    if name == "gray":
        return (sum(pixel)//3,) * 3
    if name == "threshold":
        return (255 if lum >= amount else 0,) * 3
    if name == "sepia":
        rows = [(393,769,189), (349,686,168), (272,534,131)]
        return tuple(quantize(sum(a*b for a,b in zip(row,pixel))/Fraction(1000)) for row in rows)
    result = []
    for c in pixel:
        if name == "invert":
            v = 255-c
        elif name == "brightness":
            v = c+amount
        else:
            pivot = 128 if name == "contrast" else lum
            v = pivot + Fraction(amount,100)*(c-pivot)
        result.append(quantize(v))
    return tuple(result)


def reference(src, spec):
    name, _, values = spec.partition("=")
    args = [int(n) for n in values.split(",")] if values else []
    h, w = len(src), len(src[0])
    if name == "rotate":
        out = src
        for _ in range(args[0]//90):
            out = [list(row) for row in zip(*reversed(out))]
        return out
    if name == "flip-v":
        return src[::-1]
    if name == "flip-h":
        return [row[::-1] for row in src]
    if name == "crop":
        x,y,dw,dh = args
        return [row[x:x+dw] for row in src[y:y+dh]]
    if name in ("fit","resize"):
        dw,dh = args
        if name == "fit":
            factor = min(Fraction(1),Fraction(dw,w),Fraction(dh,h))
            dw,dh = [max(1,int(n*factor + Fraction(1,2))) for n in (w,h)]
        return [[src[y*h//dh][x*w//dw] for x in range(dw)] for y in range(dh)]
    if name not in ("edges","sharpen","blur","pixelate"):
        return [[point(name,args[0] if args else 0,p) for p in row] for row in src]

    def value(x,y):
        if name in ("edges","sharpen"):
            adjacent = (src[y][max(0,x-1)],src[y][min(w-1,x+1)],
                        src[max(y-1,0)][x],src[min(h-1,y+1)][x])
            lap = [4*c-sum(neighbors) for c,neighbors in zip(src[y][x],zip(*adjacent))]
            if name == "edges":
                return tuple(min(255,abs(v)) for v in lap)
            return tuple(quantize(c+v) for c,v in zip(src[y][x],lap))
        n = args[0]
        if name == "blur":
            left,top,right,bottom = x-n,y-n,x+n+1,y+n+1
        else:
            left,top = x//n*n,y//n*n
            right,bottom = left+n,top+n
        window = [p for row in src[max(0,top):bottom] for p in row[max(0,left):right]]
        return tuple(sum(ch)//len(ch) for ch in zip(*window))
    return [[value(x,y) for x in range(w)] for y in range(h)]


class FilterMatrix(unittest.TestCase):
    comparisons = 0

    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)

    def compare(self, src, spec):
        w,h = len(src[0]),len(src)
        expected = reference(src,spec)
        rows = [" ".join(str(c) for p in row for c in p) for row in src]
        (self.root/"in.ppm").write_text(f"P3\n{w} {h}\n255\n" + "\n".join(rows))
        target = self.root/"out.ppm"
        run = subprocess.run([str(APP),"edit","in.ppm","out.ppm",spec],cwd=self.root,
                             capture_output=True,text=True,timeout=30)
        self.assertEqual(run.returncode,0,run.stderr)
        tokens = target.read_text().split()
        target.unlink()
        self.assertEqual(tokens[:4],["P3",str(len(expected[0])),str(len(expected)),"255"])
        self.assertEqual(list(map(int,tokens[4:])),[c for row in expected for p in row for c in p])
        FilterMatrix.comparisons += 1

    @classmethod
    def tearDownClass(cls):
        print(f"{cls.comparisons} full images matched the independent reference.")


CASES = {
    "gray": ["gray"], "invert": ["invert"], "sepia": ["sepia"],
    "brightness": ["brightness=-255","brightness=17","brightness=255"],
    "contrast": ["contrast=0","contrast=110","contrast=300"],
    "saturation": ["saturation=0","saturation=110","saturation=300"],
    "threshold": ["threshold=0","threshold=127","threshold=255"],
    "blur": ["blur=0","blur=1","blur=50"], "rotate": ["rotate=90","rotate=180","rotate=270"],
    "horizontal_flip": ["flip-h"], "vertical_flip": ["flip-v"],
    "sharpen": ["sharpen"], "edges": ["edges"],
    "pixelate": ["pixelate=1","pixelate=2","pixelate=256"],
    "resize": ["resize=1,1","resize=5,3"], "fit": ["fit=1,1","fit=2,2","fit=32768,32768"],
    "crop": ["crop=0,0,1,1"],
}


def matrix_case(name, specs):
    def test(self):
        for label,src in FIXTURES.items():
            cases = list(specs)
            if name == "crop":
                cases.append(f"crop={len(src[0])-1},0,1,{len(src)}")
            for spec in cases:
                with self.subTest(fixture=label, recipe=spec):
                    self.compare(src,spec)
        if name == "fit":
            for w,h in [(22,11),(11,22)]:
                with self.subTest(half_pixel=(w,h)):
                    self.compare([[COLOR]*w for _ in range(h)],"fit=15,15")
        if name == "resize":
            for spec in ["resize=32768,1","resize=1,32768"]:
                with self.subTest(side_limit=spec):
                    self.compare([[BLACK]],spec)
    return test


for filter_name, parameters in CASES.items():
    setattr(FilterMatrix,"test_"+filter_name,matrix_case(filter_name,parameters))


if __name__ == "__main__":
    unittest.main(verbosity=2)
