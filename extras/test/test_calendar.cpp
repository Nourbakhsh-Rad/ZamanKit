// Host unit tests for ZamanCalendar.h (Jalali and Gregorian calendars).
//
// Build and run (from this directory):
//   g++ -std=c++11 -Wall -Wextra -I../../src test_calendar.cpp ../../src/ZamanCalendar.cpp -o test_calendar
//   ./test_calendar

#include <stdio.h>
#include <string.h>

#include "ZamanKit.h"

using namespace zamankit;

static int g_fail = 0;
#define CHECK(cond)                                  \
  do {                                               \
    if (!(cond)) {                                   \
      printf("FAIL line %d: %s\n", __LINE__, #cond); \
      ++g_fail;                                      \
    }                                                \
  } while (0)

static CalDate D(unsigned y, unsigned m, unsigned d) {
  const CalDate x = {(uint16_t)y, (uint8_t)m, (uint8_t)d};
  return x;
}
static CalTime T(unsigned h, unsigned m, unsigned s) {
  const CalTime x = {(uint8_t)h, (uint8_t)m, (uint8_t)s};
  return x;
}
static bool same(const CalDate& a, const CalDate& b) {
  return a.year == b.year && a.month == b.month && a.mday == b.mday;
}

static void testBasics() {
  // Jalali leap years follow the 33-year cycle (the 128-year approximation gets 1403 and 1404 wrong)
  CHECK(isLeapYear(Calendar::Jalali, 1403));
  CHECK(!isLeapYear(Calendar::Jalali, 1404));
  CHECK(isLeapYear(Calendar::Jalali, 1408));
  CHECK(isLeapYear(Calendar::Gregorian, 2024) && !isLeapYear(Calendar::Gregorian, 2100) &&
        isLeapYear(Calendar::Gregorian, 2000));
  CHECK(daysInMonth(Calendar::Jalali, 1403, 12) == 30 && daysInMonth(Calendar::Jalali, 1404, 12) == 29);
  CHECK(daysInMonth(Calendar::Jalali, 1404, 6) == 31 && daysInMonth(Calendar::Jalali, 1404, 7) == 30);
  CHECK(daysInMonth(Calendar::Gregorian, 2024, 2) == 29 && daysInMonth(Calendar::Gregorian, 2025, 2) == 28);
  CHECK(daysInMonth(Calendar::Gregorian, 2026, 0) == 0 && daysInMonth(Calendar::Jalali, 1404, 13) == 0);
  CHECK(daysInYear(Calendar::Jalali, 1403) == 366 && daysInYear(Calendar::Gregorian, 2025) == 365);

  // day of year, both directions, including the Jalali leap day and Gregorian Feb 29
  CHECK(dayOfYear(Calendar::Jalali, D(1403, 12, 30)) == 366);
  CHECK(dayOfYear(Calendar::Gregorian, D(2024, 2, 29)) == 60);
  CHECK(dayOfYear(Calendar::Gregorian, D(2026, 12, 31)) == 365);
  CalDate e;
  CHECK(dateFromDayOfYear(Calendar::Jalali, 1403, 366, e) && same(e, D(1403, 12, 30)));
  CHECK(dateFromDayOfYear(Calendar::Gregorian, 2024, 60, e) && same(e, D(2024, 2, 29)));
  CHECK(!dateFromDayOfYear(Calendar::Jalali, 1404, 366, e));
  CHECK(!dateFromDayOfYear(Calendar::Gregorian, 2025, 0, e));
  for (int cal = 0; cal < 2; ++cal) {
    const Calendar c = (Calendar)cal;
    const uint16_t y = cal ? 2024 : 1403;
    for (unsigned doy = 1; doy <= daysInYear(c, y); ++doy) {
      CHECK(dateFromDayOfYear(c, y, (uint16_t)doy, e) && dayOfYear(c, e) == doy);
    }
  }

  // validation
  CHECK(isValidDate(Calendar::Gregorian, D(2024, 2, 29)) && !isValidDate(Calendar::Gregorian, D(2025, 2, 29)));
  CHECK(isValidDate(Calendar::Jalali, D(1403, 12, 30)) && !isValidDate(Calendar::Jalali, D(1404, 12, 30)));
  CHECK(!isValidDate(Calendar::Jalali, D(1299, 1, 1)) && !isValidDate(Calendar::Jalali, D(1500, 1, 1)));
  CHECK(!isValidDate(Calendar::Gregorian, D(1899, 1, 1)) && !isValidDate(Calendar::Gregorian, D(2100, 1, 1)));
  CHECK(isValidTime(T(23, 59, 59)) && !isValidTime(T(24, 0, 0)) && !isValidTime(T(0, 60, 0)) &&
        !isValidTime(T(0, 0, 60)));
}

static void testConversion() {
  // known pairs (Nowruz, a leap day, a day in the middle)
  CHECK(same(gregorianToJalali(D(2024, 3, 20)), D(1403, 1, 1)));
  CHECK(same(gregorianToJalali(D(2025, 3, 21)), D(1404, 1, 1)));
  CHECK(same(gregorianToJalali(D(2025, 3, 20)), D(1403, 12, 30)));
  CHECK(same(gregorianToJalali(D(2024, 2, 29)), D(1402, 12, 10)));
  CHECK(same(gregorianToJalali(D(2024, 1, 15)), D(1402, 10, 25)));
  CHECK(same(gregorianToJalali(D(2026, 12, 5)), D(1405, 9, 14)));
  CHECK(same(jalaliToGregorian(D(1402, 12, 10)), D(2024, 2, 29)));
  CHECK(same(jalaliToGregorian(D(1403, 12, 30)), D(2025, 3, 20)));
  CHECK(same(convert(Calendar::Jalali, Calendar::Jalali, D(1403, 5, 5)), D(1403, 5, 5)));

  // pivot
  CHECK(toDays(Calendar::Gregorian, D(1970, 1, 1)) == 0);
  CHECK(toDays(Calendar::Jalali, D(1348, 10, 11)) == 0);  // 1970-01-01
  CHECK(toDays(Calendar::Gregorian, D(1969, 12, 31)) == -1);
  CHECK(same(fromDays(Calendar::Gregorian, -1), D(1969, 12, 31)));

  // every day of both calendars: stepping, round trips
  for (int cal = 0; cal < 2; ++cal) {
    const Calendar c = (Calendar)cal;
    const Calendar other = cal ? Calendar::Jalali : Calendar::Gregorian;
    CalDate d = cal ? D(1900, 1, 1) : D(1300, 1, 1);
    const uint16_t endYear = cal ? 2099 : 1499;
    int32_t z = toDays(c, d);
    while (d.year <= endYear) {
      CalDate n = d;
      nextDay(c, n);
      CHECK(toDays(c, n) == z + 1);
      CalDate p = n;
      prevDay(c, p);
      CHECK(same(p, d));
      CHECK(same(fromDays(c, z), d));
      CHECK(same(convert(other, c, convert(c, other, d)), d));
      d = n;
      ++z;
    }
  }

  // far outside the validated range, while the year still fits CalDate::year (0..65535): still consistent
  for (int32_t z = -400000; z < 800000; z += 997) {
    CHECK(toDays(Calendar::Jalali, fromDays(Calendar::Jalali, z)) == z);
    CHECK(toDays(Calendar::Gregorian, fromDays(Calendar::Gregorian, z)) == z);
  }
}

static void testWeekAndJulian() {
  // 2026-12-05 is a Saturday
  CHECK(dayOfWeek(Calendar::Gregorian, D(2026, 12, 5)) == 6);
  CHECK(dayOfWeek(Calendar::Jalali, D(1405, 9, 14)) == 6);
  CHECK(weekdayFromUnix(0) == 4);                       // Thursday
  CHECK(weekdayFromUnix(-1) == 3);                      // Wednesday
  CHECK(weekdayFromUnix(1796428800LL) == 6);
  CHECK(weekdayFromDays(-1) == 3 && weekdayFromDays(0) == 4);
  // Persian week: 0 = Saturday .. 6 = Friday
  CHECK(toJalaliWeekday(6) == 0 && toJalaliWeekday(0) == 1 && toJalaliWeekday(5) == 6);
  CHECK(strcmp(jalaliWeekdayName(6), "Shanbe") == 0 && strcmp(jalaliWeekdayName(0), "Yekshanbe") == 0 &&
        strcmp(jalaliWeekdayName(5), "Jomeh") == 0 && jalaliWeekdayName(7)[0] == '\0');
  CHECK(strcmp(jalaliMonthName(1), "Farvardin") == 0 && strcmp(jalaliMonthName(12), "Esfand") == 0 &&
        jalaliMonthName(0)[0] == '\0' && jalaliMonthName(13)[0] == '\0');
  // the same answer as DateInfo.h
  for (int32_t z = -3000; z < 30000; z += 13) {
    const CalDate g = fromDays(Calendar::Gregorian, z);
    CHECK(dayOfWeek(Calendar::Gregorian, g) == weekdayOf(g.year, g.month, g.mday));
  }

  // Julian day number, modified Julian day
  CHECK(julianDayNumber(Calendar::Gregorian, D(1970, 1, 1)) == 2440588);
  CHECK(modifiedJulianDay(Calendar::Gregorian, D(1858, 11, 17)) == 0);
  CHECK(modifiedJulianDay(Calendar::Gregorian, D(1970, 1, 1)) == 40587);
  CHECK(same(fromModifiedJulianDay(Calendar::Gregorian, 0), D(1858, 11, 17)));
  CHECK(same(fromJulianDayNumber(Calendar::Jalali, 2440588), D(1348, 10, 11)));
  CHECK(julianDayNumber(Calendar::Gregorian, D(2026, 12, 5)) == (int32_t)julianDayNumber(2026, 12, 5));
}

static void testTimeOfDay() {
  CalTime t = T(0, 0, 0);
  unsigned carries = 0;
  for (uint32_t s = 0; s < 86400; ++s) {
    CHECK(toSeconds(t) == s && isValidTime(t));
    CalTime u = t;
    const bool c = nextSecond(u);
    carries += c;
    CHECK(c == (s == 86399) && toSeconds(u) == (s + 1) % 86400);
    const bool b = prevSecond(u);
    CHECK(b == (s == 86399) && toSeconds(u) == s);
    const CalTime f = fromSeconds(s);
    CHECK(f.hour == t.hour && f.min == t.min && f.sec == t.sec);
    nextSecond(t);
  }
  CHECK(carries == 1);
  CHECK(toSeconds(fromSeconds(86400 + 5)) == 5);

  for (unsigned h = 0; h < 24; ++h) {
    Meridiem m;
    const uint8_t h12 = to12h((uint8_t)h, m);
    CHECK(h12 >= 1 && h12 <= 12 && to24h(h12, m) == h && (m == Meridiem::PM) == (h >= 12));
  }
  Meridiem m;
  CHECK(to12h(0, m) == 12 && m == Meridiem::AM);
  CHECK(to12h(12, m) == 12 && m == Meridiem::PM);
  CHECK(to24h(12, Meridiem::AM) == 0 && to24h(12, Meridiem::PM) == 12);
}

static void testUnix() {
  CalDateTime dt = {D(1970, 1, 1), T(0, 0, 0)};
  CHECK(toUnix(Calendar::Gregorian, dt) == 0);
  dt.date = D(2038, 1, 19);
  dt.time = T(3, 14, 8);
  CHECK(toUnix(Calendar::Gregorian, dt) == 2147483648LL);
  dt.date = D(1403, 1, 1);
  dt.time = T(0, 0, 0);
  CHECK(toUnix(Calendar::Jalali, dt) == 1710892800LL);  // 2024-03-20

  for (int64_t t = -3155760000LL; t < 6311520000LL; t += 86399 * 7 + 13) {
    const CalDateTime g = fromUnix(Calendar::Gregorian, t);
    CHECK(isValidTime(g.time) && toUnix(Calendar::Gregorian, g) == t);
    const CalDateTime j = fromUnix(Calendar::Jalali, t);
    CHECK(toUnix(Calendar::Jalali, j) == t);
    CHECK(weekdayFromUnix(t) == dayOfWeek(Calendar::Gregorian, g.date));
  }
}

static void testBridges() {
  // local time of a zone -> Jalali date
  const TzRule tehran = TzRule::fromString("<+0330>-3:30");
  const LocalTime l = toLocal(1796428800LL, tehran);  // 2026-12-05 00:00 UTC
  CHECK(same(gregorianToJalali(toCalDate(l)), D(1405, 9, 14)));
  const CalTime t = toCalTime(l);
  CHECK(t.hour == 3 && t.min == 30 && t.sec == 0);

  // parsed text -> Jalali date
  DateTimeFields f;
  CHECK(parseDate("2025-03-20", f) == DtStatus::Ok);
  CHECK(same(gregorianToJalali(toCalDate(f)), D(1403, 12, 30)));
}

static void testText() {
  CalDate d;
  CHECK(parseYmd("1403/12/30", d) && same(d, D(1403, 12, 30)));
  CHECK(parseYmd("2026-12-05 10:11", d) && same(d, D(2026, 12, 5)));
  CHECK(!parseYmd("2026-12-0", d) && !parseYmd("", d) && !parseYmd(nullptr, d));
  CHECK(!parseYmd("20261205xx", d) && !parseYmd("2026/12/05x", d) && !parseYmd("26/12/05", d));
  // Jalali 31 Shahrivar is fine here (a Gregorian-checking parser would reject it)
  CHECK(parseYmd("1404/06/31", d) && isValidDate(Calendar::Jalali, d));

  char buf[YMD_TEXT_SIZE];
  formatYmd(D(1405, 9, 14), buf);
  CHECK(strcmp(buf, "1405/09/14") == 0);
  formatYmd(D(12345, 1, 2), buf);  // year is reduced to four digits
  CHECK(strlen(buf) == 10);
  char h[HMS_TEXT_SIZE];
  formatHms(T(3, 4, 5), h);
  CHECK(strcmp(h, "03:04:05") == 0);
  formatHms(T(23, 59, 59), h);
  CHECK(strcmp(h, "23:59:59") == 0);
}

int main() {
  testBasics();
  testConversion();
  testWeekAndJulian();
  testTimeOfDay();
  testUnix();
  testBridges();
  testText();
  if (g_fail) {
    printf("%d check(s) failed.\n", g_fail);
    return 1;
  }
  printf("All calendar tests passed.\n");
  return 0;
}
