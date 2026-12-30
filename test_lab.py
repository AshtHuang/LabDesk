"""Optional black-box tests. Run: python test_lab.py ./lab_loan"""
from pathlib import Path
from shutil import copy2
from subprocess import run
from tempfile import TemporaryDirectory
import sys

exe = Path(sys.argv[1] if len(sys.argv) > 1 else "lab_loan.exe").resolve()
DATE = "2027-01-10"
ADD = ["1", "S1", "Oscilloscope"]
BOOK = ["3", "S1", "StudentA", DATE, "10:00", "11:00"]
OVERLAP = ["3", "S1", "StudentB", DATE, "10:30", "11:30"]
ADJACENT = ["3", "S1", "StudentB", DATE, "11:00", "12:00"]
QUERY = ["2", DATE, "10:30", "10:45"]

def cli(folder, commands):
    result = run([str(exe)], cwd=folder, text=True, capture_output=True,
                 timeout=5, input="\n".join(commands + ["0", ""]))
    assert result.returncode == 0, result.stderr
    return result.stdout

def check(label, expected, output, absent=()):
    for s in expected:
        assert s in output, (label, "missing", s, output)
    for s in absent:
        assert s not in output, (label, "unexpected", s, output)
    print("PASS", label, "|", " / ".join(expected))

with TemporaryDirectory() as folder:
    exe = Path(copy2(exe, folder)).resolve()  # Portable builds keep saves next to the executable.
    path = Path(folder, "lab_state.txt")
    check("01 Empty initialization", ["No equipment"], cli(folder, QUERY))
    check("02 Add and query", ["OK added", "S1 Oscilloscope: FREE"],
          cli(folder, ADD + QUERY))
    check("03 Exact end boundary", ["OK borrowed #1", "OK borrowed #2"],
          cli(folder, ADD + BOOK + ADJACENT))
    check("04 Overlap unchanged", ["REJECT overlapping loan", "S1 Oscilloscope: BUSY",
                                 "#1 S1 StudentA", "OK borrowed #2"],
          cli(folder, ADD + BOOK + OVERLAP + QUERY + ADJACENT), ["#2 S1 StudentB"])
    check("05 Return and reject repeat", ["OK returned", "REJECT unknown or closed loan",
                                       "S1 Oscilloscope: FREE"],
          cli(folder, ADD + BOOK + ["4","1","4","1"] + QUERY), ["#1 S1 StudentA"])
    check("06 Invalid date and reverse interval", ["REJECT invalid borrower/date/time",
                                                    "S1 Oscilloscope: FREE"],
          cli(folder, ADD + ["3","S1","StudentB","2027-02-29","10:00","11:00",
                            "3","S1","StudentB",DATE,"11:00","10:00"] + QUERY),
          ["OK borrowed"])
    check("07 Different dates do not conflict", ["OK borrowed #1","OK borrowed #2"],
          cli(folder, ADD + BOOK + ["3","S1","StudentC","2027-01-11","10:00","11:00"]))
    check("08 Save in first process", ["OK saved"], cli(folder, ADD + BOOK + ["5"]))
    check("09 Reload in new process", ["OK loaded", "S1 Oscilloscope: BUSY",
                                      "#1 S1 StudentA", "REJECT overlapping loan"],
          cli(folder, ["6"] + QUERY + OVERLAP))
    check("10 Replace save after return", ["OK loaded","OK returned","OK saved"],
          cli(folder, ["6", "4", "1", "5"]))
    check("11 Restored history and stable IDs", ["OK loaded","S1 Oscilloscope: FREE",
                                                "REJECT unknown or closed loan","OK borrowed #2"],
          cli(folder, ["6"] + QUERY + ["4","1"] + BOOK))
    path.write_text("LAB1\nE|S2|Invalid partial file\n", encoding="ascii")
    check("12 Reject corrupt save without replacing live state",
          ["REJECT load failed; state unchanged","S1 Oscilloscope: BUSY","#1 S1 StudentA"],
          cli(folder, ADD + BOOK + ["6"] + QUERY), ["S2 Invalid partial file"])
