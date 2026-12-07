#!/usr/bin/env python3
"""Compares ZamanKit's calendar math with independent references (ref.py, Python's datetime/calendar).
Covers every day 1900-2099 (Gregorian) and 1300-1499 (Jalali): conversions both ways, round trips,
day of week, day of year, MJD, JDN, leap years and month lengths."""
import calendar, datetime, os, subprocess, sys, tempfile
from ref import g2j, j2g, j_leap

here = os.path.dirname(os.path.abspath(__file__))
exe = os.path.join(tempfile.mkdtemp(), "dump_calendar")
subprocess.check_call(["g++", "-std=c++11", "-O1", "-I", os.path.join(here, "../../src"), "-o", exe,
                       os.path.join(here, "dump_calendar.cpp"), os.path.join(here, "../../src/ZamanCalendar.cpp")])
lines = subprocess.check_output([exe], text=True).splitlines()

bad = 0
def fail(*a):
    global bad
    bad += 1
    if bad <= 10: print("FAIL", *a)

E = datetime.date(1858, 11, 17)
for line in lines:
    p = line.split(); k = p[0]; v = list(map(int, p[1:]))
    if k == "G":
        gy, gm, gd, jy, jm, jd, mjd, jdn, dow, doy = v
        d = datetime.date(gy, gm, gd)
        if (jy, jm, jd) != g2j(d): fail("G2J", d, (jy, jm, jd), g2j(d))
        if mjd != (d - E).days: fail("MJD", d, mjd)
        if jdn != d.toordinal() + 1721425: fail("JDN", d, jdn)
        if dow != d.isoweekday() % 7: fail("DOW", d, dow)
        if doy != d.timetuple().tm_yday: fail("DOY", d, doy)
    elif k == "J":
        jy, jm, jd, gy, gm, gd, by, bm, bd, valid, ok, rt = v
        if datetime.date(gy, gm, gd) != j2g(jy, jm, jd): fail("J2G", (jy, jm, jd), (gy, gm, gd), j2g(jy, jm, jd))
        if (by, bm, bd) != (jy, jm, jd): fail("round trip", (jy, jm, jd), (by, bm, bd))
        if not (valid and ok and rt): fail("valid/day-of-year", (jy, jm, jd), valid, ok, rt)
    elif k == "LJ":
        if bool(v[1]) != j_leap(v[0]): fail("Jalali leap", v)
    elif k == "LG":
        y = v[0]
        if bool(v[1]) != calendar.isleap(y): fail("Gregorian leap", y)
        for m in range(1, 13):
            if v[1 + m] != calendar.monthrange(y, m)[1]: fail("month length", y, m, v[1 + m])

print(f"checked {len(lines)} lines ->", "ALL PASS" if bad == 0 else f"{bad} FAILURES")
sys.exit(1 if bad else 0)
