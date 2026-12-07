// Host unit tests for TzInfo.h (readable summary of a POSIX TZ string).
//
// Build and run (from this directory):
//   g++ -std=c++11 -Wall -Wextra -I../../src test_tzinfo.cpp ../../src/TzInfo.cpp ../../src/TzRule.cpp -o test_tzinfo
//   ./test_tzinfo

#include <stdio.h>
#include <string.h>

#include "TzInfo.h"
#include "TzRule.h"

using namespace zamankit;

static int g_fail = 0;
#define CHECK(cond)                                  \
  do {                                               \
    if (!(cond)) {                                   \
      printf("FAIL line %d: %s\n", __LINE__, #cond); \
      ++g_fail;                                      \
    }                                                \
  } while (0)

static const int64_t DEC_2026 = 1796428800LL;   // 2026-12-05 00:00:00 UTC
static const int64_t JUL_2026 = 1782907200LL;   // 2026-07-01 12:00:00 UTC

static void testOffsetText() {
  char b[TZ_OFFSET_TEXT_MAX];
  CHECK(formatUtcOffset(0, b, sizeof b) == 6 && strcmp(b, "+00:00") == 0);
  CHECK(formatUtcOffset(12600, b, sizeof b) == 6 && strcmp(b, "+03:30") == 0);
  CHECK(formatUtcOffset(-18000, b, sizeof b) == 6 && strcmp(b, "-05:00") == 0);
  CHECK(formatUtcOffset(-34200, b, sizeof b) == 6 && strcmp(b, "-09:30") == 0);
  CHECK(formatUtcOffset(12 * 3600 + 34 * 60 + 56, b, sizeof b) == 9 && strcmp(b, "+12:34:56") == 0);
  CHECK(formatUtcOffset(50400, b, sizeof b) == 6 && strcmp(b, "+14:00") == 0);
  // too small: nothing written but an empty string
  char s[8] = {'x', 'x', 'x', 'x', 'x', 'x', 'x', 'x'};
  CHECK(formatUtcOffset(12600, s, 5) == 0 && s[0] == '\0');      // "+03:30" needs 7 bytes with the NUL
  CHECK(formatUtcOffset(12600, s, 7) == 6 && strcmp(s, "+03:30") == 0);
  CHECK(formatUtcOffset(12600, s, 6) == 0 && s[0] == '\0');
  CHECK(formatUtcOffset(12600, nullptr, 10) == 0 && formatUtcOffset(12600, s, 0) == 0);
}

static void testRuleText() {
  TzRule tz;
  char b[TZ_RULE_TEXT_MAX];

  CHECK(tz.parse("CET-1CEST,M3.5.0,M10.5.0/3"));
  CHECK(describeRule(tz.start, b, sizeof b) && strcmp(b, "last Sunday of March at 02:00") == 0);
  CHECK(describeRule(tz.end, b, sizeof b) && strcmp(b, "last Sunday of October at 03:00") == 0);

  CHECK(tz.parse("EST5EDT,M3.2.0,M11.1.0"));
  CHECK(describeRule(tz.start, b, sizeof b) && strcmp(b, "second Sunday of March at 02:00") == 0);
  CHECK(describeRule(tz.end, b, sizeof b) && strcmp(b, "first Sunday of November at 02:00") == 0);

  CHECK(tz.parse("<+0330>-3:30<+0430>,M3.1.0/23:30,M10.3.2/0"));
  CHECK(describeRule(tz.start, b, sizeof b) && strcmp(b, "first Sunday of March at 23:30") == 0);
  CHECK(describeRule(tz.end, b, sizeof b) && strcmp(b, "third Tuesday of October at 00:00") == 0);

  CHECK(tz.parse("<+0330>-3:30<+0430>,J79/23,J352/22"));
  CHECK(describeRule(tz.start, b, sizeof b) && strcmp(b, "day 79 of the year, 29 February not counted, at 23:00") == 0);
  CHECK(describeRule(tz.end, b, sizeof b) && strcmp(b, "day 352 of the year, 29 February not counted, at 22:00") == 0);

  CHECK(tz.parse("EST5EDT,60/2,300/2"));
  CHECK(describeRule(tz.start, b, sizeof b) &&
        strcmp(b, "day 60 of the year (0 = 1 January, 29 February counted), at 02:00") == 0);

  CHECK(tz.parse("EST5EDT,M3.2.0/2:30:15,M11.1.0"));
  CHECK(describeRule(tz.start, b, sizeof b) && strcmp(b, "second Sunday of March at 02:30:15") == 0);

  // POSIX extensions: times below 00:00 and beyond 24:00
  CHECK(tz.parse("<-02>2<-01>,M3.5.0/-1,M10.5.0/0"));
  CHECK(describeRule(tz.start, b, sizeof b) && strcmp(b, "last Sunday of March at -01:00") == 0);
  CHECK(tz.parse("EET-2EEST,M3.4.4/50,M10.4.4/50"));
  CHECK(describeRule(tz.start, b, sizeof b) && strcmp(b, "fourth Thursday of March at 50:00") == 0);

  // the longest text fits the buffer
  CHECK(tz.parse("EST5EDT,60/-167:59:59,300/2"));
  CHECK(describeRule(tz.start, b, sizeof b) > 0);
  CHECK(describeRule(tz.start, b, 10) == 0 && b[0] == '\0');
  CHECK(describeRule(tz.start, nullptr, 10) == 0);
}

static void testBerlin() {
  TzInfo i;
  CHECK(describeTz("CET-1CEST,M3.5.0,M10.5.0/3", DEC_2026, i));
  CHECK(i.valid && i.hasDst);
  CHECK(strcmp(i.stdName, "CET") == 0 && i.stdOffsetSec == 3600 && strcmp(i.stdOffsetText, "+01:00") == 0);
  CHECK(strcmp(i.dstName, "CEST") == 0 && i.dstOffsetSec == 7200 && i.dstSaveSec == 3600 &&
        strcmp(i.dstOffsetText, "+02:00") == 0);

  // now: 2026-12-05 01:00:00 CET
  CHECK(i.year == 2026 && i.now.year == 2026 && i.now.month == 12 && i.now.day == 5);
  CHECK(i.now.hour == 1 && i.now.minute == 0 && i.now.weekday == 6 && !i.now.isDst);
  CHECK(strcmp(i.now.abbrev, "CET") == 0 && i.now.utcOffsetSec == 3600);

  // start: 2026-03-29 01:00 UTC = 03:00 CEST
  CHECK(i.start.valid && i.start.toDst && i.start.shiftSec == 3600 && i.start.utcSec == 1774746000LL);
  CHECK(i.start.local.month == 3 && i.start.local.day == 29 && i.start.local.hour == 3 && i.start.local.isDst);
  CHECK(strcmp(i.start.local.abbrev, "CEST") == 0);
  CHECK(strcmp(i.start.rule, "last Sunday of March at 02:00") == 0);

  // end: 2026-10-25 01:00 UTC = 02:00 CET
  CHECK(i.end.valid && !i.end.toDst && i.end.shiftSec == -3600 && i.end.utcSec == 1792890000LL);
  CHECK(i.end.local.month == 10 && i.end.local.day == 25 && i.end.local.hour == 2 && !i.end.local.isDst);
  CHECK(strcmp(i.end.local.abbrev, "CET") == 0);
  CHECK(strcmp(i.end.rule, "last Sunday of October at 03:00") == 0);

  // next, in December, is the start in March of the following year (2027-03-28 01:00 UTC)
  CHECK(i.next.valid && i.next.toDst && i.next.utcSec == 1806195600LL);
  CHECK(i.next.local.year == 2027 && i.next.local.month == 3 && i.next.local.day == 28);

  // in July the next change is the end of DST
  CHECK(describeTz("CET-1CEST,M3.5.0,M10.5.0/3", JUL_2026, i));
  CHECK(i.now.isDst && strcmp(i.now.abbrev, "CEST") == 0 && i.now.hour == 14);
  CHECK(i.next.valid && !i.next.toDst && i.next.utcSec == 1792890000LL);
}

static void testOtherZones() {
  TzInfo i;

  // no DST
  CHECK(describeTz("<+0330>-3:30", DEC_2026, i));
  CHECK(i.valid && !i.hasDst && strcmp(i.stdName, "+0330") == 0 && i.stdOffsetSec == 12600);
  CHECK(strcmp(i.stdOffsetText, "+03:30") == 0 && i.dstName[0] == '\0' && i.dstOffsetText[0] == '\0');
  CHECK(!i.start.valid && !i.end.valid && !i.next.valid);
  CHECK(i.now.hour == 3 && i.now.minute == 30 && i.now.month == 12 && i.now.day == 5 && !i.now.isDst);

  // west of Greenwich
  CHECK(describeTz("EST5EDT,M3.2.0,M11.1.0", DEC_2026, i));
  CHECK(strcmp(i.stdOffsetText, "-05:00") == 0 && strcmp(i.dstOffsetText, "-04:00") == 0);
  CHECK(i.start.utcSec == 1772953200LL && i.end.utcSec == 1793512800LL);
  CHECK(strcmp(i.start.rule, "second Sunday of March at 02:00") == 0);
  CHECK(i.now.day == 4 && i.now.hour == 19);

  // a DST name without rules gets the POSIX default (the US rule), as TzRule does
  CHECK(describeTz("EST5EDT", DEC_2026, i));
  CHECK(i.hasDst && strcmp(i.start.rule, "second Sunday of March at 02:00") == 0 &&
        strcmp(i.end.rule, "first Sunday of November at 02:00") == 0 && i.start.utcSec == 1772953200LL);

  // southern hemisphere: the start is later in the year than the end; in July the next change is the start
  CHECK(describeTz("AEST-10AEDT,M10.1.0,M4.1.0/3", JUL_2026, i));
  CHECK(i.start.utcSec == 1791043200LL && i.end.utcSec == 1775318400LL && i.start.utcSec > i.end.utcSec);
  CHECK(!i.now.isDst && i.next.valid && i.next.toDst && i.next.utcSec == 1791043200LL);

  // negative DST (Europe/Dublin in tzdata)
  CHECK(describeTz("IST-1GMT0,M10.5.0,M3.5.0/1", JUL_2026, i));
  CHECK(i.dstSaveSec == -3600 && i.dstOffsetSec == 0 && strcmp(i.dstOffsetText, "+00:00") == 0);
  CHECK(!i.now.isDst && i.now.hour == 13);
  CHECK(i.next.valid && i.next.toDst && i.next.shiftSec == -3600);

  // half-hour DST and offsets with seconds
  CHECK(describeTz("<+1030>-10:30<+11>-11,M10.1.0,M4.1.0", JUL_2026, i));
  CHECK(i.dstSaveSec == 1800 && strcmp(i.dstOffsetText, "+11:00") == 0);
  CHECK(describeTz("XXX-3:30:15", DEC_2026, i));
  CHECK(i.stdOffsetSec == 12615 && strcmp(i.stdOffsetText, "+03:30:15") == 0);

  // plain UTC from a TzRule (no text)
  TzRule utc;
  describeTz(utc, DEC_2026, i);
  CHECK(i.valid && !i.hasDst && i.stdOffsetSec == 0 && strcmp(i.stdOffsetText, "+00:00") == 0);
}

static void testInvalid() {
  TzInfo i;
  CHECK(!describeTz("garbage", DEC_2026, i));
  CHECK(!i.valid && !i.hasDst && i.stdName[0] == '\0' && i.stdOffsetSec == 0);
  CHECK(!describeTz("", DEC_2026, i));
  CHECK(!describeTz(nullptr, DEC_2026, i));
  // a failed call after a good one resets the structure
  CHECK(describeTz("CET-1CEST,M3.5.0,M10.5.0/3", DEC_2026, i) && i.valid);
  CHECK(!describeTz("garbage", DEC_2026, i) && !i.valid && !i.start.valid && !i.next.valid);
}

// For many zones and times: `next` really is the first change after `utcNow`, `start` and `end` really are changes.
static void testConsistency() {
  static const char* const zones[] = {
      "EST5EDT,M3.2.0,M11.1.0",
      "CET-1CEST,M3.5.0,M10.5.0/3",
      "AEST-10AEDT,M10.1.0,M4.1.0/3",
      "<-02>2<-01>,M3.5.0/-1,M10.5.0/0",
      "EET-2EEST,M3.4.4/50,M10.4.4/50",
      "IST-1GMT0,M10.5.0,M3.5.0/1",
      "<+0330>-3:30<+0430>,J79/23,J352/22",
      "<+1030>-10:30<+11>-11,M10.1.0,M4.1.0",
      "EST5EDT,60/2,300/2"};
  for (unsigned z = 0; z < sizeof zones / sizeof zones[0]; ++z) {
    TzRule tz;
    CHECK(tz.parse(zones[z]));
    for (int64_t now = 1735689600LL; now < 1735689600LL + 2 * 365 * 86400LL; now += 7 * 86400LL + 3601) {
      TzInfo i;
      describeTz(tz, now, i);
      CHECK(i.valid && i.hasDst && i.next.valid && i.start.valid && i.end.valid);
      const int32_t offNow = tz.utcOffsetAt(now);
      CHECK(i.now.utcOffsetSec == offNow);

      // the offset changes exactly at next.utcSec, by shiftSec, and not before
      const int64_t nx = i.next.utcSec;
      CHECK(nx > now);
      CHECK(tz.utcOffsetAt(nx - 1) == offNow);
      CHECK(tz.utcOffsetAt(nx) - tz.utcOffsetAt(nx - 1) == i.next.shiftSec);
      CHECK((i.next.shiftSec > 0) == i.next.toDst || tz.dstOffset < tz.stdOffset);
      for (int64_t t = now; t < nx; t += 3600) CHECK(tz.utcOffsetAt(t) == offNow);
      CHECK(i.next.local.utcOffsetSec == tz.utcOffsetAt(nx));

      // start and end are changes too
      CHECK(tz.utcOffsetAt(i.start.utcSec) - tz.utcOffsetAt(i.start.utcSec - 1) == i.start.shiftSec);
      CHECK(tz.utcOffsetAt(i.end.utcSec) - tz.utcOffsetAt(i.end.utcSec - 1) == i.end.shiftSec);
      CHECK(i.start.toDst && !i.end.toDst && i.start.shiftSec == i.dstSaveSec && i.end.shiftSec == -i.dstSaveSec);
    }
  }
}

int main() {
  testOffsetText();
  testRuleText();
  testBerlin();
  testOtherZones();
  testInvalid();
  testConsistency();
  if (g_fail) {
    printf("%d check(s) failed.\n", g_fail);
    return 1;
  }
  printf("All TZ info tests passed.\n");
  return 0;
}
