"""Exercise the portable app from an unrelated working directory and move it."""
from test_gui import ROOT, gui, cli, user, wait, window
import ctypes as ct
import subprocess, tempfile, time, shutil
from pathlib import Path

def run(folder, outside, second=False, capture=None):
    start = subprocess.STARTUPINFO()
    start.dwFlags |= subprocess.STARTF_USESHOWWINDOW
    start.wShowWindow = 0
    proc = subprocess.Popen([str(folder/gui.name)], cwd=outside, startupinfo=start)
    try:
        h = wait(lambda: window(proc,"LabDeskWindow"))
        def control(i):
            return user.GetDlgItem(h,i)
        def click(i,confirm=False):
            c = wait(lambda:control(i))
            if confirm:
                user.PostMessageW(c,0xF5,0,0)
                box = wait(lambda:window(proc,"#32770"))
                user.PostMessageW(box,0x111,6,0)
                wait(lambda:not window(proc,"#32770"))
                user.SendMessageW(h,0,0,0)
            else:
                user.SendMessageW(c,0xF5,0,0)
            time.sleep(.08)
        def write(i,text):
            s=ct.create_unicode_buffer(text)
            user.SendMessageW(wait(lambda:control(i)),12,0,ct.addressof(s))
        def check(label,ok):
            if not ok: raise AssertionError(label)
            print("PASS",label,flush=True)
        def shot(name):
            if capture: capture(h,name)
        def text(i):
            s=ct.create_unicode_buffer(200)
            user.SendMessageW(wait(lambda:control(i)),13,len(s),ct.addressof(s))
            return s.value
        state=folder/"lab_state.txt"
        original=(folder/"Example"/"lab_state.txt").read_bytes()
        named=folder/"Save_实验室 1"/"lab_state.txt"
        duplicate=folder/"Save_排练"/"lab_state.txt"
        def count():return user.SendMessageW(control(130),0x146,0,0)
        def choose(name):
            buf=ct.create_unicode_buffer(name)
            n=user.SendMessageW(control(130),0x158,-1,ct.addressof(buf))
            if n<0:raise AssertionError("missing slot "+name)
            user.SendMessageW(control(130),0x14E,n,0)
        user.MoveWindow(h,0,0,1160,818,True)
        click(118);click(103)
        if not second:
            check("default archive available",count()==1)
            shot("archive")
            click(106)
            check("default reads six beside exe",control(305))
            click(103)
            for n in ["../escape","C:\\test","默认存档","folder/file"," "]:
                write(131,n);click(128)
                check("rejected name "+n, count()==1 and not list(folder.glob("Save_*")))
            write(131,"实验室 1");click(128)
            check("new empty slot preserves default",named.read_bytes()==b"LAB1\nEND\n" and state.read_bytes()==original)
            click(127)
            check("one click classroom import",control(305) and text(201)=="2027-01-10" and text(202)=="10:00")
            click(103);click(105,True)
            check("save only to active slot",named.read_bytes()==original)
            click(101);click(104);write(205,"S7");write(206,"电流表");click(110)
            click(103);write(131,"排练");click(129)
            check("save as isolates current edits",b"E|S7|" in duplicate.read_bytes() and named.read_bytes()==original)
            write(131,"实验室 1");click(129)
            check("duplicate name refused",named.read_bytes()==original and count()==3)
            shot("named")
            user.MoveWindow(h,0,0,1004,650,True);shot("small")
            check("bundled sample intact",(folder/"Example"/"lab_state.txt").read_bytes()==original)
        else:
            check("moved archives listed",count()==3)
            choose("排练");click(106)
            click(120);click(113)
            check("S7 survived transfer",control(300) and not control(301))
            click(103)
            named.write_bytes(b"LAB1\nE|X|Part\n")
            choose("实验室 1");click(106,True)
            check("reject malformed named slot",control(130))
            click(105,True)
            check("failed load keeps active slot and S7",b"S7" in duplicate.read_bytes() and b"Part" in named.read_bytes())
            named.write_bytes(original)
            choose("实验室 1");click(106,True)
            click(120);click(113)
            check("switch back to six",control(305))
            check("outside folder unchanged",(outside/"lab_state.txt").read_bytes()==b"outside")
        user.PostMessageW(h,16,0,0)
        proc.wait(timeout=6)
    finally:
        if proc.poll() is None:
            proc.kill()
            proc.wait()

def verify(capture=None):
    with tempfile.TemporaryDirectory(dir=ROOT) as tmp:
        outside=Path(tmp)
        (outside/"lab_state.txt").write_bytes(b"outside")
        folder=outside/"A copy"
        folder.mkdir()
        for src in (gui,cli,ROOT/"sample.lab"):shutil.copy2(src,folder/src.name)
        shutil.copytree(ROOT/"Example",folder/"Example")
        shutil.copy2(folder/"Example"/"lab_state.txt",folder/"lab_state.txt")
        run(folder,outside,capture=capture)
        moved=outside/"另一台电脑 07"
        shutil.copytree(folder,moved)
        run(moved,outside,True)
        o=subprocess.run([str(moved/cli.name),"--replay"],input=b"6\n2\n2027-01-10\n10:00\n11:00\n5\n0\n",cwd=outside,capture_output=True,check=True,timeout=5)
        assert b"OK loaded" in o.stdout and b"S1 " in o.stdout and b"OK saved" in o.stdout
        assert (outside/"lab_state.txt").read_bytes()==b"outside"
        print("PASS CLI reads and writes beside exe")
if __name__=="__main__":
    verify()
