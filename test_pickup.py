"""End-to-end rehearsal in an isolated Windows working directory."""
from test_gui import ROOT, gui, cli, user, wait, window
import ctypes as ct
import subprocess, tempfile, time, shutil
from pathlib import Path

def run(folder, second=False, capture=None):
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
        user.MoveWindow(h,0,0,1160,818,True)
        click(118);click(114)
        for i in (301,302,304):
            click(i);write(207,"StudentC")
            if i==304:
                write(202,"11:00");write(203,"12:00")
            click(110)
        click(102)
        check("future cancellation and ready actions",text(300)=="取消预约" and text(301)=="确认领取" and control(502))
        shot("ready")
        click(300,True)
        check("cancel ends reservation",not control(300))
        click(302,True)
        check("collected",text(302)=="提前归还" and not control(502))
        click(250)
        check("uncollected expires, picked stays",not control(301) and text(302)=="提前归还")
        click(105)
        check("save lifecycle",state.read_bytes().splitlines()[-4:][0].endswith(b"|A"))
        click(302,True)
        shot("done")
        click(105,True)
        check("early return, expiry and cancellation saved",[x[-1:] for x in state.read_bytes().splitlines()[-4:-1]]==[b"E",b"X",b"C"])
        click(101);write(202,"10:15");write(203,"10:30");click(107);click(121)
        check("released inventory",control(303) and not control(304))
        click(103);click(106,True);click(102)
        check("reopen final history",not any(control(i) for i in (300,301,302)) and control(303))
        user.PostMessageW(h,16,0,0)
        proc.wait(timeout=6)
    finally:
        if proc.poll() is None:
            proc.kill()
            proc.wait()

def rehearse(capture=None):
    with tempfile.TemporaryDirectory(dir=ROOT) as tmp:
        folder=Path(tmp)
        shutil.copyfile(ROOT/"sample.lab",folder/"sample.lab")
        run(folder,capture=capture)

if __name__=="__main__": rehearse()
