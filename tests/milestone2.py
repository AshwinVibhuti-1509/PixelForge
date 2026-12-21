"""PF-M02 process-level regressions. All images and aliases are disposable."""
import concurrent.futures
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import time
import unittest

APP = Path(sys.argv.pop(1)).resolve()
START = ["1", "input.ppm", "1", "5", "invert"]


class Foundation(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.folder = Path(temp.name)
        self.source = self.folder / "input.ppm"
        self.original = b"P3\n2 1\n255\n12 34 56 255 255 255\n"
        self.source.write_bytes(self.original)

    def run_app(self, *args, lines=None, code=0):
        stdin = None if lines is None else "\n".join(lines)+"\n"
        p = subprocess.run([str(APP), *map(str,args)], cwd=self.folder, input=stdin,
                           capture_output=True, encoding="utf-8", timeout=60)
        self.assertEqual(p.returncode, code, p.stdout+p.stderr)
        return p.stdout+p.stderr

    def first(self, name):
        return (self.folder/name).read_text().split()[4:7]

    def test_version(self):
        self.assertEqual(self.run_app("--version").strip(),"0.4.2-dev")

    def test_discard(self):
        log = self.run_app(lines=START+["5","2","3"])
        self.assertIn("Discard",log)
        self.assertEqual(list(self.folder.iterdir()),[self.source])
        self.assertEqual(self.source.read_bytes(),self.original)

    def test_dirty_save_on_exit(self):
        log = self.run_app(lines=START+["5","1","finished.ppm","3"])
        self.assertIn("Saved "+str(self.folder/"finished.ppm"), log)
        self.assertEqual(self.first("finished.ppm"),["243","221","199"])

    def test_cancel_close_preserves_undo_history_and_pixels(self):
        log = self.run_app(lines=START+["5","bad","3","4","edited.ppm","2","4","undone.ppm","5","3"])
        self.assertIn("Choose 1, 2 or 3",log)
        self.assertGreaterEqual(log.count("History: invert | Unsaved changes"),2)
        self.assertEqual(self.first("edited.ppm"),["243","221","199"])
        self.assertEqual(self.first("undone.ppm"),["12","34","56"])

    def test_close_save_cancel_and_failure_recover(self):
        log = self.run_app(lines=START+["5","1","","5","1","input.ppm","5","1","ok.ppm","3"])
        self.assertEqual(log.count("Save as and close"),3)
        self.assertIn("Choose a new output filename",log)
        self.assertEqual(self.first("ok.ppm"),["243","221","199"])
        self.assertEqual(self.source.read_bytes(),self.original)

    def test_undo_to_saved_revision_is_clean(self):
        log = self.run_app(lines=START+["4","first.ppm","1","5","gray","2","5","3"])
        self.assertNotIn("Save as and close",log)
        self.assertEqual(self.first("first.ppm"),["243","221","199"])

    def test_eof_reports_unsaved(self):
        self.assertIn("Input ended with unsaved changes",self.run_app(lines=START,code=1))

    def test_unicode_cli_console_and_batch(self):
        folder = self.folder/"ಕನ್ನಡ café 東京 🖼"
        folder.mkdir()
        stem = "ಚಿತ್ರ ರೇಸು é 山"
        original = folder/(stem+".ppm")
        original.write_bytes(self.original)
        for ext in ("png","jpg","jpeg","ppm"):
            with self.subTest(ext=ext):
                dest = folder/("ಬಣ್ಣ éclair 雪."+ext)
                log = self.run_app("edit",original,dest,"invert")
                self.assertIn(str(dest),log)
                back = self.folder/(ext+".ppm")
                self.run_app("edit",dest,back,"invert")
                self.assertEqual(back.read_text().split()[:4],["P3","2","1","255"])
                if ext in ("ppm","png"):
                    self.assertEqual(self.first(back.name),["12","34","56"])
                failure = self.run_app("edit",original,dest,"invert",code=1)
                self.assertIn(str(dest),failure)
        result = self.folder/"ಉಳಿಸಿ ç 漢.png"
        log = self.run_app(lines=["1",f'"{original}"',"1","5","invert","5","1",str(result),"3"])
        self.assertIn(str(result),log)
        missing = folder/"ಕಾಣೆಯಾಗಿದೆ ñ.png"
        self.assertIn(str(missing),self.run_app("edit",missing,"x.png","gray",code=1))
        out = self.folder/"ಸಂಗ್ರಹ été 月"
        log = self.run_app("batch",folder,out,"gray")
        self.assertIn("5 succeeded, 0 failed",log)
        self.assertIn(str(out/(stem+".png")),log)
        self.assertEqual(len(list(out.glob("*.png"))),5)
        self.assertEqual(original.read_bytes(),self.original)

    def symlink(self, alias, target):
        try:
            alias.symlink_to(target)
        except OSError as e:
            if os.name == "nt" and e.winerror in (1,50,1314):
                self.skipTest(f"Windows symlink creation unavailable (WinError {e.winerror})")
            raise

    def test_symlink_destination(self):
        alias = self.folder/"alias.ppm"
        self.symlink(alias,self.source)
        self.run_app("edit",self.source,alias,"invert",code=1)
        self.assertTrue(alias.is_symlink())
        self.assertEqual(self.source.read_bytes(),self.original)

    def test_dangling_destination(self):
        alias = self.folder/"broken.png"
        missing = self.folder/"missing.png"
        self.symlink(alias,missing)
        self.run_app("edit",self.source,alias,"invert",code=1)
        self.assertTrue(alias.is_symlink())
        self.assertFalse(missing.exists())

    def test_hardlink(self):
        alias = self.folder/"other.ppm"
        try:
            os.link(self.source,alias)
        except OSError as e:
            if os.name == "nt" and e.winerror in (1,5,50,1314):
                self.skipTest(f"Hard-link fixture unavailable (WinError {e.winerror})")
            raise
        self.run_app("edit",self.source,alias,"invert",code=1)
        self.assertTrue(os.path.samefile(alias,self.source))
        self.assertEqual(alias.read_bytes(),self.original)

    def test_lexical_alias(self):
        (self.folder/"sub").mkdir()
        self.run_app("edit",self.source,self.folder/"sub"/".."/"input.ppm","invert",code=1)
        self.assertEqual(self.source.read_bytes(),self.original)

    if os.name == "nt":
        def test_native_console_unicode(self):
            (self.folder/"ಚಿತ್ರ café 東京.ppm").write_bytes(self.original)
            start = subprocess.STARTUPINFO()
            start.dwFlags |= subprocess.STARTF_USESHOWWINDOW
            start.wShowWindow = subprocess.SW_HIDE
            subprocess.run([sys.executable,str(Path(__file__).with_name("windows_console.py").resolve()),str(APP)],
                           cwd=self.folder,creationflags=subprocess.CREATE_NEW_CONSOLE,startupinfo=start,
                           timeout=40,check=True)
            self.assertEqual(self.first("保存 résumé 🖼.ppm"),["243","221","199"])

    def test_concurrent_batch_keeps_both(self):
        src = self.folder/"src"
        src.mkdir()
        (src/"same.ppm").write_bytes(self.original)
        out = self.folder/"exports"
        with concurrent.futures.ThreadPoolExecutor(max_workers=2) as pool:
            results = list(pool.map(lambda _: self.run_app("batch",src,out,"invert"),range(2)))
        self.assertTrue(all("1 succeeded, 0 failed" in msg for msg in results))
        self.assertEqual(sorted(p.name for p in out.iterdir()),["same-2.png","same.png"])
        self.assertEqual((out/"same.png").read_bytes(),(out/"same-2.png").read_bytes())

    def test_cleanup_after_failed_publication(self):
        # Wait for the staged encoder file, then occupy the final name while the
        # encoder writes a large ASCII image. This exercises failure after staging.
        dest = self.folder/"occupied.ppm"
        with subprocess.Popen([str(APP),"edit",str(self.source),str(dest),"resize=2048,2048"],
                              cwd=self.folder,stdout=subprocess.PIPE,stderr=subprocess.PIPE) as p:
            try:
                deadline = time.monotonic()+30
                while not list(self.folder.glob(".pixelforge-tmp-*/data")):
                    self.assertIsNone(p.poll(),"Encoder ended before its staging file was observed")
                    self.assertLess(time.monotonic(),deadline,"Staging file did not appear")
                    time.sleep(.001)
                with dest.open("xb") as f:
                    f.write(b"winner")
                stdout,stderr = p.communicate(timeout=60)
                self.assertEqual(p.returncode,1,(stdout,stderr))
            finally:
                if p.poll() is None: p.kill()
        self.assertEqual(dest.read_bytes(),b"winner")
        self.assertEqual(list(self.folder.glob(".pixelforge-tmp-*")),[])


if __name__ == "__main__":
    unittest.main(verbosity=2)
