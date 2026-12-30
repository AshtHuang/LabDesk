"""Additional offline CLI tests. All writes are inside temporary directories."""
import sys
from pathlib import Path
from shutil import copy2
from subprocess import run
from tempfile import TemporaryDirectory

EXE = Path(sys.argv[1] if len(sys.argv) > 1 else "lab_loan.exe").resolve()
DAY = "2027-01-10"
ADD = ["1", "S1", "Oscilloscope"]
ADD2 = ["1", "S2", "Oscilloscope"]
Q = ["2", DAY, "10:30", "10:45"]
FREE = "S1 Oscilloscope: FREE"
BUSY = "S1 Oscilloscope: BUSY"
ONE = "#1 S1 StudentA 2027-01-10 10:00-11:00"
BASE = b"LAB1\nE|S1|Oscilloscope\nL|S1|StudentA|2027-01-10|10:00|11:00|1\nEND\n"
BAD_LOAD = "REJECT load failed; state unchanged"
INVALID = "REJECT invalid borrower/date/time"
OVERLAP = "REJECT overlapping loan"
CLOSED = "REJECT unknown or closed loan"
HEADER = "Active loan numbers:"


def borrow(start="10:00", end="11:00", item="S1", user="StudentA", day=DAY):
    return ["3", item, user, day, start, end]


START = ADD + borrow()


def require(ok, detail):
    if not ok:
        raise AssertionError(detail)


def cli(folder, commands):
    result = run([str(EXE), "--replay"], cwd=folder, text=True, capture_output=True,
                 input="\n".join(commands + ["0", ""]), timeout=5)
    require(result.returncode == 0, (result.returncode, result.stderr))
    # Keep the full ordered sequence of outcomes, including every active record.
    return [line for line in result.stdout.splitlines()
            if line.startswith(("OK ", "REJECT ", "#", HEADER, "No equipment"))
            or line.endswith((": FREE", ": BUSY"))]


def expect(folder, commands, expected):
    actual = cli(folder, commands)
    require(actual == expected, (commands, "expected", expected, "actual", actual))
    return actual


def report(case, detail):
    print("PASS", case, "|", detail, flush=True)


def inventory(folder):
    out = expect(folder, ADD + ADD2 + borrow() + Q + borrow(item="S2") + Q,
                 ["OK added", "OK added", "OK borrowed #1",
                  BUSY, "S2 Oscilloscope: FREE", HEADER, ONE, "OK borrowed #2",
                  BUSY, "S2 Oscilloscope: BUSY", HEADER, ONE,
                  "#2 S2 StudentA 2027-01-10 10:00-11:00"])
    report("A1 same model, independent IDs", " / ".join(out[3:5] + out[7:10]))


def unchanged(folder, path):
    # Save a known state. Reload, reject ONE command, save again and compare
    # every byte (including closed history). Finally prove no loan ID was consumed.
    expect(folder, START + ["5"], ["OK added", "OK borrowed #1", "OK saved"])
    before = path.read_bytes()
    require(before == BASE, before)
    invalid_item = "REJECT invalid or duplicate equipment"
    cases = [
        ("A2 duplicate ID", ["1", "S1", "Other"], invalid_item),
        ("A3 invalid field", ["1", "S2", "Bad|Name"], invalid_item),
        ("A4 invalid query", ["2", DAY, "10:00", "10:00"], "REJECT invalid date/time"),
        ("B1 unknown equipment", borrow(item="S9"), "REJECT unknown equipment"),
        ("B2 blank alias", borrow(user="   "), INVALID),
        ("B3 non-leap date", borrow(day="2100-02-29"), INVALID),
        ("B4 zero length", borrow("11:00", "11:00"), INVALID),
        ("B5 reversed", borrow("11:00", "09:00"), INVALID),
        ("B6 start 24:00", borrow("24:00", "24:00"), INVALID),
        ("B7 bad end", borrow("23:59", "24:01"), INVALID),
        ("B8 unpadded", borrow("9:00", "10:00"), INVALID),
        ("B9 exact overlap", borrow(), OVERLAP),
        ("B10 surrounds", borrow("09:00", "12:00"), OVERLAP),
        ("B11 inside", borrow("10:15", "10:45"), OVERLAP),
        ("B12 left overlap", borrow("09:59", "10:01"), OVERLAP),
        ("B13 right overlap", borrow("10:59", "11:01"), OVERLAP),
        ("B14 zero number", ["4", "0"], CLOSED),
        ("B15 unknown number", ["4", "2"], CLOSED),
        ("B16 non-numeric", ["4", "1x"], CLOSED),
        ("B17 huge number", ["4", "999999999999"], CLOSED),
    ]
    for label, command, error in cases:
        out = expect(folder, ["6"] + command + Q + ["5"] + borrow("11:00", "12:00"),
                     ["OK loaded", error, BUSY, HEADER, ONE, "OK saved", "OK borrowed #2"])
        require(path.read_bytes() == before, (label, "state changed"))
        report(label, out[1] + " / identical LAB1 / " + out[-1])


