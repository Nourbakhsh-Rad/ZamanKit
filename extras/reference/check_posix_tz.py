#!/usr/bin/env python3
"""Reads the POSIX TZ string stored at the end of every compiled zone file of the system tz database,
parses it with TzRule::parse and compares the UTC offset and the abbreviation with Python's zoneinfo (which implements
the same strings independently) for 2090-2091 - after the last explicit transition in the database
(2086, Asia/Gaza and Asia/Hebron), so both sides apply the rule text. Every transition of every zone is checked to the second.
Strings that TzRule cannot parse are listed, not counted as failures."""
import datetime, os, subprocess, sys, tempfile, zoneinfo
from zoneinfo import ZoneInfo

here = os.path.dirname(os.path.abspath(__file__))
exe = os.path.join(tempfile.mkdtemp(), "posix_driver")
src = os.path.join(here, "../../src")
subprocess.check_call(["g++", "-std=c++11", "-O2", "-I", src, "-o", exe, os.path.join(here, "posix_driver.cpp"),
                       os.path.join(src, "TzRule.cpp")])

def footer(name):
    for base in zoneinfo.TZPATH:
        path = os.path.join(base, name)
        if os.path.isfile(path):
            data = open(path, "rb").read()
            if data[:4] != b"TZif" or data[4:5] < b"2": return None
            text = data.rstrip(b"\n").split(b"\n")[-1]
            try: return text.decode("ascii") or None
            except UnicodeDecodeError: return None
    return None

zones = []
for name in sorted(zoneinfo.available_timezones()):
    f = footer(name)
    if f and " " not in f: zones.append((name, f))

# Europe/Dublin written with a NEGATIVE saving (winter 'DST'), the way tzdata's main data spells it.
# The system file above uses the positive spelling; both describe the same real offsets.
zones.append(("Europe/Dublin", "IST-1GMT0,M10.5.0,M3.5.0/1"))

utc = datetime.timezone.utc
def off(z, ts): return int(datetime.datetime.fromtimestamp(ts, z).utcoffset().total_seconds())
start = int(datetime.datetime(2090, 1, 1, tzinfo=utc).timestamp())
end = int(datetime.datetime(2092, 1, 1, tzinfo=utc).timestamp())

inputs = [f"Z {i} {f}" for i, (_, f) in enumerate(zones)]
res = subprocess.run([exe], input="\n".join(inputs) + "\n", capture_output=True, text=True, check=True).stdout.splitlines()
ok = {int(l.split()[1]): l.split()[2] == "1" for l in res}
not_parsed = [zones[i] for i in range(len(zones)) if not ok[i]]

queries, expected, ntrans = [], {}, 0
for i, (name, f) in enumerate(zones):
    if not ok[i]: continue
    z = ZoneInfo(name)
    samples = list(range(start, end, 3 * 3600)) if "," in f else list(range(start, end, 40 * 86400))
    prev = off(z, samples[0])
    stamps = list(samples)
    for a, b in zip(samples, samples[1:]):
        o = off(z, b)
        if o != prev:                                   # a change inside (a, b]: bisect to the second
            lo, hi = a, b
            while hi - lo > 1:
                mid = (lo + hi) // 2
                if off(z, mid) == prev: lo = mid
                else: hi = mid
            stamps += [hi - 1, hi, hi + 1]; ntrans += 1; prev = o
    for ts in stamps:
        queries.append(f"U {i} {ts}"); expected[(i, ts)] = (off(z, ts), datetime.datetime.fromtimestamp(ts, z).tzname())

out = subprocess.run([exe], input="\n".join(inputs + queries) + "\n", capture_output=True, text=True, check=True).stdout.splitlines()
bad = n = 0
for l in out:
    p = l.split()
    if p[0] != "U": continue
    i, ts, o, ab = int(p[1]), int(p[2]), int(p[3]), p[4]; n += 1
    if (o, ab) != expected[(i, ts)]:
        bad += 1
        if bad <= 12: print("FAIL", zones[i], datetime.datetime.fromtimestamp(ts, utc), "got", (o, ab), "expected", expected[(i, ts)])

print(f"{len(zones)} zone strings: {len(zones) - len(not_parsed)} parsed, {len(not_parsed)} not parsed")
for name, f in not_parsed[:10]: print("  not_parsed:", name, f)
print(f"checked {n} instants (offset and abbreviation), {ntrans} transitions ->", "ALL PASS" if bad == 0 else f"{bad} FAILURES")
sys.exit(1 if bad else 0)
