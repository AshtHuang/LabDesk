"""Use live local time, never change the computer clock. Optional --rollover waits up to 70 s."""
from test_gui import ROOT, gui, cli, user, wait, window
from datetime import datetime
from pathlib import Path
import ctypes as ct
import subprocess, tempfile, time, shutil, sys

def run(folder, rollover=False, capture=None):
    start = subprocess.STARTUPINFO()
    start.dwFlags |= subprocess.STARTF_USESHOWWINDOW
    start.wShowWindow = 0
    shutil.copy2(gui,folder/gui.name)
    proc = subprocess.Popen([str(folder/gui.name)], cwd=folder, startupinfo=start)
    try:
        h = wait(lambda: window(proc,"LabDeskWindow"))
        def control(i):
            return user.GetDlgItem(h,i)
        def click(i,confirm=False):
            c = wait(lambda:control(i))
            if confirm:
                user.PostMessageW(c,0xF5,0,0)
                box=wait(lambda: window(proc,"#32770"))
                user.PostMessageW(box,0x111,6,0)
                wait(lambda:not window(proc,"#32770"))
                user.SendMessageW(h,0,0,0)
            else:
                user.SendMessageW(c,0xF5,0,0)
            time.sleep(.1)
        def write(i,text):
            s=ct.create_unicode_buffer(text)
            user.SendMessageW(wait(lambda:control(i)),12,0,ct.addressof(s))
        def check(label,ok):
            if not ok: raise AssertionError(label)
            print("PASS",label,flush=True)
        def shot(n):
            if capture: capture(h,n)
        def text(i):
            s=ct.create_unicode_buffer(200)
            user.SendMessageW(wait(lambda:control(i)),13,len(s),ct.addressof(s))
            return s.value
        def slot():
            return [text(i) for i in (201,202,203)]
        def expected():
            now=datetime.now()
            return [now.strftime("%Y-%m-%d"),now.strftime("%H:%M"),
                    "24:00" if now.hour==23 else f"{now.hour+1:02}:{now.minute:02}"]
        state=folder/"lab_state.txt"
        user.MoveWindow(h,0,0,1160,818,True)
        click(118)
        check("startup follows PC clock",wait(lambda:slot()==expected()) and text(125)=="实时跟随")
        shot("empty")
        click(126)
        check("today sample local hour",wait(lambda:slot()==expected()) and text(125)=="实时跟随" and control(305))
        shot("live")
        if rollover:
            initial=slot()
            write(204,"S3")
            until=time.monotonic()+70
            while time.monotonic()<until and slot()==initial: time.sleep(.2)
            check("actual minute rollover preserves search",slot()!=initial and slot()==expected() and text(204)=="S3")
            write(204,"")
        click(102)
        shot("records")
        click(101)
        write(201,"2050-03-15")
        write(202,"14:00")
        write(203,"15:00")
        click(107)
        user.SendMessageW(h,0x1e,0,0)
        check("manual slot remains pinned",slot()==["2050-03-15","14:00","15:00"] and text(125)=="回到现在")
        click(125)
        check("return to now",wait(lambda:slot()==expected()) and text(125)=="实时跟随")
        click(301)
        write(207,"StudentC")
        write(201,"2001-01-01")
        click(110)
        check("past request stays in form",control(207))
        click(125)
        check("borrow shortcut preserves alias",slot()==expected() and text(207)=="StudentC")
        click(111)
        click(105)
        check("sample persisted with local date",("StudentA|"+datetime.now().strftime("%Y-%m-%d")).encode() in state.read_bytes())
        state.write_bytes(b"LAB1\nE|A|Meter\nE|B|Scope\nL|A|Z|2001-01-01|08:00|09:00|1\nL|B|Q|2098-02-01|12:30|13:30|1\nEND\n")
        click(103);click(106,True)
        check("overdue device unavailable",not control(300) and control(301))
        click(121)
        check("only free excludes overdue",control(300) and not control(301))
        click(102)
        shot("late")
        click(301,True)
        click(101)
        check("return releases overdue device",control(300) and control(301))
        click(105,True)
        check("saved original historical date",b"|2001-01-01|08:00|09:00|0" in state.read_bytes())
        user.PostMessageW(h,16,0,0)
        proc.wait(timeout=5)
    finally:
        if proc.poll() is None:
            proc.kill()
            proc.wait()

def verify(rollover=False,capture=None):
    with tempfile.TemporaryDirectory(dir=ROOT) as tmp:
        folder=Path(tmp)
        shutil.copy2(cli,folder/cli.name)
        shutil.copyfile(ROOT/"sample.lab",folder/"sample.lab")
        run(folder,rollover,capture)
        (folder/"lab_state.txt").write_bytes(b"LAB1\nE|A|Meter\nL|A|Late|2000-01-01|08:00|09:00|1\nEND\n")
        attempt=b"6\n3\nA\nZ\nnow\n2\nnow\n4\n1\n5\n0\n"
        reply=subprocess.run([str(folder/cli.name)],input=attempt,cwd=folder,capture_output=True,check=True,timeout=5).stdout
        if b"REJECT overdue equipment" not in reply or b"A Meter: OVERDUE" not in reply or b"OK returned" not in reply:
            raise AssertionError(reply)
        print("PASS default CLI blocks overdue before return",flush=True)
        payload=b"6\n3\nA\nZ\n2000-01-01\n00:00\n00:30\n3\nA\nZ\nnow\n2\nnow\n0\n"
        out=subprocess.run([str(folder/cli.name),"--live"],input=payload,cwd=folder,capture_output=True,check=True,timeout=5).stdout
        if b"REJECT start in past" not in out or b"OK reserved #2" not in out or b"A Meter: BUSY" not in out:
            raise AssertionError(out)
        print("PASS live CLI past and now",flush=True)

if __name__=="__main__":
    verify("--rollover" in sys.argv)
