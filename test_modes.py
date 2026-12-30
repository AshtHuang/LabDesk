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
        if second:
            click(118); click(103); click(106)
            click(120); click(301)
            check("reopen renamed S2",text(206)=="示波器乙")
            click(111); click(302)
            check("repair persists",control(124) and control(123))
            click(111); click(304)
            check("retired persists",control(124) and not control(123))
            click(102)
            check("early #1, active #2, #3 follows clock",bool(control(300))==(__import__("datetime").datetime.now().strftime("%Y-%m-%d %H:%M")<"2027-01-10 11:15") and control(301) and not control(302))
            shot("history")
        else:
            check("mode selection",control(117) and control(118) and not control(105))
            shot("welcome")
            click(117)
            check("guest controls",not any(control(i) for i in (103,104,105,120)))
            click(114)
            shot("home")
            click(121)
            check("guest sees four free",control(303) and not control(304))
            shot("filtered")
            write(204,"S2");click(107)
            check("combine filter and search",control(300) and not control(301))
            click(119);click(118);click(120)
            check("switch preserves six",control(305) and text(300)=="管理")
            click(300);click(122)
            check("block service of reserved S1",control(206) and control(122))
            shot("blocked")
            click(111);click(301);write(206,"示波器乙");click(110)
            click(301)
            check("rename without changing ID",text(206)=="示波器乙")
            click(122);click(301)
            check("maintenance state",control(124) and not control(122))
            click(124);click(302);click(122)
            click(101)
            check("S2 restored and S3 blocked",control(301) and not control(302))
            click(121)
            check("only three free after repair flag",control(302) and not control(303))
            click(120);click(304);click(123,True)
            shot("managed")
            click(101)
            check("retired hidden",not control(305) and control(304))
            click(119);click(117);click(300);write(207,"StudentC");click(110)
            check("guest conflict",control(207))
            shot("conflict")
            write(202,"11:00");write(203,"12:00");click(110)
            check("guest adjacency",control(204))
            click(119);click(118);click(105)
            first=state.read_bytes()
            check("first LAB3 save",first.startswith(b"LAB3\n") and first.count(b"|1\n")==2 and first.count(b"|P\n")==1)
            click(119);click(117);click(102);click(302,True)
            check("guest return by ID",not control(302) and control(300))
            click(119);click(118);click(105,True)
            check("second LAB3 save",state.read_bytes()==first.replace(b"|1\n",b"|E\n",1))
            click(120);click(304);click(124)
            check("retired device restored",control(305))
            click(103);click(106,True)
            check("reload second state",not control(305))
        user.PostMessageW(h,16,0,0)
        proc.wait(timeout=6)
    finally:
        if proc.poll() is None:
            proc.kill()
            proc.wait()

def rehearse(capture=None):
    with tempfile.TemporaryDirectory(dir=ROOT) as tmp:
        folder=Path(tmp)
        shutil.copy2(cli,folder/cli.name)
        shutil.copyfile(ROOT/"sample.lab",folder/"sample.lab")
        run(folder,capture=capture)
        payload=b"6\n2\n2027-01-10\n10:00\n11:00\n3\nS3\nZ\n2027-01-10\n10:00\n11:00\n5\n0\n"
        old=(folder/"lab_state.txt").read_bytes()
        out=subprocess.run([str(folder/cli.name),"--replay"],input=payload,cwd=folder,capture_output=True,check=True,timeout=5).stdout
        if not (b"MAINTENANCE" in out and b"RETIRED" in out and b"REJECT equipment unavailable" in out
                and b"OK saved" in out and (folder/"lab_state.txt").read_bytes()==old):
            raise AssertionError("CLI interoperability")
        print("PASS LAB3 CLI round trip",flush=True)
        run(folder,True,capture)

if __name__=="__main__":
    rehearse()
