"""Generate an original RGB landscape and run PixelForge to produce the comparison PNGs."""
import argparse
import math
from pathlib import Path
import subprocess
import tempfile


def landscape(x, y):
    # Soft sky ramp, a warm disc, and three contrasting ridgelines exercise RGB and edges.
    t = y / 239
    color = (round(48 + 195*t), round(102 + 90*t), round(155 - 54*t))
    if (x-269)**2 + (y-76)**2 < 32**2:
        color = (255, 213, 137)
    for level, wave, shade in [
        (131, 23*math.sin(x/53) + 15*math.cos(x/29), (103, 135, 145)),
        (161, 22*math.cos(x/62) + 12*math.sin(x/37), (55, 115, 113)),
        (192, 20*math.sin(x/70) - 9*math.cos(x/40), (26, 75, 85)),
    ]:
        if y >= level + wave:
            color = shade
    return color


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("executable", type=Path)
    parser.add_argument("new_output_folder", type=Path)
    args = parser.parse_args()
    folder = args.new_output_folder
    folder.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory() as scratch:
        source = Path(scratch) / "landscape.ppm"
        with source.open("w", encoding="ascii") as f:
            f.write("P3\n360 240\n255\n")
            for y in range(240):
                for x in range(360):
                    print(*landscape(x,y), file=f)
        for name, recipe in [("original", ["brightness=0"]), ("vintage", ["vintage"]),
                             ("pixelated", ["pixelate=12"])]:
            subprocess.run([str(args.executable.resolve()), "edit", str(source),
                            str(folder / (name + ".png")), *recipe], check=True)


if __name__ == "__main__":
    main()
