"""Drive a private Windows console's Unicode input buffer, including UTF-16 surrogate pairs."""
import ctypes
from ctypes import wintypes as wt
import msvcrt
from pathlib import Path
import subprocess
import sys

class Key(ctypes.Structure):
    _fields_ = [("down",wt.BOOL),("repeat",wt.WORD),("vk",wt.WORD),("scan",wt.WORD),
                ("unit",wt.WORD),("state",wt.DWORD)]

class Record(ctypes.Structure):
    _fields_ = [("type",wt.WORD),("event",Key)]

def run(exe):
    kernel = ctypes.WinDLL("kernel32",use_last_error=True)
    lines = ["1","ಚಿತ್ರ café 東京.ppm","1","5","invert","5","1","保存 résumé 🖼.ppm","3"]
    data = ("\r".join(lines)+"\r").encode("utf-16-le")
    records = []
    for i in range(0,len(data),2):
        unit = int.from_bytes(data[i:i+2],"little")
        for down in (True,False):
            records.append(Record(1,Key(down,1,13 if unit==13 else 0,0,unit,0)))
    with open("CONIN$","rb",buffering=0) as input_file, open("CONOUT$","wb",buffering=0) as output_file:
        handle = wt.HANDLE(msvcrt.get_osfhandle(input_file.fileno()))
        mode = wt.DWORD()
        if not kernel.GetConsoleMode(handle,ctypes.byref(mode)):
            raise ctypes.WinError(ctypes.get_last_error())
        with subprocess.Popen([exe],stdin=input_file,stdout=output_file,stderr=output_file) as child:
            try:
                # Open a write-capable handle specifically for injecting private test keystrokes.
                with open("CONIN$","r+b",buffering=0) as keyboard:
                    written=wt.DWORD()
                    array=(Record*len(records))(*records)
                    if not kernel.WriteConsoleInputW(wt.HANDLE(msvcrt.get_osfhandle(keyboard.fileno())),
                                                     array,len(records),ctypes.byref(written)):
                        raise ctypes.WinError(ctypes.get_last_error())
                    if written.value != len(records): raise RuntimeError("Incomplete console input")
                return child.wait(timeout=25)
            finally:
                if child.poll() is None: child.kill()

if __name__=="__main__":
    sys.exit(run(str(Path(sys.argv[1]).resolve())))
