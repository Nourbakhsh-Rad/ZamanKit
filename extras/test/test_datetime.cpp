// Host tests for DateTimeFields, DateTimeParse, DateTimeCodec and DateInfo.
//
//   see run_tests.sh for the exact g++ command line

#include <stdio.h>
#include <string.h>

#include "DateInfo.h"
#include "DateTimeCodec.h"
#include "DateTimeParse.h"

using namespace zamankit;

static int g_fail = 0;
#define CHECK(cond)                                  \
  do {                                               \
    if (!(cond)) {                                   \
      printf("FAIL line %d: %s\n", __LINE__, #cond); \
      ++g_fail;                                      \
    }                                                \
  } while (0)

// Parses with parseDateTime and compares the date and time fields.
static bool dt(const char* text, int y, int mo, int d, int h = -1, int mi = 0, int s = 0,
               uint32_t us = 0, const DtOptions& o = DtOptions()) {
  DateTimeFields f;
  const DtStatus st = parseDateTime(text, f, o);
  if (st != DtStatus::Ok || !f.hasDate || f.year != y || f.month != mo || f.day != d) {
    printf("  \"%s\": status %d, got %d-%02d-%02d\n", text, (int)st, (int)f.year, f.month, f.day);
    return false;
  }
  if (h < 0) return !f.hasTime;
  if (!f.hasTime || f.hour != h || f.minute != mi || f.second != s || f.usec != us) {
    printf("  \"%s\": time %02d:%02d:%02d.%06u (hasTime %d)\n", text, f.hour, f.minute, f.second,
           (unsigned)f.usec, f.hasTime);
    return false;
  }
  return true;
}

static DtStatus statusOf(const char* text, const DtOptions& o = DtOptions()) {
  DateTimeFields f;
  return parseDateTime(text, f, o);
}

static int32_t offsetOf(const char* text, bool* has = nullptr) {
  DateTimeFields f;
  const DtStatus st = parseDateTime(text, f);
  if (has) *has = (st == DtStatus::Ok) && f.hasOffset;
  return f.offsetSec;
}

int main() {
  // ---- ISO 8601 ----------------------------------------------------------
  CHECK(dt("2026-03-20", 2026, 3, 20));
  CHECK(dt("2026-03-20T23:00", 2026, 3, 20, 23, 0, 0));
  CHECK(dt("2026-03-20 23:00:15", 2026, 3, 20, 23, 0, 15));
  CHECK(dt("2026-03-20T23:00:15.25", 2026, 3, 20, 23, 0, 15, 250000));
  CHECK(dt("2026-03-20T23:00:15,5", 2026, 3, 20, 23, 0, 15, 500000));
  CHECK(dt("2026-03-20T23:00:15.123456789", 2026, 3, 20, 23, 0, 15, 123456));  // beyond us dropped
  CHECK(dt("  2026-03-20T23:00:15  ", 2026, 3, 20, 23, 0, 15));
  CHECK(dt("20260320", 2026, 3, 20));
  CHECK(dt("20260320T2300", 2026, 3, 20, 23, 0, 0));
  CHECK(dt("20260320T230015", 2026, 3, 20, 23, 0, 15));
  CHECK(dt("20260320 230015", 2026, 3, 20, 23, 0, 15));
  CHECK(dt("2024-02-29", 2024, 2, 29));
  CHECK(dt("2016-12-31T23:59:60Z", 2016, 12, 31, 23, 59, 60));  // leap second
  {
    bool has = false;
    CHECK(offsetOf("2026-03-20T23:00:00Z", &has) == 0 && has);
    CHECK(offsetOf("2026-03-20T23:00:00+03:30", &has) == 12600 && has);
    CHECK(offsetOf("2026-03-20T23:00:00-0500", &has) == -18000 && has);
    CHECK(offsetOf("2026-03-20T23:00:00+05", &has) == 18000 && has);
    CHECK(offsetOf("20260320T230000Z", &has) == 0 && has);
    CHECK(offsetOf("2026-03-20T23:00:00", &has) == 0 && !has);
    CHECK(offsetOf("2026-03-20", &has) == 0 && !has);
  }
  CHECK(statusOf("2026-02-29") == DtStatus::OutOfRange);
  CHECK(statusOf("2026-13-01") == DtStatus::OutOfRange);
  CHECK(statusOf("2026-00-10") == DtStatus::OutOfRange);
  CHECK(statusOf("2026-04-31") == DtStatus::OutOfRange);
  CHECK(statusOf("2026-03-20T24:00") == DtStatus::OutOfRange);
  CHECK(statusOf("2026-03-20T23:60") == DtStatus::OutOfRange);
  CHECK(statusOf("2026-03-20T23:00:61") == DtStatus::OutOfRange);
  CHECK(statusOf("2026-03-20T23:00+24:00") == DtStatus::OutOfRange);
  CHECK(statusOf("") == DtStatus::Empty);
  CHECK(statusOf("   \t ") == DtStatus::Empty);
  CHECK(statusOf(nullptr) == DtStatus::Empty);
  {
    DateTimeFields f;
    CHECK(parseIso8601("20/03/2026", f) == DtStatus::BadFormat);  // not ISO
    CHECK(parseIso8601("2026-3-20", f) == DtStatus::BadFormat);
    CHECK(parseIso8601("2026-03-20x", f) == DtStatus::BadFormat);
    CHECK(parseIso8601("2026-03-20T", f) == DtStatus::BadFormat);
    CHECK(parseIso8601("2026-03-20T2300", f) == DtStatus::BadFormat);  // mixed extended/basic
    CHECK(parseIso8601("2026-03-20T23:00:00", f) == DtStatus::Ok && f.hasTime);
  }

  // ---- numeric dates ------------------------------------------------------
  CHECK(dt("20/03/2026", 2026, 3, 20));
  CHECK(dt("03/04/2026", 2026, 4, 3));                                  // day first by default
  CHECK(dt("03/04/2026", 2026, 3, 4, -1, 0, 0, 0, DtOptions(DateOrder::MDY)));
  CHECK(dt("03/20/2026", 2026, 3, 20, -1, 0, 0, 0, DtOptions(DateOrder::MDY)));
  CHECK(dt("26/03/20", 2026, 3, 20, -1, 0, 0, 0, DtOptions(DateOrder::YMD)));
  CHECK(dt("2026/03/20", 2026, 3, 20));                                // year first is always YMD
  CHECK(dt("2026/03/20", 2026, 3, 20, -1, 0, 0, 0, DtOptions(DateOrder::MDY)));
  CHECK(dt("2026.3.20", 2026, 3, 20));
  CHECK(dt("20.3.26", 2026, 3, 20));
  CHECK(dt("20-03-2026", 2026, 3, 20));
  CHECK(dt("1/2/70", 1970, 2, 1));                                      // pivot 69
  CHECK(dt("1/2/69", 1969, 2, 1));
  CHECK(dt("1/2/68", 2068, 2, 1));
  CHECK(dt("1/2/79", 2079, 2, 1, -1, 0, 0, 0, DtOptions(DateOrder::DMY, 80)));
  CHECK(dt("1/2/80", 1980, 2, 1, -1, 0, 0, 0, DtOptions(DateOrder::DMY, 80)));
  CHECK(statusOf("31/04/2026") == DtStatus::OutOfRange);
  CHECK(statusOf("2026/20/03") == DtStatus::OutOfRange);
  CHECK(statusOf("29/02/2026") == DtStatus::OutOfRange);
  CHECK(dt("29/02/2028", 2028, 2, 29));
  CHECK(statusOf("20/03/202") == DtStatus::BadFormat);                  // 3-digit year
  CHECK(statusOf("20/03") == DtStatus::BadFormat);                      // no year
  CHECK(statusOf("20/03-2026") == DtStatus::BadFormat);                 // mixed separators
  CHECK(statusOf("20/03/2026/1") == DtStatus::TrailingText);
  CHECK(dt("20/03/2026 23:15", 2026, 3, 20, 23, 15, 0));
  CHECK(dt("20/03/2026, 23:15:30", 2026, 3, 20, 23, 15, 30));
  CHECK(dt("20/03/2026 11:30 PM", 2026, 3, 20, 23, 30, 0));
  CHECK(dt("2026-03-20 23:00 +03:30", 2026, 3, 20, 23, 0, 0));          // ISO fails, general parser takes it
  CHECK(offsetOf("2026-03-20 23:00 +03:30") == 12600);

  // ---- month names --------------------------------------------------------
  CHECK(dt("20 March 2026", 2026, 3, 20));
  CHECK(dt("20 mar 2026", 2026, 3, 20));
  CHECK(dt("MAR 20, 2026", 2026, 3, 20));
  CHECK(dt("March 20th, 2026", 2026, 3, 20));
  CHECK(dt("1st Jan 2027", 2027, 1, 1));
  CHECK(dt("20-Mar-26", 2026, 3, 20));
  CHECK(dt("20-Mar-1999", 1999, 3, 20));
  CHECK(dt("2026 Mar 20", 2026, 3, 20));
  CHECK(dt("Sept 5 2026", 2026, 9, 5));
  CHECK(dt("5 Sept. 2026", 2026, 9, 5));
  CHECK(dt("Mar  5 2026", 2026, 3, 5));                                 // __DATE__ style padding
  CHECK(dt("Fri, 20 Mar 2026", 2026, 3, 20));
  CHECK(dt("Mon, 20 Mar 2026", 2026, 3, 20));                           // weekday is ignored
  CHECK(dt("20 Mar 2026 23:00", 2026, 3, 20, 23, 0, 0));
  CHECK(dt("Mar 20, 2026 11:15 pm", 2026, 3, 20, 23, 15, 0));
  CHECK(statusOf("31 Apr 2026") == DtStatus::OutOfRange);
  CHECK(statusOf("20 Foo 2026") == DtStatus::BadFormat);
  CHECK(statusOf("20 Mar") == DtStatus::BadFormat);
  CHECK(statusOf("Mar 20, 2026 at 23:00") == DtStatus::TrailingText);
  CHECK(statusOf("hello") == DtStatus::BadFormat);

  // ---- RFC 2822, HTTP, asctime ---------------------------------------------
  {
    DateTimeFields f;
    CHECK(parseHttpDate("Sun, 06 Nov 1994 08:49:37 GMT", f) == DtStatus::Ok);
    CHECK(f.year == 1994 && f.month == 11 && f.day == 6 && f.hour == 8 && f.minute == 49 &&
          f.second == 37 && f.hasOffset && f.offsetSec == 0);
    CHECK(parseHttpDate("Sunday, 06-Nov-94 08:49:37 GMT", f) == DtStatus::Ok);
    CHECK(f.year == 1994 && f.month == 11 && f.day == 6 && f.hour == 8 && f.second == 37);
    CHECK(parseHttpDate("Sun Nov  6 08:49:37 1994", f) == DtStatus::Ok);  // asctime
    CHECK(f.year == 1994 && f.month == 11 && f.day == 6 && f.hour == 8 && f.second == 37 &&
          f.hasOffset && f.offsetSec == 0);
    CHECK(parseHttpDate("Sun, 06 Nov 1994 08:49:37 +0100", f) == DtStatus::BadFormat);
    CHECK(parseHttpDate("Sun, 06 Nov 1994", f) == DtStatus::BadFormat);  // time is needed
    CHECK(parseHttpDate("", f) == DtStatus::Empty);

    CHECK(parseDateTime("Fri, 20 Mar 2026 23:00:00 GMT", f) == DtStatus::Ok && f.hasOffset &&
          f.offsetSec == 0 && f.hour == 23);
    CHECK(parseDateTime("Fri, 20 Mar 2026 23:00:00 +0330", f) == DtStatus::Ok && f.offsetSec == 12600);
    CHECK(parseDateTime("Fri Mar 20 23:00:00 2026", f) == DtStatus::Ok && !f.hasOffset &&
          f.year == 2026 && f.hour == 23);
  }

  // ---- zones after a time ---------------------------------------------------
  CHECK(offsetOf("20 Mar 2026 23:00 EST") == -5 * 3600);
  CHECK(offsetOf("20 Mar 2026 23:00 EDT") == -4 * 3600);
  CHECK(offsetOf("20 Mar 2026 23:00 PDT") == -7 * 3600);
  CHECK(offsetOf("20 Mar 2026 23:00 UTC+3:30") == 12600);
  CHECK(offsetOf("20 Mar 2026 23:00 GMT-5") == -18000);
  CHECK(offsetOf("20 Mar 2026 23:00 +0330") == 12600);
  CHECK(offsetOf("20 Mar 2026 23:00 Z") == 0);
  CHECK(statusOf("20 Mar 2026 23:00 XYZ") == DtStatus::TrailingText);
  CHECK(statusOf("20 Mar 2026 +0330") == DtStatus::TrailingText);       // a zone needs a time
  CHECK(statusOf("20 Mar 2026 23:00 +25:00") == DtStatus::OutOfRange);

  // ---- time of day ----------------------------------------------------------
  {
    DateTimeFields f;
    CHECK(parseTime("23:30", f) == DtStatus::Ok && f.hour == 23 && f.minute == 30 && f.second == 0 && !f.hasDate);
    CHECK(parseTime("23:30:15.250", f) == DtStatus::Ok && f.second == 15 && f.usec == 250000);
    CHECK(parseTime("11:30 PM", f) == DtStatus::Ok && f.hour == 23 && f.minute == 30);
    CHECK(parseTime("11:30pm", f) == DtStatus::Ok && f.hour == 23);
    CHECK(parseTime("12:00 AM", f) == DtStatus::Ok && f.hour == 0);
    CHECK(parseTime("12:00 PM", f) == DtStatus::Ok && f.hour == 12);
    CHECK(parseTime("12:30 am", f) == DtStatus::Ok && f.hour == 0 && f.minute == 30);
    CHECK(parseTime("11 pm", f) == DtStatus::Ok && f.hour == 23 && f.minute == 0);
    CHECK(parseTime("7 AM", f) == DtStatus::Ok && f.hour == 7);
    CHECK(parseTime("2330", f) == DtStatus::Ok && f.hour == 23 && f.minute == 30);
    CHECK(parseTime("233015", f) == DtStatus::Ok && f.hour == 23 && f.minute == 30 && f.second == 15);
    CHECK(parseTime("233015.5", f) == DtStatus::Ok && f.usec == 500000);
    CHECK(parseTime("23:30 +03:30", f) == DtStatus::Ok && f.hasOffset && f.offsetSec == 12600);
    CHECK(parseTime("23:30Z", f) == DtStatus::Ok && f.hasOffset && f.offsetSec == 0);
    CHECK(parseTime("0:05", f) == DtStatus::Ok && f.hour == 0 && f.minute == 5);
    CHECK(parseTime("0:05 am", f) == DtStatus::OutOfRange);             // 12-hour clock has no hour 0
    CHECK(parseTime("13:00 pm", f) == DtStatus::OutOfRange);
    CHECK(parseTime("24:00", f) == DtStatus::OutOfRange);
    CHECK(parseTime("23:60", f) == DtStatus::OutOfRange);
    CHECK(parseTime("2360", f) == DtStatus::OutOfRange);
    CHECK(parseTime("23:5", f) == DtStatus::BadFormat);
    CHECK(parseTime("23", f) == DtStatus::BadFormat);
    CHECK(parseTime("23:30 later", f) == DtStatus::TrailingText);
    CHECK(parseTime("2026-03-20", f) == DtStatus::BadFormat);
    CHECK(parseTime("", f) == DtStatus::Empty);

    CHECK(parseDateTime("23:30", f) == DtStatus::Ok && !f.hasDate && f.hasTime && f.hour == 23);
    CHECK(parseDateTime("11 pm", f) == DtStatus::Ok && f.hour == 23);
    CHECK(parseDateTime("2330", f) == DtStatus::BadFormat);             // compact time only in parseTime

    CHECK(parseDate("2026-03-20", f) == DtStatus::Ok && f.hasDate && !f.hasTime);
    CHECK(parseDate("20 Mar 2026", f) == DtStatus::Ok);
    CHECK(parseDate("2026-03-20 23:00", f) == DtStatus::TrailingText);
    CHECK(parseDate("23:30", f) == DtStatus::BadFormat);
    CHECK(parseDate("", f) == DtStatus::Empty);
  }

  // ---- `out` is untouched on failure ------------------------------------------
  {
    DateTimeFields f;
    f.year = 1234;
    CHECK(parseDateTime("garbage", f) == DtStatus::BadFormat && f.year == 1234);
    CHECK(parseDateTime("2026-02-30", f) == DtStatus::OutOfRange && f.year == 1234);
    CHECK(parseDateTime("20 Mar 2026 23:00 ???", f) == DtStatus::TrailingText && f.year == 1234);
  }

  // ---- offsets alone ----------------------------------------------------------
  {
    int32_t o = 99;
    CHECK(parseUtcOffset("+03:30", o) == DtStatus::Ok && o == 12600);
    CHECK(parseUtcOffset("-0500", o) == DtStatus::Ok && o == -18000);
    CHECK(parseUtcOffset("+3", o) == DtStatus::Ok && o == 10800);
    CHECK(parseUtcOffset("-09:30", o) == DtStatus::Ok && o == -(9 * 3600 + 1800));
    CHECK(parseUtcOffset("+14:00", o) == DtStatus::Ok && o == 14 * 3600);
    CHECK(parseUtcOffset("Z", o) == DtStatus::Ok && o == 0);
    CHECK(parseUtcOffset("utc", o) == DtStatus::Ok && o == 0);
    CHECK(parseUtcOffset("GMT", o) == DtStatus::Ok && o == 0);
    CHECK(parseUtcOffset("UTC+3:30", o) == DtStatus::Ok && o == 12600);
    CHECK(parseUtcOffset("EST", o) == DtStatus::Ok && o == -18000);
    CHECK(parseUtcOffset("  +03:30  ", o) == DtStatus::Ok && o == 12600);
    o = 99;
    CHECK(parseUtcOffset("+24:00", o) == DtStatus::OutOfRange && o == 99);
    CHECK(parseUtcOffset("+03:60", o) == DtStatus::OutOfRange);
    CHECK(parseUtcOffset("abc", o) == DtStatus::BadFormat);
    CHECK(parseUtcOffset("+", o) == DtStatus::BadFormat);
    CHECK(parseUtcOffset("+123", o) == DtStatus::BadFormat);
    CHECK(parseUtcOffset("+03:30x", o) == DtStatus::TrailingText);
    CHECK(parseUtcOffset("", o) == DtStatus::Empty);
    CHECK(o == 99);
  }

  // ---- compiler stamp ---------------------------------------------------------
  {
    DateTimeFields f;
    CHECK(parseBuildTimestamp("Mar 20 2026", "23:00:05", f) == DtStatus::Ok);
    CHECK(f.year == 2026 && f.month == 3 && f.day == 20 && f.hour == 23 && f.second == 5 &&
          f.hasDate && f.hasTime && !f.hasOffset);
    CHECK(parseBuildTimestamp("Mar  5 2026", "01:02:03", f) == DtStatus::Ok && f.day == 5);
    CHECK(parseBuildTimestamp("Feb 30 2026", "01:02:03", f) == DtStatus::OutOfRange);
    CHECK(parseBuildTimestamp("Mar 20 2026", "25:00:00", f) == DtStatus::OutOfRange);
    CHECK(parseBuildTimestamp("20 2026", "01:02:03", f) == DtStatus::BadFormat);
    CHECK(parseBuildTimestamp("Mar 20 2026", "", f) == DtStatus::Empty);
    CHECK(parseBuildTimestamp("Mar 20 2026 x", "01:02:03", f) == DtStatus::TrailingText);
    CHECK(parseBuildTimestamp(__DATE__, __TIME__, f) == DtStatus::Ok);  // the real thing
    CHECK(f.year >= 2024);
  }

  // ---- names --------------------------------------------------------------------
  CHECK(monthFromName("Sept") == 9 && monthFromName("march") == 3 && monthFromName("DEC") == 12);
  CHECK(monthFromName("ma") == 0 && monthFromName("Marx") == 0 && monthFromName("Mar1") == 0 &&
        monthFromName("") == 0 && monthFromName(nullptr) == 0);
  CHECK(weekdayFromName("Tues") == 2 && weekdayFromName("sunday") == 0 && weekdayFromName("SAT") == 6);
  CHECK(weekdayFromName("xyz") == -1 && weekdayFromName("su") == -1 && weekdayFromName(nullptr) == -1);

  // ---- conversion to Unix time ------------------------------------------------------
  {
    DateTimeFields f;
    int64_t u = 0;
    CHECK(parseDateTime("2026-03-20T23:00:00+03:30", f) == DtStatus::Ok);
    CHECK(toUnixSec(f, 0, u) && u == unixFromCivil(2026, 3, 20, 19, 30, 0));
    CHECK(parseDateTime("2026-03-20T23:00:00", f) == DtStatus::Ok);
    CHECK(toUnixSec(f, 12600, u) && u == unixFromCivil(2026, 3, 20, 19, 30, 0));   // default zone
    CHECK(toUnixSec(f, 0, u) && u == unixFromCivil(2026, 3, 20, 23, 0, 0));
    CHECK(parseDateTime("2026-03-20T23:00:00.25Z", f) == DtStatus::Ok);
    CHECK(toUnixUs(f, 0, u) && u == unixFromCivil(2026, 3, 20, 23, 0, 0) * 1000000LL + 250000);
    CHECK(parseDateTime("2026-03-20", f) == DtStatus::Ok);
    CHECK(toUnixSec(f, 0, u) && u == unixFromCivil(2026, 3, 20, 0, 0, 0));           // midnight
    CHECK(parseDateTime("23:30", f) == DtStatus::Ok);
    CHECK(!toUnixSec(f, 0, u));                                                      // no date
    DateTimeFields bad;
    bad.hasDate = true;
    bad.month = 2;
    bad.day = 30;
    CHECK(!toUnixSec(bad, 0, u) && !isValid(bad));
    const DateTimeFields g = fromUnixSec(unixFromCivil(2026, 3, 20, 19, 30, 5), 1234);
    CHECK(g.year == 2026 && g.month == 3 && g.day == 20 && g.hour == 19 && g.minute == 30 &&
          g.second == 5 && g.usec == 1234 && g.hasOffset && g.offsetSec == 0);
    const DateTimeFields h = fromUnixSec(-1);
    CHECK(h.year == 1969 && h.month == 12 && h.day == 31 && h.hour == 23 && h.minute == 59 && h.second == 59);
  }

  // ---- Unix units ---------------------------------------------------------------------
  {
    CHECK(guessUnixUnit(1774051200LL) == UnixUnit::Seconds);
    CHECK(guessUnixUnit(1774051200123LL) == UnixUnit::Millis);
    CHECK(guessUnixUnit(1774051200123456LL) == UnixUnit::Micros);
    CHECK(guessUnixUnit(-1774051200LL) == UnixUnit::Seconds);
    CHECK(guessUnixUnit(0) == UnixUnit::Seconds);

    const int64_t sec = unixFromCivil(2026, 3, 20, 19, 30, 5);
    DateTimeFields a = fromUnix(sec, UnixUnit::Seconds);
    DateTimeFields b = fromUnix(sec * 1000 + 250, UnixUnit::Millis);
    DateTimeFields c = fromUnix(sec * 1000000 + 250123, UnixUnit::Micros);
    CHECK(a.hour == 19 && a.second == 5 && a.usec == 0);
    CHECK(b.hour == 19 && b.second == 5 && b.usec == 250000);
    CHECK(c.hour == 19 && c.second == 5 && c.usec == 250123);
    DateTimeFields n = fromUnix(-1, UnixUnit::Millis);  // 1 ms before the epoch
    CHECK(n.year == 1969 && n.second == 59 && n.usec == 999000);
    DateTimeFields n2 = fromUnix(-1, UnixUnit::Micros);
    CHECK(n2.year == 1969 && n2.second == 59 && n2.usec == 999999);

    int64_t out = 0;
    CHECK(toUnix(c, UnixUnit::Micros, 0, out) && out == sec * 1000000 + 250123);
    CHECK(toUnix(c, UnixUnit::Millis, 0, out) && out == sec * 1000 + 250);
    CHECK(toUnix(c, UnixUnit::Seconds, 0, out) && out == sec);
    CHECK(toUnix(n, UnixUnit::Millis, 0, out) && out == -1);
    DateTimeFields none;
    CHECK(!toUnix(none, UnixUnit::Seconds, 0, out));
  }

  // ---- RTC registers --------------------------------------------------------------------
  {
    DateTimeFields f;
    f.year = 2026; f.month = 3; f.day = 20; f.hour = 23; f.minute = 59; f.second = 58;
    f.hasDate = f.hasTime = true;
    uint8_t r[7];
    CHECK(toRtcRegisters(f, r));
    CHECK(r[0] == 0x58 && r[1] == 0x59 && r[2] == 0x23 && r[3] == 6 /* Friday: Sunday = 1 */ &&
          r[4] == 0x20 && r[5] == 0x03 && r[6] == 0x26);
    DateTimeFields g;
    CHECK(fromRtcRegisters(r, g) == DtStatus::Ok);
    CHECK(g.year == 2026 && g.month == 3 && g.day == 20 && g.hour == 23 && g.minute == 59 && g.second == 58);

    // century bit and year 2100
    f.year = 2100; f.month = 1; f.day = 1; f.hour = 0; f.minute = 0; f.second = 0;
    CHECK(toRtcRegisters(f, r) && (r[5] & 0x80) && r[6] == 0x00);
    CHECK(fromRtcRegisters(r, g) == DtStatus::Ok && g.year == 2100);

    // 12-hour mode: 11 PM = bit6 | bit5 | 0x11
    const uint8_t pm[7] = {0x30, 0x15, (uint8_t)(0x40 | 0x20 | 0x11), 3, 0x05, 0x07, 0x24};
    CHECK(fromRtcRegisters(pm, g) == DtStatus::Ok && g.hour == 23 && g.minute == 15 && g.second == 30 &&
          g.year == 2024 && g.month == 7 && g.day == 5);
    const uint8_t am12[7] = {0x00, 0x00, (uint8_t)(0x40 | 0x12), 1, 0x01, 0x01, 0x20};  // 12 AM
    CHECK(fromRtcRegisters(am12, g) == DtStatus::Ok && g.hour == 0);
    const uint8_t pm12[7] = {0x00, 0x00, (uint8_t)(0x40 | 0x20 | 0x12), 1, 0x01, 0x01, 0x20};  // 12 PM
    CHECK(fromRtcRegisters(pm12, g) == DtStatus::Ok && g.hour == 12);
    const uint8_t h0[7] = {0x00, 0x00, (uint8_t)(0x40 | 0x00), 1, 0x01, 0x01, 0x20};  // 12-hour hour 0
    CHECK(fromRtcRegisters(h0, g) == DtStatus::OutOfRange);

    const uint8_t badBcd[7] = {0x5A, 0x00, 0x00, 1, 0x01, 0x01, 0x20};
    CHECK(fromRtcRegisters(badBcd, g) == DtStatus::BadFormat);
    const uint8_t badDate[7] = {0x00, 0x00, 0x00, 1, 0x30, 0x02, 0x26};  // 30 Feb
    CHECK(fromRtcRegisters(badDate, g) == DtStatus::OutOfRange);
    const uint8_t badTime[7] = {0x61, 0x00, 0x00, 1, 0x01, 0x01, 0x26};
    CHECK(fromRtcRegisters(badTime, g) == DtStatus::OutOfRange);

    f.year = 1999;
    CHECK(!toRtcRegisters(f, r));
    f.year = 2200;
    CHECK(!toRtcRegisters(f, r));
    DateTimeFields dateOnly;
    dateOnly.hasDate = true;
    CHECK(!toRtcRegisters(dateOnly, r));
    CHECK(binToBcd(59) == 0x59 && bcdToBin(0x59) == 59 && isValidBcd(0x99) && !isValidBcd(0x1A));
  }

  // ---- NMEA ------------------------------------------------------------------------------
  {
    DateTimeFields f, t, d;
    CHECK(parseNmeaTime("123519", t) == DtStatus::Ok && t.hour == 12 && t.minute == 35 && t.second == 19 &&
          t.usec == 0 && !t.hasDate);
    CHECK(parseNmeaTime("123519.25", t) == DtStatus::Ok && t.usec == 250000);
    CHECK(parseNmeaTime("123519.00", t) == DtStatus::Ok && t.usec == 0);
    CHECK(parseNmeaTime("235960", t) == DtStatus::Ok && t.second == 60);   // leap second
    CHECK(parseNmeaTime("246000", t) == DtStatus::OutOfRange);
    CHECK(parseNmeaTime("1235", t) == DtStatus::BadFormat);
    CHECK(parseNmeaTime("12351x", t) == DtStatus::BadFormat);
    CHECK(parseNmeaTime("123519.", t) == DtStatus::BadFormat);
    CHECK(parseNmeaTime("123519.5x", t) == DtStatus::TrailingText);
    CHECK(parseNmeaTime("", t) == DtStatus::Empty);

    CHECK(parseNmeaDate("230394", d) == DtStatus::Ok && d.year == 1994 && d.month == 3 && d.day == 23 && !d.hasTime);
    CHECK(parseNmeaDate("200326", d) == DtStatus::Ok && d.year == 2026);
    CHECK(parseNmeaDate("010180", d) == DtStatus::Ok && d.year == 1980);
    CHECK(parseNmeaDate("311279", d) == DtStatus::Ok && d.year == 2079);
    CHECK(parseNmeaDate("010170", d, 69) == DtStatus::Ok && d.year == 1970);
    CHECK(parseNmeaDate("300226", d) == DtStatus::OutOfRange);
    CHECK(parseNmeaDate("2303", d) == DtStatus::BadFormat);
    CHECK(parseNmeaDate("2303941", d) == DtStatus::TrailingText);

    CHECK(parseNmeaDateTime("123519.50", "230394", f) == DtStatus::Ok);
    CHECK(f.year == 1994 && f.month == 3 && f.day == 23 && f.hour == 12 && f.minute == 35 && f.second == 19 &&
          f.usec == 500000 && f.hasDate && f.hasTime && f.hasOffset && f.offsetSec == 0);
    int64_t u = 0;
    CHECK(toUnixSec(f, 0, u) && u == unixFromCivil(1994, 3, 23, 12, 35, 19));
    CHECK(parseNmeaDateTime("123519", "", f) == DtStatus::Empty);
    CHECK(parseNmeaDateTime("", "230394", f) == DtStatus::Empty);
  }

  // ---- NTP -------------------------------------------------------------------------------
  {
    const int64_t unix1 = unixFromCivil(2026, 3, 20, 19, 30, 5);
    uint32_t s = 0, fr = 0;
    unixToNtp(unix1, 250000, s, fr);
    CHECK(s == (uint32_t)(unix1 + NTP_UNIX_OFFSET));
    CHECK(ntpToUnixSec(s, unix1) == unix1);
    CHECK(ntpToUnixSec(s, unix1 + 3600) == unix1);
    CHECK(ntpFractionToUsec(fr) == 250000);

    // era 1: 2039-09-13, after the 2036 wrap; a reference in 2026 still picks the right era
    const int64_t late = unixFromCivil(2039, 9, 13, 0, 0, 0);
    unixToNtp(late, 0, s, fr);
    CHECK(s < 1000000000u);  // the field has wrapped
    CHECK(ntpToUnixSec(s, unix1) == late);
    // the same field read with a reference in 1940 is era 0 (1903); a reference within 68 years of 2039 gives era 1
    CHECK(ntpToUnixSec(s, unixFromCivil(1940, 1, 1, 0, 0, 0)) == late - 4294967296LL);
    CHECK(ntpToUnixSec(s, unixFromCivil(1990, 1, 1, 0, 0, 0)) == late);

    // around the 2036 wrap itself
    const int64_t wrap = 4294967296LL - NTP_UNIX_OFFSET;  // 2036-02-07 06:28:16 UTC
    unixToNtp(wrap - 1, 0, s, fr);
    CHECK(s == 0xFFFFFFFFu && ntpToUnixSec(s, unix1) == wrap - 1);
    unixToNtp(wrap, 0, s, fr);
    CHECK(s == 0 && ntpToUnixSec(s, unix1) == wrap);


    // fractions
    CHECK(usecToNtpFraction(0) == 0);
    CHECK(usecToNtpFraction(500000) == 0x80000000u);
    bool ok = true;
    for (uint32_t us = 0; us < 1000000u; us += 997) {
      if (ntpFractionToUsec(usecToNtpFraction(us)) != us) ok = false;
    }
    CHECK(ok);
    CHECK(ntpFractionToUsec(0xFFFFFFFFu) == 0 || ntpFractionToUsec(0xFFFFFFFFu) == 1000000u);
  }

  // ---- FAT / DOS ---------------------------------------------------------------------------
  {
    DateTimeFields f;
    f.year = 2026; f.month = 3; f.day = 20; f.hour = 23; f.minute = 59; f.second = 58;
    f.hasDate = f.hasTime = true;
    uint16_t d = 0, t = 0;
    CHECK(toDosDateTime(f, d, t));
    CHECK(d == (uint16_t)(((2026 - 1980) << 9) | (3 << 5) | 20));
    CHECK(t == (uint16_t)((23 << 11) | (59 << 5) | 29));
    DateTimeFields g;
    CHECK(fromDosDateTime(d, t, g) == DtStatus::Ok);
    CHECK(g.year == 2026 && g.month == 3 && g.day == 20 && g.hour == 23 && g.minute == 59 && g.second == 58 && !g.hasOffset);
    f.second = 59;  // odd seconds round down
    CHECK(toDosDateTime(f, d, t) && fromDosDateTime(d, t, g) == DtStatus::Ok && g.second == 58);
    f.second = 60;  // leap second is clamped
    CHECK(toDosDateTime(f, d, t) && fromDosDateTime(d, t, g) == DtStatus::Ok && g.second == 58);
    CHECK(fromDosDateTime(0, 0, g) == DtStatus::OutOfRange);                     // month 0, day 0
    CHECK(fromDosDateTime((uint16_t)((1 << 9) | (2 << 5) | 30), 0, g) == DtStatus::OutOfRange);  // 30 Feb
    CHECK(fromDosDateTime((uint16_t)((1 << 9) | (1 << 5) | 1), (uint16_t)(24 << 11), g) == DtStatus::OutOfRange);
    f.second = 0;
    f.year = 1979;
    CHECK(!toDosDateTime(f, d, t));
    f.year = 2108;
    CHECK(!toDosDateTime(f, d, t));
    f.year = 2107;
    CHECK(toDosDateTime(f, d, t) && fromDosDateTime(d, t, g) == DtStatus::Ok && g.year == 2107);
  }

  // ---- DateInfo ------------------------------------------------------------------------------
  {
    CHECK(weekdayOf(1970, 1, 1) == 4);   // Thursday
    CHECK(weekdayOf(2026, 3, 20) == 5);  // Friday
    CHECK(weekdayOf(2000, 2, 29) == 2);  // Tuesday
    CHECK(weekdayOf(1969, 12, 31) == 3); // before the epoch
    CHECK(weekdayOf(2026, 3, 1) == 0);   // Sunday
    CHECK(dayOfYear(2026, 1, 1) == 1 && dayOfYear(2026, 12, 31) == 365 && dayOfYear(2028, 12, 31) == 366);
    CHECK(dayOfYear(2028, 3, 1) == 61 && dayOfYear(2026, 3, 1) == 60);
    CHECK(daysInYear(2028) == 366 && daysInYear(2026) == 365 && daysInYear(2100) == 365 && daysInYear(2000) == 366);
    CHECK(julianDayNumber(1970, 1, 1) == 2440588 && julianDayNumber(2000, 1, 1) == 2451545);

    int32_t iy = 0;
    CHECK(isoWeek(2026, 1, 1, iy) == 1 && iy == 2026);
    CHECK(isoWeek(2024, 12, 30, iy) == 1 && iy == 2025);
    CHECK(isoWeek(2021, 1, 3, iy) == 53 && iy == 2020);
    CHECK(isoWeek(2020, 12, 31, iy) == 53 && iy == 2020);
    CHECK(isoWeek(2016, 1, 1, iy) == 53 && iy == 2015);
    CHECK(isoWeek(2015, 12, 31, iy) == 53 && iy == 2015);
    CHECK(isoWeek(2026, 12, 31, iy) == 53 && iy == 2026);
    CHECK(isoWeek(2027, 1, 1, iy) == 53 && iy == 2026);
    CHECK(isoWeek(2027, 1, 4, iy) == 1 && iy == 2027);
    CHECK(isoWeek(2026, 3, 20, iy) == 12 && iy == 2026);
    CHECK(isoWeek(2018, 12, 31, iy) == 1 && iy == 2019);
    CHECK(isoWeek(2010, 1, 3, iy) == 53 && iy == 2009);
    CHECK(isoWeek(2023, 1, 1, iy) == 52 && iy == 2022);

    // "the n-th weekday of a month" (same meaning as the POSIX rule Mm.w.d)
    CHECK(nthWeekdayOfMonth(2026, 3, 1, 0) == 1);    // 1st Sunday of March 2026
    CHECK(nthWeekdayOfMonth(2026, 3, 5, 0) == 29);   // last Sunday
    CHECK(nthWeekdayOfMonth(2026, 10, 3, 2) == 20);  // 3rd Tuesday of October 2026
    CHECK(nthWeekdayOfMonth(2026, 2, 5, 0) == 22);   // there is no 5th Sunday in Feb 2026: the last one
    CHECK(nthWeekdayOfMonth(2028, 2, 5, 2) == 29);   // 5th Tuesday of Feb 2028 (leap year)
    bool all = true;
    for (unsigned m = 1; m <= 12; ++m) {
      for (unsigned wd = 0; wd < 7; ++wd) {
        for (unsigned w = 1; w <= 5; ++w) {
          const unsigned day = nthWeekdayOfMonth(2026, m, w, wd);
          if (day < 1 || day > daysInMonth(2026, m) || weekdayOf(2026, m, day) != wd) all = false;
          if (w < 5 && day != 1 + (wd + 7 - weekdayOf(2026, m, 1)) % 7 + 7 * (w - 1)) all = false;
          if (w == 5 && day + 7 <= daysInMonth(2026, m)) all = false;  // must be the last one
        }
      }
    }
    CHECK(all);
    CHECK(strcmp(monthName(3), "March") == 0 && strcmp(monthName(3, true), "Mar") == 0 && *monthName(0) == '\0' &&
          *monthName(13) == '\0');
    CHECK(strcmp(weekdayName(0), "Sunday") == 0 && strcmp(weekdayName(6, true), "Sat") == 0 && *weekdayName(7) == '\0');
  }

  // ---- robustness: random text must never crash and Ok results must be valid ------------------
  {
    static const char alphabet[] = "0123456789::--//..,, TtZzAaMmPpJjFfMmAaSsOoNnDdWwEeUuGgCcSs+";
    uint32_t seed = 20260320u;
    int accepted = 0;
    for (int i = 0; i < 300000; ++i) {
      char buf[40];
      seed = seed * 1664525u + 1013904223u;
      const int len = (int)((seed >> 16) % 30);
      for (int k = 0; k < len; ++k) {
        seed = seed * 1664525u + 1013904223u;
        buf[k] = alphabet[(seed >> 16) % (sizeof(alphabet) - 1)];
      }
      buf[len] = '\0';
      DateTimeFields f;
      int32_t off;
      if (parseDateTime(buf, f) == DtStatus::Ok) {
        ++accepted;
        if (!isValid(f) || !(f.hasDate || f.hasTime)) {
          printf("  invalid result for \"%s\"\n", buf);
          CHECK(false);
        }
      }
      if (parseTime(buf, f) == DtStatus::Ok && (!isValid(f) || !f.hasTime)) CHECK(false);
      if (parseDate(buf, f) == DtStatus::Ok && (!isValid(f) || !f.hasDate)) CHECK(false);
      if (parseIso8601(buf, f) == DtStatus::Ok && (!isValid(f) || !f.hasDate)) CHECK(false);
      if (parseHttpDate(buf, f) == DtStatus::Ok && (!isValid(f) || !f.hasDate || !f.hasTime)) CHECK(false);
      if (parseUtcOffset(buf, off) == DtStatus::Ok && (off < -24 * 3600 || off > 24 * 3600)) CHECK(false);
      (void)parseNmeaTime(buf, f);
      (void)parseNmeaDate(buf, f);
    }
    CHECK(accepted > 0);
  }

  if (g_fail == 0) {
    printf("All date/time helper tests passed.\n");
    return 0;
  }
  printf("%d check(s) failed.\n", g_fail);
  return 1;
}
