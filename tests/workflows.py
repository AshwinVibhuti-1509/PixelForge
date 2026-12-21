"""Exercise the actual executable with isolated files. Run through CTest or directly."""
import concurrent.futures
import pathlib
import subprocess
import sys
import tempfile
import unittest

APP = pathlib.Path(sys.argv.pop(1)).resolve()
FIXTURES = pathlib.Path(__file__).resolve().parents[1] / "samples"


class Workflows(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = pathlib.Path(temp.name)
        self.source = self.root / "two colors.ppm"
        self.original = b"P3\n# source\n2 1\n255\n20 40 60 255 255 255\n"
        self.source.write_bytes(self.original)

    def cli(self, *args, stdin=None, code=0):
        run = subprocess.run([str(APP), *map(str, args)], input=stdin, text=True,
                             capture_output=True, cwd=self.root, timeout=40)
        self.assertEqual(run.returncode, code, run.stdout + run.stderr)
        return run.stdout + run.stderr

    def test_formats(self):
        for ext in ["PpM", "PnG", "JpEg"]:
            with self.subTest(ext=ext):
                source = self.root / "uniform.ppm"
                source.write_text("P3 1 1 255 120 120 120")
                dest = self.root / ("converted." + ext)
                self.assertIn(str(dest), self.cli("edit", source, dest, "gray"))
                self.assertGreater(dest.stat().st_size, 0)
                out = self.root / (ext + "-decoded.ppm")
                self.cli("edit", dest, out, "brightness=0")
                channels = list(map(int, out.read_text().split()[4:]))
                tolerance = 2 if ext == "JpEg" else 0
                self.assertEqual(len(channels), 3)
                self.assertTrue(all(abs(c-120) <= tolerance for c in channels))

    def test_safe_save(self):
        other = self.root / "other.png"
        other.write_bytes(b"existing")
        for dest in [other, self.source, self.root/"uncreated"/"image.png", self.root/"bad.gif"]:
            self.cli("edit", self.source, dest, "invert", code=1)
        self.assertEqual(other.read_bytes(), b"existing")
        self.assertEqual(self.source.read_bytes(), self.original)

    def test_bad_inputs(self):
        out = self.root / "new.png"
        for text in ["P6 1 1 255 abc", "P3 2 1 255 1 2 3", "P3 1 1 255 1 2 3 4",
                     "P3 1 1 255 0 apple 0", "P3 -1 1 255", "P3 99999999 99999999 255"]:
            bad = self.root / "bad.ppm"
            bad.write_text(text)
            self.cli("edit", bad, out, "gray", code=1)
        for ext in ["png", "jpg"]:
            bad = self.root / ("cut." + ext)
            bad.write_bytes((FIXTURES / ("test_card." + ext)).read_bytes()[:12])
            self.cli("edit", bad, out, "gray", code=1)
        for name in ["missing.png", "unknown.bmp"]:
            self.cli("edit", name, out, "gray", code=1)
        self.assertFalse(out.exists())

    def test_concurrent_output(self):
        dest = self.root / "result.png"
        def attempt(_):
            return subprocess.run([str(APP), "edit", str(self.source), str(dest), "invert"],
                                  capture_output=True, timeout=40).returncode
        with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
            self.assertEqual(sorted(pool.map(attempt, range(4))), [0, 1, 1, 1])
        self.cli("edit", dest, "verify.ppm", "invert")
        self.assertEqual((self.root/"verify.ppm").read_text().split()[4:],
                         ["20","40","60","255","255","255"])

    def test_batch(self):
        folder = self.root / "input"
        folder.mkdir()
        for ext in ["ppm", "png", "jpg"]:
            (folder / ("card." + ext)).write_bytes((FIXTURES / ("test_card." + ext)).read_bytes())
        (folder/"skip.txt").write_text("ignored")
        (folder/"broken.png").write_text("damaged")
        output = folder/"exports"
        for n in [1, 2]:
            log = self.cli("batch", folder, output, "thumbnail", "vintage", code=2)
            self.assertIn("3 succeeded, 1 failed", log)
            self.assertEqual(len(list(output.glob("*.png"))), 3*n)
        self.assertTrue((output/"card-6.png").is_file())
        self.cli("batch", folder, folder, "gray", code=1)
        self.cli("batch", folder/"missing", output, "gray", code=1)

    def test_interactive_recovery_and_undo(self):
        log = self.cli(stdin='\n'.join([
            'no','1','missing.png','1','"two colors.ppm"','1x','1','5','rotate=90 invert',
            '1','5','gray crop=0,0,9,9','4','"edited copy.ppm"','2','4','restored.ppm',
            '1','4','3','2','4','vintage.png','4','two colors.ppm','5','3','']))
        self.assertIn('Choose a main menu number',log)
        self.assertIn('Choose an edit menu number',log)
        self.assertIn('1x2 | History: rotate=90 invert',log)
        self.assertIn('Crop rectangle',log)
        self.assertIn('History: sepia contrast=90 brightness=8',log)
        self.assertIn(str(self.root/"edited copy.ppm"),log)
        self.assertEqual((self.root/"edited copy.ppm").read_text().split()[1:],
                         ['1','2','255','235','215','195','0','0','0'])
        self.assertEqual((self.root/"restored.ppm").read_text().split()[4:],
                         ['20','40','60','255','255','255'])
        self.assertEqual(self.source.read_bytes(), self.original)
        self.assertTrue((self.root/"vintage.png").is_file())

    def test_document_and_interactive_batch(self):
        folder = self.root/"inputs"
        folder.mkdir()
        (folder/"tile.ppm").write_bytes(self.original)
        log = self.cli(stdin="2\ninputs\noutput folder\n2\n3\n")
        self.assertIn("1 succeeded, 0 failed",log)
        self.cli("edit","output folder/tile.png","check.ppm","brightness=0")
        self.assertEqual((self.root/"check.ppm").read_text().split()[4:],["0"]*3+["255"]*3)

    def test_cancel_does_not_change_edit_or_create_output(self):
        script = ["1","","2",".","","1",str(self.source),"1","5","invert","1","","1","5","",
                  "4","","4","result.ppm","5","3"]
        log = self.cli(stdin="\n".join(script)+"\n")
        self.assertEqual(log.count("Cancelled."),5)
        self.assertNotIn("Error:",log)
        self.assertEqual((self.root/"result.ppm").read_text().split()[4:],["235","215","195","0","0","0"])
        self.assertEqual(set(p.name for p in self.root.iterdir()),{"two colors.ppm","result.ppm"})

    def test_reset_twice_preserves_undo(self):
        log = self.cli(stdin="1\ntwo colors.ppm\n1\n5\ninvert\n3\n3\n2\n4\nundo.ppm\n5\n3\n")
        self.assertIn("Already at the original",log)
        self.assertEqual((self.root/"undo.ppm").read_text().split()[4:],["235","215","195","0","0","0"])

    def test_console_relative_absolute_and_alias_paths(self):
        folder = self.root/"folder with spaces"
        folder.mkdir()
        source = folder/self.source.name
        source.write_bytes(self.original)
        relative = str(source.relative_to(self.root))
        dest = folder/"absolute output.PpM"
        log = self.cli(stdin=f'1\n{relative}\n4\n"{source}"\n4\n"{dest}"\n5\n3\n')
        self.assertIn("Choose a new output filename",log)
        self.assertIn(str(dest),log)
        self.assertEqual(source.read_bytes(),self.original)
        self.assertEqual(dest.read_text().split()[1:],["2","1","255","20","40","60","255","255","255"])

    def test_empty_files_and_ppm_dimensions(self):
        out = self.root/"out.png"
        for ext in ("ppm","jpg","png"):
            bad = self.root/("empty."+ext)
            bad.write_bytes(b"")
            self.cli("edit",bad,out,"invert",code=1)
        for header in ("P3 0 1 255","P3 32769 1 255","P3 8000 3001 255",
                       "P3 1 1 0","P3 1.5 1 255","P3 1 1 255 0 0 256"):
            with self.subTest(header=header):
                bad = self.root/"malformed.ppm"
                bad.write_text(header)
                self.cli("edit",bad,out,"gray",code=1)
        self.assertFalse(out.exists())

    def test_color_format_roundtrips(self):
        colors = [(200,50,30),(35,150,220)]
        pixels = [colors[x//16] for y in range(8) for x in range(32)]
        src = self.root/"bands.ppm"
        src.write_text("P3 32 8 255\n"+" ".join(str(c) for p in pixels for c in p))
        for ext,tolerance in [("ppm",0),("png",0),("jpg",5),("jpeg",5)]:
            with self.subTest(ext=ext):
                self.cli("edit",src,"coded."+ext,"brightness=0")
                dest = self.root/("decoded-"+ext+".ppm")
                self.cli("edit","coded."+ext,dest,"brightness=0")
                tokens = dest.read_text().split()
                self.assertEqual(tokens[:4],["P3","32","8","255"])
                channels = list(map(int,tokens[4:]))
                self.assertEqual(len(channels),32*8*3)
                errors = []
                for i,expected in enumerate(pixels):
                    # JPEG interpolates chroma across this sharp red/blue boundary.
                    # Check both edge columns, all flat interiors and overall error.
                    bound = 64 if tolerance and i % 32 in (15,16) else tolerance
                    for got,want in zip(channels[3*i:3*i+3],expected):
                        error = abs(got-want)
                        self.assertLessEqual(error,bound,(ext,i,got,want))
                        errors.append(error)
                self.assertLessEqual(sum(errors)/len(errors),tolerance)

    def test_all_filter_families_reject_invalid_arguments(self):
        for spec in ["gray=0","invert=0","sepia=1","edges=1","sharpen=1","flip-h=0","flip-v=0",
                     "brightness=256","contrast=301","saturation=-1","threshold=-1","blur=-1",
                     "rotate=360","pixelate=257","crop=2,0,1,1","resize=-1,1","fit=1,32769"]:
            with self.subTest(spec=spec):
                self.cli("edit",self.source,"invalid.png",spec,code=1)
        self.assertFalse((self.root/"invalid.png").exists())

    def test_presets_chain_matches_hand_calculated_pixels(self):
        # Vintage on (20,40,60) gives sepia (50,45,35), contrast (58,53,44),
        # then brightness (66,61,52). Inversion follows the entire preset.
        out = self.root/"preset.ppm"
        self.cli("edit",self.source,out,"thumbnail","vintage","invert")
        self.assertEqual(out.read_text().split()[:7],["P3","2","1","255","189","194","203"])
        self.assertEqual(self.source.read_bytes(),self.original)

    def test_eof_and_help(self):
        self.assertIn("Goodbye",self.cli(stdin="1\n"))
        self.assertIn("crop=X,Y,W,H",self.cli("--help"))
        self.cli("edit", self.source, "bad.png", code=1)


if __name__ == "__main__":
    unittest.main(verbosity=2)