def boundaries(folder, path):
    out = expect(folder, START + borrow("09:00", "10:00") + borrow("11:00", "12:00")
                 + borrow("23:59", "24:00", day="2000-02-29"),
                 ["OK added"] + ["OK borrowed #" + str(i) for i in range(1, 5)])
    report("B18 adjacent on both sides and leap-day 24:00", " / ".join(out[1:]))
    expect(folder, START + ["4", "1", "5"],
           ["OK added", "OK borrowed #1", "OK returned", "OK saved"])
    before = path.read_bytes()
    require(before == BASE.replace(b"|1\nEND", b"|0\nEND"), before)
    out = expect(folder, ["6", "4", "1", "5"] + Q + borrow(),
                 ["OK loaded", CLOSED, "OK saved", FREE, HEADER, "OK borrowed #2"])
    require(before == path.read_bytes(), "closed history changed")
    report("B19 repeat return and reborrow", out[1] + " / identical LAB1 / " + out[-1])


def twice(folder, path):
    # Both writes occur in ONE process. The second process starts empty.
    out = expect(folder, START + ["5", "4", "1"] + ADD2 + borrow(item="S2", user="StudentB") + ["5"],
                 ["OK added", "OK borrowed #1", "OK saved", "OK returned", "OK added",
                  "OK borrowed #2", "OK saved"])
    require(path.read_bytes() == (
        b"LAB1\nE|S1|Oscilloscope\nE|S2|Oscilloscope\n"
        b"L|S1|StudentA|2027-01-10|10:00|11:00|0\n"
        b"L|S2|StudentB|2027-01-10|10:00|11:00|1\nEND\n"), "wrong final save")
    require(not (folder / "lab_state.txt.tmp").exists(), "leftover temporary file")
    loaded = expect(folder, Q + ["6"] + Q + ["4", "1"] + borrow(),
                    ["No equipment", HEADER, "OK loaded", FREE, "S2 Oscilloscope: BUSY",
                     HEADER, "#2 S2 StudentB 2027-01-10 10:00-11:00", CLOSED, "OK borrowed #3"])
    report("C1 save twice, restart, load latest", str(out.count("OK saved")) +
           " saves / " + " / ".join(loaded[3:5] + loaded[6:]))


def corrupt(folder, path):
    prefix = b"LAB1\nE|X|Meter\n"
    loan = b"L|X|StudentX|2027-01-10|10:00|11:00|1\n"
    end = b"END\n"
    for label, data in [
        ("C2 missing END", prefix + loan),
        ("C3 unknown version", b"LAB2\nEND\n"),
        ("C4 duplicate equipment", prefix + b"E|X|Other\n" + end),
        ("C5 dangling loan", b"LAB1\n" + loan + end),
        ("C6 invalid flag", prefix + loan[:-2] + b"2\n" + end),
        ("C7 overlapping active loans", prefix + loan + loan + end),
        ("C8 invalid closed loan", prefix + b"L|X|Alias|2027-02-29|10:00|11:00|0\n" + end),
        ("C9 trailing data", prefix + end + b"junk\n"),
        ("C10 Ctrl+Z hidden tail", prefix + end + b"\x1aTRAILING\n"),
        ("C11 extra column", prefix + b"E|Y|Meter|\n" + end),
        ("C12 extra empty line", prefix + end + b"\n"),
        ("C13 overlong field", prefix + b"E|Y|" + b"a"*81 + b"\n" + end),
    ]:
        path.write_bytes(data)
        out = expect(folder, START + ["6"] + Q + ["5"],
                     ["OK added", "OK borrowed #1", BAD_LOAD, BUSY, HEADER, ONE, "OK saved"])
        require(path.read_bytes() == BASE, (label, "bad file mutated live state"))
        report(label, out[2] + " / identical LAB1")


def others(folder, path):
    for label, data in [("C14 CRLF", BASE.replace(b"\n", b"\r\n")),
                        ("C15 END without newline", BASE.rstrip(b"\n"))]:
        path.write_bytes(data)
        out = expect(folder, ADD2 + ["6"] + Q, ["OK added", "OK loaded", BUSY, HEADER, ONE])
        report(label, " / ".join(out[1:3]) + " / S2 replaced")
    path.write_bytes(BASE)
    # A directory at the temporary-file path forces open() to fail.
    (folder / "lab_state.txt.tmp").mkdir()
    out = expect(folder, ADD2 + ["5", "6"] + Q,
                 ["OK added", "REJECT save failed", "OK loaded", BUSY, HEADER, ONE])
    require(path.read_bytes() == BASE, "previous save damaged on failed write")
    report("C16 failed save protects old file", " / ".join(out[1:4]))


if __name__ == "__main__":
    with TemporaryDirectory() as temp:
        folder = Path(temp)
        EXE = Path(copy2(EXE, folder)).resolve()  # Portable builds keep saves next to the executable.
        path = folder / "lab_state.txt"
        inventory(folder)
        unchanged(folder, path)
        boundaries(folder, path)
        twice(folder, path)
        corrupt(folder, path)
        others(folder, path)
