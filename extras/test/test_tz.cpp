// Host unit tests for the time zone engine (TzRule).
//
// Build and run:
//   g++ -std=c++11 -Wall -Wextra -I../src test_tz.cpp ../src/TzRule.cpp -o test_tz
//   ./test_tz

#include <stdio.h>
#include <string.h>

#include "TzRule.h"

using namespace zamankit;

static int g_fail = 0;
#define CHECK(cond)                                          \
  do {                                                       \
    if (!(cond)) {                                           \
      printf("FAIL line %d: %s\n", __LINE__, #cond);         \
      ++g_fail;                                              \
    }                                                        \
  } while (0)

static int64_t utc(int y, int mo, int d, int h = 0, int mi = 0, int s = 0) {
  return daysFromCivil(y, mo, d) * 86400 + h * 3600 + mi * 60 + s;
}

static LocalTime lt(int y, int mo, int d, int h, int mi, int s) {
  LocalTime t;
  t.year = y;
  t.month = (uint8_t)mo;
  t.day = (uint8_t)d;
  t.hour = (uint8_t)h;
  t.minute = (uint8_t)mi;
  t.second = (uint8_t)s;
  return t;
}

int main() {
  // --- civil calendar helpers ----------------------------------------------
  CHECK(daysFromCivil(1970, 1, 1) == 0);
  CHECK(daysFromCivil(2024, 3, 10) * 86400 + 7 * 3600 == 1710054000LL);
  CHECK(daysFromCivil(1969, 12, 31) == -1);
  CHECK(unixFromCivil(1970, 1, 1, 0, 0, 0) == 0);
  CHECK(unixFromCivil(2024, 3, 10, 7, 0, 0) == 1710054000LL);
  CHECK(unixFromCivil(2000, 2, 29, 23, 59, 59) == 951868799LL);
  CHECK(unixFromCivil(2038, 1, 19, 3, 14, 8) == 2147483648LL);  // beyond 32 bit
  CHECK(unixFromCivil(1969, 12, 31, 23, 59, 59) == -1);
  CHECK(unixFromCivil(2016, 12, 31, 23, 59, 60) == unixFromCivil(2017, 1, 1, 0, 0, 0));  // second 60 rolls over
  {
    int32_t y;
    unsigned m, d;
    civilFromDays(daysFromCivil(2040, 2, 29), y, m, d);
    CHECK(y == 2040 && m == 2 && d == 29);
    civilFromDays(-1, y, m, d);
    CHECK(y == 1969 && m == 12 && d == 31);
  }
  CHECK(isLeapYear(2024) && !isLeapYear(2100) && isLeapYear(2000));
  CHECK(daysInMonth(2024, 2) == 29 && daysInMonth(2023, 2) == 28);

  // --- parsing ---------------------------------------------------------------
  {
    TzRule t;
    CHECK(t.parse("<+0330>-3:30"));
    CHECK(t.stdOffset == 12600 && !t.hasDst && strcmp(t.stdName, "+0330") == 0);

    CHECK(t.parse("EST5EDT,M3.2.0,M11.1.0"));
    CHECK(t.stdOffset == -18000 && t.dstOffset == -14400 && t.hasDst);
    CHECK(t.start.type == TzRule::Rule::M && t.start.month == 3 &&
          t.start.week == 2 && t.start.wday == 0 && t.start.timeSec == 7200);

    // Default DST rule equals the explicit US rule.
    TzRule a = TzRule::fromString("EST5EDT");
    TzRule b = TzRule::fromString("EST5EDT,M3.2.0,M11.1.0");
    CHECK(a.hasDst && a.start.month == b.start.month && a.end.month == b.end.month &&
          a.start.week == b.start.week && a.end.week == b.end.week);

    CHECK(t.parse("CET-1CEST,M3.5.0,M10.5.0/3"));
    CHECK(t.end.timeSec == 3 * 3600);

    CHECK(t.parse("<+1030>-10:30<+11>-11,M10.1.0,M4.1.0"));
    CHECK(t.stdOffset == 37800 && t.dstOffset == 39600);

    // Rule time with sign and seconds.
    CHECK(t.parse("XST0XDT,J60/-1,300/25:30:15"));
    CHECK(t.start.type == TzRule::Rule::J && t.start.timeSec == -3600);
    CHECK(t.end.type == TzRule::Rule::N && t.end.day == 300 &&
          t.end.timeSec == 25 * 3600 + 30 * 60 + 15);

    // Failures leave the object untouched.
    TzRule keep = TzRule::fromString("CET-1CEST,M3.5.0,M10.5.0/3");
    CHECK(!keep.parse(""));
    CHECK(!keep.parse("EST"));                       // offset required
    CHECK(!keep.parse("AB5"));                       // name too short
    CHECK(!keep.parse("EST5EDT,M13.1.0,M11.1.0"));   // bad month
    CHECK(!keep.parse("EST5EDT,M3.6.0,M11.1.0"));    // bad week
    CHECK(!keep.parse("EST5EDT,M3.2.0"));            // missing end rule
    CHECK(!keep.parse("EST5 junk"));                 // trailing garbage
    CHECK(!keep.parse("<abc"));                      // unterminated name
    CHECK(!keep.parse(nullptr));
    CHECK(keep.stdOffset == 3600 && keep.hasDst);

    // fromString falls back to UTC on error.
    TzRule u = TzRule::fromString("garbage");
    CHECK(u.stdOffset == 0 && !u.hasDst && strcmp(u.stdName, "UTC") == 0);
  }

  // --- no-DST zones ---------------------------------------------------------
  {
    TzRule iran = TzRule::fromString("<+0330>-3:30");
    LocalTime l = toLocal(utc(2024, 1, 1, 0, 0, 0), iran);
    CHECK(l.year == 2024 && l.month == 1 && l.day == 1 && l.hour == 3 &&
          l.minute == 30 && l.second == 0 && !l.isDst &&
          l.utcOffsetSec == 12600 && strcmp(l.abbrev, "+0330") == 0);
    CHECK(l.weekday == 1);  // Monday

    TzRule india = TzRule::fromString("IST-5:30");
    l = toLocal(utc(2024, 6, 15, 20, 45, 0), india);
    CHECK(l.day == 16 && l.hour == 2 && l.minute == 15);  // crosses midnight
  }

  // --- US Eastern 2024: exact transition instants ----------------------------
  {
    TzRule us = TzRule::fromString("EST5EDT,M3.2.0,M11.1.0");
    int64_t s = 0, e = 0;
    CHECK(us.transitions(2024, s, e));
    CHECK(s == 1710054000LL);  // 2024-03-10 07:00:00Z (02:00 EST)
    CHECK(e == 1730613600LL);  // 2024-11-03 06:00:00Z (02:00 EDT)

    LocalTime l = toLocal(s - 1, us);
    CHECK(!l.isDst && l.hour == 1 && l.minute == 59 && l.second == 59 &&
          l.day == 10 && strcmp(l.abbrev, "EST") == 0);
    l = toLocal(s, us);
    CHECK(l.isDst && l.hour == 3 && l.minute == 0 && l.utcOffsetSec == -14400 &&
          strcmp(l.abbrev, "EDT") == 0);
    l = toLocal(e - 1, us);
    CHECK(l.isDst && l.hour == 1 && l.minute == 59 && l.day == 3);
    l = toLocal(e, us);
    CHECK(!l.isDst && l.hour == 1 && l.minute == 0 && l.day == 3);  // repeated hour
    CHECK(l.weekday == 0);                                          // Sunday
  }

  // --- Central Europe 2024 ---------------------------------------------------
  {
    TzRule cet = TzRule::fromString("CET-1CEST,M3.5.0,M10.5.0/3");
    int64_t s = 0, e = 0;
    CHECK(cet.transitions(2024, s, e));
    CHECK(s == 1711846800LL);  // 2024-03-31 01:00:00Z
    CHECK(e == 1729990800LL);  // 2024-10-27 01:00:00Z
    CHECK(toLocal(s, cet).hour == 3 && toLocal(s - 1, cet).hour == 1);
    CHECK(toLocal(e - 1, cet).hour == 2 && toLocal(e, cet).hour == 2);
    CHECK(toLocal(e - 1, cet).isDst && !toLocal(e, cet).isDst);
  }

  // --- Southern hemisphere: Sydney ------------------------------------------
  {
    TzRule syd = TzRule::fromString("AEST-10AEDT,M10.1.0,M4.1.0/3");
    int64_t s = 0, e = 0;
    CHECK(syd.transitions(2024, s, e));
    CHECK(s > e);
    CHECK(s == utc(2024, 10, 5, 16, 0, 0));  // 02:00 AEST on Oct 6
    CHECK(e == utc(2024, 4, 6, 16, 0, 0));   // 03:00 AEDT on Apr 7
    CHECK(toLocal(utc(2024, 1, 15, 12), syd).isDst);   // January: summer
    CHECK(!toLocal(utc(2024, 7, 15, 12), syd).isDst);  // July: winter
    CHECK(toLocal(utc(2023, 12, 31, 13), syd).isDst);  // New Year boundary
    CHECK(toLocal(utc(2024, 12, 31, 13), syd).isDst);
    CHECK(toLocal(utc(2024, 1, 1, 0), syd).hour == 11);
  }

  // --- Half-hour DST (Lord Howe) ---------------------------------------------
  {
    TzRule lh = TzRule::fromString("<+1030>-10:30<+11>-11,M10.1.0,M4.1.0");
    CHECK(toLocal(utc(2024, 1, 15, 0), lh).utcOffsetSec == 39600);
    CHECK(toLocal(utc(2024, 7, 15, 0), lh).utcOffsetSec == 37800);
  }

  // --- J and N rules, leap year ---------------------------------------------
  {
    TzRule j = TzRule::fromString("XST0XDT,J60/0,J300/0");
    int64_t s = 0, e = 0;
    CHECK(j.transitions(2024, s, e));
    CHECK(s == utc(2024, 3, 1));   // J60 is March 1 even in a leap year
    CHECK(j.transitions(2023, s, e) && s == utc(2023, 3, 1));
    TzRule n = TzRule::fromString("XST0XDT,59/0,300/0");
    CHECK(n.transitions(2024, s, e) && s == utc(2024, 2, 29));  // N59 counts Feb 29
    CHECK(n.transitions(2023, s, e) && s == utc(2023, 3, 1));
  }

  // --- Last-week rule in a short month and weekday math ---------------------
  {
    TzRule t = TzRule::fromString("XST0XDT,M2.5.0/0,M11.1.0/0");  // last Sunday of Feb
    int64_t s = 0, e = 0;
    CHECK(t.transitions(2024, s, e) && s == utc(2024, 2, 25));    // leap year
    CHECK(t.transitions(2026, s, e) && s == utc(2026, 2, 22));
  }

  // --- Edges of time: 1969, beyond 2038 --------------------------------------
  {
    TzRule z;  // UTC
    LocalTime l = toLocal(-1, z);
    CHECK(l.year == 1969 && l.month == 12 && l.day == 31 && l.hour == 23 &&
          l.minute == 59 && l.second == 59 && l.weekday == 3);  // Wednesday
    l = toLocal(0, z);
    CHECK(l.weekday == 4 && l.yearDay == 0);
    l = toLocal(utc(2040, 2, 29, 12), z);
    CHECK(l.year == 2040 && l.month == 2 && l.day == 29 && l.yearDay == 59);
    l = toLocal(utc(2100, 3, 1), z);
    CHECK(l.day == 1 && l.month == 3 && l.yearDay == 59);  // 2100 is not leap
    TzRule us = TzRule::fromString("EST5EDT");
    CHECK(toLocal(utc(2045, 7, 1), us).isDst);
  }

  // --- toUtc: Ok, Ambiguous, Nonexistent -------------------------------------
  {
    TzRule us = TzRule::fromString("EST5EDT,M3.2.0,M11.1.0");

    ToUtcResult r = toUtc(lt(2024, 7, 4, 12, 0, 0), us);
    CHECK(r.status == ToUtcStatus::Ok && r.isDst && r.utcSec == utc(2024, 7, 4, 16));
    r = toUtc(lt(2024, 1, 4, 12, 0, 0), us);
    CHECK(r.status == ToUtcStatus::Ok && !r.isDst && r.utcSec == utc(2024, 1, 4, 17));

    // Repeated hour on 2024-11-03: 01:30 happens in EDT and again in EST.
    r = toUtc(lt(2024, 11, 3, 1, 30, 0), us);
    CHECK(r.status == ToUtcStatus::Ambiguous && r.isDst &&
          r.utcSec == utc(2024, 11, 3, 5, 30));
    r = toUtc(lt(2024, 11, 3, 1, 30, 0), us, /*preferStd=*/true);
    CHECK(r.status == ToUtcStatus::Ambiguous && !r.isDst &&
          r.utcSec == utc(2024, 11, 3, 6, 30));

    // Skipped hour on 2024-03-10: 02:30 does not exist.
    r = toUtc(lt(2024, 3, 10, 2, 30, 0), us);
    CHECK(r.status == ToUtcStatus::Nonexistent && r.isDst &&
          r.utcSec == utc(2024, 3, 10, 7, 30));
    CHECK(toLocal(r.utcSec, us).hour == 3);  // lands on 03:30 EDT

    // Southern hemisphere gap and overlap.
    TzRule syd = TzRule::fromString("AEST-10AEDT,M10.1.0,M4.1.0/3");
    r = toUtc(lt(2024, 10, 6, 2, 30, 0), syd);
    CHECK(r.status == ToUtcStatus::Nonexistent);
    r = toUtc(lt(2024, 4, 7, 2, 30, 0), syd);
    CHECK(r.status == ToUtcStatus::Ambiguous);

    // No-DST zone: always Ok.
    TzRule iran = TzRule::fromString("<+0330>-3:30");
    r = toUtc(lt(2024, 1, 1, 3, 30, 0), iran);
    CHECK(r.status == ToUtcStatus::Ok && r.utcSec == utc(2024, 1, 1));

    // Arithmetic normalization: day 32 rolls over.
    r = toUtc(lt(2024, 1, 32, 0, 0, 0), TzRule());
    CHECK(r.utcSec == utc(2024, 2, 1));
  }

  // --- Round trip over several zones and years -------------------------------
  {
    const char* zones[] = {
        "UTC0",
        "<+0330>-3:30",
        "EST5EDT,M3.2.0,M11.1.0",
        "CET-1CEST,M3.5.0,M10.5.0/3",
        "AEST-10AEDT,M10.1.0,M4.1.0/3",
        "<+1030>-10:30<+11>-11,M10.1.0,M4.1.0",
        "IST-1GMT0,M10.5.0,M3.5.0/1",  // Dublin: negative DST
        "NST3:30NDT,M3.2.0,M11.1.0",   // Newfoundland
    };
    long checked = 0;
    for (size_t zi = 0; zi < sizeof(zones) / sizeof(zones[0]); ++zi) {
      TzRule tz = TzRule::fromString(zones[zi]);
      for (int64_t t = utc(2023, 1, 1); t < utc(2026, 1, 1); t += 900) {
        LocalTime l = toLocal(t, tz);
        ToUtcResult r = toUtc(l, tz, /*preferStd=*/!l.isDst);
        if (r.utcSec != t || r.isDst != l.isDst || r.status == ToUtcStatus::Nonexistent) {
          printf("round trip mismatch: zone %s t=%lld got %lld\n", zones[zi],
                 (long long)t, (long long)r.utcSec);
          ++g_fail;
          break;
        }
        ++checked;
      }
    }
    CHECK(checked > 100000);
  }

  if (g_fail == 0) printf("All TZ tests passed.\n");
  return g_fail ? 1 : 0;
}
