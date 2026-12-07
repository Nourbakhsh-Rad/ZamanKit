#!/usr/bin/env python3
"""Checks ZamanKit's DST engine (TzRule) against the IANA tz database (Python zoneinfo) for 8 zones, 2008-2037:
every hour, plus the second before / at / after every transition, plus wall-clock -> UTC around every
transition (Python fold=0 semantics: overlap -> first occurrence, gap -> standard offset)."""
import datetime, os, subprocess, sys, tempfile
from zoneinfo import ZoneInfo

here = os.path.dirname(os.path.abspath(__file__))
exe = os.path.join(tempfile.mkdtemp(), "zone_driver")
src = os.path.join(here, "../../src")
subprocess.check_call(["g++", "-std=c++11", "-O2", "-I", src, "-o", exe, os.path.join(here, "zone_driver.cpp"),
                       os.path.join(src, "TzRule.cpp")])

names = ["America/New_York", "America/Los_Angeles", "Europe/Berlin", "Europe/London", "Atlantic/Azores",
         "Europe/Athens", "Australia/Sydney", "Asia/Tehran"]
zi = [ZoneInfo(n) for n in names]
utc = datetime.timezone.utc
def off(z, ts): return int(datetime.datetime.fromtimestamp(ts, z).utcoffset().total_seconds())

t0 = int(datetime.datetime(2008, 1, 1, tzinfo=utc).timestamp())
t1 = int(datetime.datetime(2037, 12, 31, tzinfo=utc).timestamp())
tehran_from = int(datetime.datetime(2023, 1, 1, tzinfo=utc).timestamp())      # Iran abolished DST in 2022
hours = list(range(t0, t1, 3600))

inputs, trans = [], {i: [] for i in range(8)}
for i, z in enumerate(zi):
    prev = off(z, hours[0])
    for ts in hours[1:]:
        o = off(z, ts)
        if o != prev:
            lo, hi = ts - 3600, ts
            while hi - lo > 1:
                mid = (lo + hi) // 2
                if off(z, mid) == prev: lo = mid
                else: hi = mid
            trans[i].append(hi); prev = o
    inputs += [f"U {i} {ts}" for ts in hours]
    for tr in trans[i]:
        inputs += [f"U {i} {tr + d}" for d in (-1, 0, 1)]

for i in range(8):
    for tr in trans[i]:
        o = off(zi[i], tr - 10)
        for step in range(-24, 25):
            w = datetime.datetime(1970, 1, 1) + datetime.timedelta(seconds=tr + o + step * 900)
            inputs.append(f"L {i} {w.year} {w.month} {w.day} {w.hour} {w.minute} {w.second}")

out = subprocess.run([exe], input="\n".join(inputs) + "\n", capture_output=True, text=True, check=True).stdout.splitlines()
bad = 0
def fail(*a):
    global bad
    bad += 1
    if bad <= 12: print("FAIL", *a)

nu = nl = 0
for line in out:
    p = line.split()
    if p[0] == "U":
        z, ts, o = int(p[1]), int(p[2]), int(p[3]) // 60
        if z == 7 and ts < tehran_from: continue
        nu += 1
        exp = off(zi[z], ts)
        if o * 60 != exp: fail("offset", names[z], datetime.datetime.fromtimestamp(ts, utc), o * 60, exp)
        else:
            dt = datetime.datetime.fromtimestamp(ts + exp, utc)
            if tuple(map(int, p[5:11])) != (dt.year, dt.month, dt.day, dt.hour, dt.minute, dt.second): fail("local fields", names[z], ts)
            if int(p[11]) != dt.isoweekday() % 7: fail("weekday", names[z], ts)
    else:
        z, y, mo, d, h, mi, s = map(int, p[1:8]); got = int(p[8])
        naive = datetime.datetime(y, mo, d, h, mi, s)
        exp = int((naive - datetime.datetime(1970, 1, 1)).total_seconds()) - int(naive.replace(tzinfo=zi[z], fold=0).utcoffset().total_seconds())
        if z == 7 and exp < tehran_from: continue
        nl += 1
        if got != exp: fail("local->utc", names[z], naive, got, exp)

print(f"checked {nu} UTC instants, {nl} wall-clock times, {sum(len(v) for v in trans.values())} transitions ->",
      "ALL PASS" if bad == 0 else f"{bad} FAILURES")
sys.exit(1 if bad else 0)
