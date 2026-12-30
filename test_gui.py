"""Windows integration checks using real LabDesk windows and an isolated LAB1 file."""
from pathlib import Path
import ctypes as ct
from ctypes import wintypes as wt
import subprocess
import tempfile
import shutil
import time

ROOT = Path(__file__).resolve().parent
gui = ROOT / "LabDesk.exe"
cli = ROOT / "lab_loan.exe"
user = ct.WinDLL("user32")
callback = ct.WINFUNCTYPE(wt.BOOL, wt.HWND, wt.LPARAM)
user.GetDlgItem.restype = wt.HWND
user.SendMessageW.argtypes = [wt.HWND, wt.UINT, wt.WPARAM, wt.LPARAM]
user.PostMessageW.argtypes = [wt.HWND, wt.UINT, wt.WPARAM, wt.LPARAM]


def wait(fn):
    for _ in range(160):
        found = fn()
        if found:
            return found
        time.sleep(.025)
    raise AssertionError("window timeout")


def window(proc, cls):
    found = []
    @callback
    def visit(hwnd, unused):
        pid = wt.DWORD()
        user.GetWindowThreadProcessId(hwnd, ct.byref(pid))
        if pid.value == proc.pid:
            name = ct.create_unicode_buffer(128)
            user.GetClassNameW(hwnd, name, 128)
            if name.value == cls:
                found.append(hwnd)
        return True
    user.EnumWindows(visit, 0)
    if proc.poll() is not None:
        raise RuntimeError("LabDesk exited: %s" % proc.returncode)
    return found[0] if found else 0


def run_ui(folder, second=False):
    start = subprocess.STARTUPINFO()
    start.dwFlags |= subprocess.STARTF_USESHOWWINDOW
    start.wShowWindow = 0
    shutil.copy2(gui,folder/gui.name)
    proc = subprocess.Popen([str(folder/gui.name)], cwd=folder, startupinfo=start)
    try:
        h = wait(lambda: window(proc, "LabDeskWindow"))
        def control(idx):
            return user.GetDlgItem(h, idx)
        def click(idx, confirm=False):
            c = wait(lambda: control(idx))
            if confirm:
                user.PostMessageW(c, 0xF5, 0, 0)
                dialog = wait(lambda: window(proc, "#32770"))
                user.PostMessageW(dialog, 0x111, 6, 0)
                wait(lambda: not window(proc, "#32770"))
                time.sleep(.25)
                user.SendMessageW(h, 0, 0, 0)
            else:
                user.SendMessageW(c, 0xF5, 0, 0)
                time.sleep(.13)
        def write(idx, value):
            s = ct.create_unicode_buffer(value)
            user.SendMessageW(wait(lambda: control(idx)), 12, 0, ct.addressof(s))
        def check(name, ok):
            if not ok:
                raise AssertionError(name)
            print("PASS", name, flush=True)
        state = folder / "lab_state.txt"
        user.MoveWindow(h, 0, 0, 1160, 818, True)
        click(118)  # Enter the administrator workspace before the original checks.
        if second:
            click(103)
            click(106)
            click(102)
            check("CLI save to desktop after restart", not control(300) and control(301) and not control(302))
            click(301, True)
            click(105, True)
            check("return restored loan", b"|C\n" in state.read_bytes() and b"|1\n" not in state.read_bytes())
        else:
            click(114)
            check("load sample with six items", control(300) and control(305))
            write(202,"10:30")
            write(203,"10:45")
            click(107)
            check("query new slot releases S4 at 10:30", user.SendMessageW(control(303),14,0,0)==2)
            write(202,"10:00")
            write(203,"11:00")
            click(107)
            click(108)
            check("open calendar",control(109))
            click(108)
            click(102)
            click(103)
            click(101)
            click(104)
            write(205,"S7")
            write(206,"电流表")
            click(110)
            click(105)
            click(113)
            check("pagination next",control(300) and not control(301))
            click(112)
            check("pagination back",control(305))
            before = state.read_bytes()
            check("UTF-8 equipment save","E|S7|电流表\n".encode() in before)
            click(104)
            write(205,"S7")
            write(206,"Dummy")
            click(110)
            check("duplicate stays in form",control(205))
            click(111)
            write(204,"S2")
            click(107)
            check("search by ID",control(300) and not control(301))
            write(204,"")
            click(107)
            click(300)
            write(207,"StudentC")
            click(110)
            check("overlap stays in form",control(207))
            write(202,"11:00")
            write(203,"12:00")
            click(110)
            check("adjacent accepted",control(204))
            click(102)
            click(300,True)
            check("cancel hides action",not control(300) and control(301))
            click(115)
            check("active filter",control(300) and control(301) and not control(302))
            click(105,True)
            after = state.read_bytes()
            check("second save with stable history",after==b"LAB3\n"+b"".join(line+(b"|N" if line.startswith(b"E|") else b"")+b"\n" for line in before.splitlines()[1:-1])+b"L|S1|StudentC|2027-01-10|11:00|12:00|C\nEND\n")
            state.write_bytes((ROOT/"conflict.lab").read_bytes())
            click(103)
            click(106,True)
            click(105,True)
            check("bad load unchanged",state.read_bytes()==after)
        user.PostMessageW(h,16,0,0)
        assert proc.wait(timeout=5)==0
    finally:
        if proc.poll() is None:
            proc.kill()
            proc.wait()


if __name__ == "__main__":
    with tempfile.TemporaryDirectory(dir=ROOT) as tmp:
        folder = Path(tmp)
        shutil.copy2(cli,folder/cli.name)
        shutil.copyfile(ROOT/"sample.lab", folder/"sample.lab")
        run_ui(folder)
        result = subprocess.run([str(folder/cli.name),"--replay"],cwd=folder,input=b"6\n4\n1\n5\n0\n",
                                timeout=6, capture_output=True, check=True)
        assert b"OK loaded" in result.stdout and b"OK returned" in result.stdout and b"OK saved" in result.stdout
        print("PASS desktop save to CLI",flush=True)
        run_ui(folder,True)
