// Host tests for buildPosixTz() / buildTzRule().
//
//   see run_tests.sh for the exact g++ command line

#include <stdio.h>
#include <string.h>

#include "TzBuilder.h"

using namespace zamankit;

static int g_fail = 0;
#define CHECK(cond)                                  \
  do {                                               \
    if (!(cond)) {                                   \
      printf("FAIL line %d: %s\n", __LINE__, #cond); \
      ++g_fail;                                      \
    }                                                \
  } while (0)

static int64_t utc(int y, int mo, int d, int h = 0, int mi = 0, int s = 0) {
  return unixFromCivil(y, mo, d, h, mi, s);
}

// Builds and checks the exact string.
static bool built(const char* expect, int32_t east, const TzTransition* s = nullptr,
                  const TzTransition* e = nullptr, int32_t save = 3600, const char* sn = nullptr,
                  const char* dn = nullptr) {
  char buf[TZ_POSIX_MAX];
  const TzBuildStatus st = buildPosixTz(buf, sizeof buf, east, s, e, save, sn, dn);
  if (st != TzBuildStatus::Ok || strcmp(buf, expect) != 0) {
    printf("  expected \"%s\", got \"%s\" (status %d)\n", expect, buf, (int)st);
    return false;
  }
  return true;
}

static TzBuildStatus statusOf(int32_t east, const TzTransition* s, const TzTransition* e,
                              int32_t save = 3600, const char* sn = nullptr,
                              const char* dn = nullptr) {
  char buf[TZ_POSIX_MAX];
  const TzBuildStatus st = buildPosixTz(buf, sizeof buf, east, s, e, save, sn, dn);
  if (st != TzBuildStatus::Ok) CHECK(buf[0] == '\0');  // output cleared on failure
  return st;
}

int main() {
  // ---- zones without DST --------------------------------------------------
  CHECK(built("<+0330>-3:30", 12600));           // Tehran
  CHECK(built("<+00>0", 0));
  CHECK(built("UTC0", 0, nullptr, nullptr, 3600, "UTC"));
  CHECK(built("<-03>3", -3 * 3600));
  CHECK(built("<+0545>-5:45", 5 * 3600 + 45 * 60));  // Nepal
  CHECK(built("IST-5:30", 5 * 3600 + 30 * 60, nullptr, nullptr, 3600, "IST"));
  CHECK(built("<+14>-14", 14 * 3600));

  // ---- the two ways of the request ---------------------------------------
  {
    // weekday rules: 1st Sunday of March 23:30 .. 3rd Tuesday of October 00:00
    const TzTransition s = TzTransition::weekdayRule(3, 1, TzWeekday::Sunday, 23, 30);
    const TzTransition e = TzTransition::weekdayRule(10, 3, TzWeekday::Tuesday, 0, 0);
    CHECK(built("<+0330>-3:30<+0430>,M3.1.0/23:30,M10.3.2/0", 12600, &s, &e));

    TzRule tz;
    CHECK(buildTzRule(tz, 12600, &s, &e) == TzBuildStatus::Ok);
    int64_t a, b;
    CHECK(tz.transitions(2026, a, b));
    // 2026-03-01 is a Sunday: 23:30 standard time (+3:30) = 20:00 UTC
    CHECK(a == utc(2026, 3, 1, 20, 0, 0));
    // 2026-10-20 is the 3rd Tuesday: 00:00 DST time (+4:30) = 19:30 UTC the day before
    CHECK(b == utc(2026, 10, 19, 19, 30, 0));
  }
  {
    // date rules: 20 March 23:00 .. 18 December 22:00
    const TzTransition s = TzTransition::dateRule(3, 20, 23);
    const TzTransition e = TzTransition::dateRule(12, 18, 22);
    CHECK(built("<+0330>-3:30<+0430>,J79/23,J352/22", 12600, &s, &e));

    TzRule tz;
    CHECK(buildTzRule(tz, 12600, &s, &e) == TzBuildStatus::Ok);
    int64_t a, b;
    // the same calendar dates in a leap year (J rules do not count February 29)
    const int years[2] = {2026, 2028};
    for (int i = 0; i < 2; ++i) {
      CHECK(tz.transitions(years[i], a, b));
      CHECK(a == utc(years[i], 3, 20, 19, 30, 0));   // 23:00 at +3:30
      CHECK(b == utc(years[i], 12, 18, 17, 30, 0));  // 22:00 at +4:30
    }
    // and the offsets around the instants
    bool dst = false;
    CHECK(tz.utcOffsetAt(utc(2026, 3, 20, 19, 29, 59), &dst) == 12600 && !dst);
    CHECK(tz.utcOffsetAt(utc(2026, 3, 20, 19, 30, 0), &dst) == 16200 && dst);
    CHECK(tz.utcOffsetAt(utc(2026, 12, 18, 17, 29, 59), &dst) == 16200 && dst);
    CHECK(tz.utcOffsetAt(utc(2026, 12, 18, 17, 30, 0), &dst) == 12600 && !dst);
  }
  {
    // mixed: a weekday rule to start, a date rule to end
    const TzTransition s = TzTransition::weekdayRule(3, 5, TzWeekday::Friday, 0);
    const TzTransition e = TzTransition::dateRule(9, 22, 24);
    CHECK(built("<+0330>-3:30<+0430>,M3.5.5/0,J265/24", 12600, &s, &e));
  }

  // ---- strings that are known from the tz database ------------------------
  {
    const TzTransition us1 = TzTransition::weekdayRule(3, 2, 0, 2);
    const TzTransition us2 = TzTransition::weekdayRule(11, 1, 0, 2);
    CHECK(built("EST5EDT,M3.2.0,M11.1.0", -5 * 3600, &us1, &us2, 3600, "EST", "EDT"));

    const TzTransition eu1 = TzTransition::weekdayRule(3, 5, 0, 2);
    const TzTransition eu2 = TzTransition::weekdayRule(10, 5, 0, 3);
    CHECK(built("CET-1CEST,M3.5.0,M10.5.0/3", 3600, &eu1, &eu2, 3600, "CET", "CEST"));

    // southern hemisphere
    const TzTransition au1 = TzTransition::weekdayRule(10, 1, 0, 2);
    const TzTransition au2 = TzTransition::weekdayRule(4, 1, 0, 3);
    CHECK(built("AEST-10AEDT,M10.1.0,M4.1.0/3", 10 * 3600, &au1, &au2, 3600, "AEST", "AEDT"));

    // Newfoundland: offset west with minutes
    CHECK(built("NST3:30NDT,M3.2.0,M11.1.0", -(3 * 3600 + 30 * 60), &us1, &us2, 3600, "NST",
                "NDT"));

    // Lord Howe: a DST saving of 30 minutes needs an explicit DST offset
    const TzTransition lh2 = TzTransition::weekdayRule(4, 1, 0, 2);
    CHECK(built("<+1030>-10:30<+11>-11,M10.1.0,M4.1.0", 10 * 3600 + 30 * 60, &au1, &lh2, 1800));

    // negative DST saving (tz database "Eire"): IST is standard, GMT is "DST"
    const TzTransition ie1 = TzTransition::weekdayRule(10, 5, 0, 2);
    const TzTransition ie2 = TzTransition::weekdayRule(3, 5, 0, 1);
    CHECK(built("IST-1GMT0,M10.5.0,M3.5.0/1", 3600, &ie1, &ie2, -3600, "IST", "GMT"));
  }

  // ---- times: default left out, minutes, seconds, negative, large -----------
  {
    TzTransition s = TzTransition::weekdayRule(3, 1, 0, 2);
    TzTransition e = TzTransition::weekdayRule(10, 1, 0, 2, 0, 1);
    CHECK(built("<+01>-1<+02>,M3.1.0,M10.1.0/2:00:01", 3600, &s, &e));
    s.timeSec = -3600;   // 23:00 the day before
    e.timeSec = 25 * 3600 + 15 * 60;  // 25:15 (POSIX allows hours beyond 24)
    CHECK(built("<+01>-1<+02>,M3.1.0/-1,M10.1.0/25:15", 3600, &s, &e));
    s.timeSec = 167 * 3600;
    e.timeSec = -167 * 3600;
    CHECK(built("<+01>-1<+02>,M3.1.0/167,M10.1.0/-167", 3600, &s, &e));
  }

  // ---- names --------------------------------------------------------------
  {
    const TzTransition s = TzTransition::weekdayRule(3, 5, 0, 2);
    const TzTransition e = TzTransition::weekdayRule(10, 5, 0, 3);
    char buf[TZ_POSIX_MAX];
    // two letters are not a plain POSIX name, so "IR" is written <IR>; "IRD" has three letters
    CHECK(built("<IR>-3:30IRD,M3.5.0,M10.5.0/3", 12600, &s, &e, 3600, "IR", "IRD"));
    CHECK(buildPosixTz(buf, sizeof buf, 12600, nullptr, nullptr, 3600, "+0330") ==
          TzBuildStatus::Ok);
    CHECK(strcmp(buf, "<+0330>-3:30") == 0);
    CHECK(statusOf(0, nullptr, nullptr, 3600, "ab") == TzBuildStatus::Ok);  // "ab" -> <ab>
    CHECK(statusOf(0, nullptr, nullptr, 3600, "") == TzBuildStatus::BadName);
    CHECK(statusOf(0, nullptr, nullptr, 3600, "A B") == TzBuildStatus::BadName);
    CHECK(statusOf(0, nullptr, nullptr, 3600, "A,B") == TzBuildStatus::BadName);
    CHECK(statusOf(0, nullptr, nullptr, 3600, "ABCDEFGHIJKL") == TzBuildStatus::BadName);  // 12
    CHECK(statusOf(0, nullptr, nullptr, 3600, "ABCDEFGHIJK") == TzBuildStatus::Ok);        // 11
    CHECK(statusOf(0, &s, &e, 3600, "CET", "bad name") == TzBuildStatus::BadName);
  }

  // ---- errors --------------------------------------------------------------
  {
    const TzTransition ok1 = TzTransition::weekdayRule(3, 5, 0, 2);
    const TzTransition ok2 = TzTransition::weekdayRule(10, 5, 0, 3);
    CHECK(statusOf(0, &ok1, &ok2) == TzBuildStatus::Ok);
    CHECK(statusOf(0, &ok1, nullptr) == TzBuildStatus::BadTransition);  // both or none
    CHECK(statusOf(0, nullptr, &ok2) == TzBuildStatus::BadTransition);

    CHECK(statusOf(25 * 3600, nullptr, nullptr) == TzBuildStatus::BadOffset);
    CHECK(statusOf(-25 * 3600, nullptr, nullptr) == TzBuildStatus::BadOffset);
    CHECK(statusOf(24 * 3600, nullptr, nullptr) == TzBuildStatus::Ok);
    CHECK(statusOf(0, &ok1, &ok2, 0) == TzBuildStatus::BadOffset);       // saving of zero
    CHECK(statusOf(23 * 3600, &ok1, &ok2, 7200) == TzBuildStatus::BadOffset);  // DST beyond +24 h

    const TzTransition badMonth13 = TzTransition::weekdayRule(13, 1, 0, 2);
    CHECK(statusOf(0, &badMonth13, &ok2) == TzBuildStatus::BadTransition);
    const TzTransition badMonth0 = TzTransition::weekdayRule(0, 1, 0, 2);
    const TzTransition badWeek0 = TzTransition::weekdayRule(3, 0, 0, 2);
    const TzTransition badWeek6 = TzTransition::weekdayRule(3, 6, 0, 2);
    const TzTransition badWday7 = TzTransition::weekdayRule(3, 1, 7, 2);
    CHECK(statusOf(0, &badMonth0, &ok2) == TzBuildStatus::BadTransition);
    CHECK(statusOf(0, &badWeek0, &ok2) == TzBuildStatus::BadTransition);
    CHECK(statusOf(0, &badWeek6, &ok2) == TzBuildStatus::BadTransition);
    CHECK(statusOf(0, &badWday7, &ok2) == TzBuildStatus::BadTransition);

    // dates
    const TzTransition feb29 = TzTransition::dateRule(2, 29, 2);
    const TzTransition feb28 = TzTransition::dateRule(2, 28, 2);
    const TzTransition apr31 = TzTransition::dateRule(4, 31, 2);
    const TzTransition day0 = TzTransition::dateRule(4, 0, 2);
    const TzTransition dec31 = TzTransition::dateRule(12, 31, 2);
    const TzTransition jan1 = TzTransition::dateRule(1, 1, 2);
    CHECK(statusOf(0, &feb29, &ok2) == TzBuildStatus::BadTransition);  // cannot be expressed
    CHECK(statusOf(0, &apr31, &ok2) == TzBuildStatus::BadTransition);
    CHECK(statusOf(0, &day0, &ok2) == TzBuildStatus::BadTransition);
    CHECK(statusOf(0, &feb28, &ok2) == TzBuildStatus::Ok);
    // J1 is 1 January, J365 is 31 December, J59 is 28 February (default time 02:00 is left out;
    // the DST offset is left out too when the saving is one hour)
    CHECK(built("<+00>0<+01>,J1,J365", 0, &jan1, &dec31));
    CHECK(built("<+00>0<+01>,J59,M10.5.0/3", 0, &feb28, &ok2));

    // times out of range
    TzTransition t = ok1;
    t.timeSec = 168 * 3600;
    CHECK(statusOf(0, &t, &ok2) == TzBuildStatus::BadTransition);
    t.timeSec = -168 * 3600;
    CHECK(statusOf(0, &t, &ok2) == TzBuildStatus::BadTransition);
    t.kind = 7;  // unknown kind
    t.timeSec = 7200;
    CHECK(statusOf(0, &t, &ok2) == TzBuildStatus::BadTransition);
  }

  // ---- buffer handling ----------------------------------------------------
  {
    char small[8];
    CHECK(buildPosixTz(small, sizeof small, 12600) == TzBuildStatus::BufferTooSmall);
    CHECK(small[0] == '\0');
    char tiny[12];
    CHECK(buildPosixTz(tiny, sizeof tiny, 12600) == TzBuildStatus::BufferTooSmall);  // needs 13
    CHECK(tiny[0] == '\0');
    char exact[13];
    CHECK(buildPosixTz(exact, sizeof exact, 12600) == TzBuildStatus::Ok);
    CHECK(strcmp(exact, "<+0330>-3:30") == 0);
    CHECK(buildPosixTz(nullptr, 10, 0) == TzBuildStatus::BufferTooSmall);
    char zero[1];
    CHECK(buildPosixTz(zero, 0, 0) == TzBuildStatus::BufferTooSmall);

    // the documented size is always enough, even for the longest possible string
    const TzTransition s = TzTransition::weekdayRule(12, 5, 6, 0);
    TzTransition s2 = s, e2 = s;
    s2.timeSec = -(167 * 3600 + 59 * 60 + 59);
    e2.timeSec = 167 * 3600 + 59 * 60 + 59;
    char big[TZ_POSIX_MAX];
    CHECK(buildPosixTz(big, sizeof big, -(23 * 3600 + 59 * 60 + 59), &s2, &e2, 1,
                       "ABCDEFGHIJK", "abcdefghijk") == TzBuildStatus::Ok);
    CHECK(strlen(big) < (size_t)TZ_POSIX_MAX);
    CHECK(statusOf(-(23 * 3600 + 59 * 60 + 59), &s2, &e2, 1) == TzBuildStatus::Ok);
  }

  // ---- every result parses back with the same meaning (sweep) ---------------
  {
    int count = 0;
    for (int east = -12 * 3600; east <= 14 * 3600; east += 900) {
      for (int mode = 0; mode < 3; ++mode) {
        const TzTransition ws = TzTransition::weekdayRule((uint8_t)(1 + (east / 900 + 48) % 12), 1 + (count % 5), count % 7, count % 24, (count * 7) % 60);
        const TzTransition we = TzTransition::weekdayRule((uint8_t)(1 + (east / 900 + 53) % 12), 1 + ((count + 2) % 5), (count + 3) % 7, (count * 5) % 24);
        const TzTransition ds = TzTransition::dateRule((uint8_t)(1 + count % 12), (uint8_t)(1 + count % 28), count % 24);
        const TzTransition de = TzTransition::dateRule((uint8_t)(1 + (count + 6) % 12), (uint8_t)(1 + (count * 3) % 28), (count + 5) % 24, 30);
        const TzTransition* a = mode == 1 ? &ds : &ws;
        const TzTransition* b = mode == 2 ? &de : &we;
        const int32_t save = (count % 4 == 0) ? 1800 : (count % 7 == 0 ? -3600 : 3600);
        TzRule tz;
        CHECK(buildTzRule(tz, east, a, b, save) == TzBuildStatus::Ok);
        CHECK(tz.stdOffset == east && tz.hasDst && tz.dstOffset == east + save);
        ++count;
      }
    }
    CHECK(count > 300);
  }

  if (g_fail == 0) {
    printf("All TZ builder tests passed.\n");
    return 0;
  }
  printf("%d check(s) failed.\n", g_fail);
  return 1;
}
