#include "ZamanCalendar.h"

#include "DateInfo.h"

namespace zamankit {

namespace {

// Days since 1970-01-01 of Jalali 0001/01/01 under the 33-year rule.
const int32_t kJalaliEpoch = -492268;

// Jalali days before the first day of `year` (counted from year 1).
inline int32_t jalaliDaysBeforeYear(int32_t year) {
  return 365 * (year - 1) + (8 * (year - 1) + 29) / 33;
}

inline bool jalaliLeap(uint16_t year) { return ((8u * (uint32_t)year + 29u) % 33u) < 8u; }

// Days from the first day of the year to the first day of `month`.
inline uint16_t jalaliDaysBeforeMonth(uint8_t month) {
  return (month <= 7) ? (uint16_t)(31 * (month - 1)) : (uint16_t)(186 + 30 * (month - 7));
}

inline int64_t floorDiv(int64_t a, int64_t b) {  // b > 0
  int64_t q = a / b;
  if ((a % b) < 0) --q;
  return q;
}

inline bool isDigit(char c) { return c >= '0' && c <= '9'; }

}  // namespace

// ---------------------------------------------------------------------------
// Calendar basics
// ---------------------------------------------------------------------------

bool isLeapYear(Calendar cal, uint16_t year) {
  return (cal == Calendar::Gregorian) ? isLeapYear((int64_t)year) : jalaliLeap(year);
}

uint16_t daysInYear(Calendar cal, uint16_t year) { return isLeapYear(cal, year) ? 366 : 365; }

uint8_t daysInMonth(Calendar cal, uint16_t year, uint8_t month) {
  if (month < 1 || month > 12) return 0;
  if (cal == Calendar::Gregorian) return (uint8_t)daysInMonth((int64_t)year, month);
  if (month <= 6) return 31;
  if (month <= 11) return 30;
  return jalaliLeap(year) ? 30 : 29;
}

uint16_t dayOfYear(Calendar cal, const CalDate& d) {
  if (cal == Calendar::Jalali) return (uint16_t)(jalaliDaysBeforeMonth(d.month) + d.mday);
  return (uint16_t)dayOfYear((int32_t)d.year, d.month, d.mday);
}

bool dateFromDayOfYear(Calendar cal, uint16_t year, uint16_t doy, CalDate& out) {
  if (doy == 0 || doy > daysInYear(cal, year)) return false;
  out.year = year;

  if (cal == Calendar::Jalali) {
    uint16_t n = (uint16_t)(doy - 1);
    if (n < 186) {
      out.month = (uint8_t)(n / 31 + 1);
      out.mday = (uint8_t)(n % 31 + 1);
    } else {
      n = (uint16_t)(n - 186);
      out.month = (uint8_t)(7 + n / 30);
      out.mday = (uint8_t)(n % 30 + 1);
    }
    return true;
  }

  uint8_t month = 1;
  while (doy > daysInMonth(cal, year, month)) doy = (uint16_t)(doy - daysInMonth(cal, year, month++));
  out.month = month;
  out.mday = (uint8_t)doy;
  return true;
}

bool isValidDate(Calendar cal, const CalDate& d) {
  const uint16_t lo = (cal == Calendar::Jalali) ? JALALI_MIN_YEAR : GREGORIAN_MIN_YEAR;
  const uint16_t hi = (cal == Calendar::Jalali) ? JALALI_MAX_YEAR : GREGORIAN_MAX_YEAR;
  if (d.year < lo || d.year > hi) return false;
  if (d.month < 1 || d.month > 12) return false;
  return d.mday >= 1 && d.mday <= daysInMonth(cal, d.year, d.month);
}

bool isValidTime(const CalTime& t) { return t.hour < 24 && t.min < 60 && t.sec < 60; }

void nextDay(Calendar cal, CalDate& d) {
  if (++d.mday > daysInMonth(cal, d.year, d.month)) {
    d.mday = 1;
    if (++d.month > 12) {
      d.month = 1;
      ++d.year;
    }
  }
}

void prevDay(Calendar cal, CalDate& d) {
  if (d.mday > 1) {
    --d.mday;
    return;
  }
  if (d.month > 1) {
    --d.month;
  } else {
    d.month = 12;
    --d.year;
  }
  d.mday = daysInMonth(cal, d.year, d.month);
}

// ---------------------------------------------------------------------------
// Time of day
// ---------------------------------------------------------------------------

bool nextSecond(CalTime& t) {
  if (++t.sec < 60) return false;
  t.sec = 0;
  if (++t.min < 60) return false;
  t.min = 0;
  if (++t.hour < 24) return false;
  t.hour = 0;
  return true;
}

bool prevSecond(CalTime& t) {
  if (t.sec > 0) {
    --t.sec;
    return false;
  }
  t.sec = 59;
  if (t.min > 0) {
    --t.min;
    return false;
  }
  t.min = 59;
  if (t.hour > 0) {
    --t.hour;
    return false;
  }
  t.hour = 23;
  return true;
}

uint8_t to12h(uint8_t hour24, Meridiem& meridiem) {
  meridiem = (hour24 >= 12) ? Meridiem::PM : Meridiem::AM;
  return (uint8_t)((hour24 + 11) % 12 + 1);
}

uint8_t to24h(uint8_t hour12, Meridiem meridiem) {
  return (uint8_t)((hour12 % 12) + (meridiem == Meridiem::PM ? 12 : 0));
}

uint32_t toSeconds(const CalTime& t) { return (uint32_t)t.hour * 3600u + (uint32_t)t.min * 60u + t.sec; }

CalTime fromSeconds(uint32_t seconds) {
  seconds %= 86400u;
  CalTime t;
  t.hour = (uint8_t)(seconds / 3600u);
  t.min = (uint8_t)((seconds % 3600u) / 60u);
  t.sec = (uint8_t)(seconds % 60u);
  return t;
}

// ---------------------------------------------------------------------------
// Pivot and conversion
// ---------------------------------------------------------------------------

int32_t toDays(Calendar cal, const CalDate& d) {
  if (cal == Calendar::Gregorian) return (int32_t)daysFromCivil(d.year, d.month, d.mday);
  return jalaliDaysBeforeYear(d.year) + jalaliDaysBeforeMonth(d.month) + (d.mday - 1) + kJalaliEpoch;
}

CalDate fromDays(Calendar cal, int32_t days) {
  CalDate d;

  if (cal == Calendar::Gregorian) {
    int32_t y;
    unsigned m, dd;
    civilFromDays(days, y, m, dd);
    d.year = (uint16_t)y;
    d.month = (uint8_t)m;
    d.mday = (uint8_t)dd;
    return d;
  }

  const int32_t n = days - kJalaliEpoch;                   // 0-based days since Jalali 0001/01/01
  int32_t y = (int32_t)((int64_t)n * 33 / 12053) + 1;      // estimate: 33 years = 12053 days, off by at most 1
  while (jalaliDaysBeforeYear(y + 1) <= n) ++y;
  while (jalaliDaysBeforeYear(y) > n) --y;

  dateFromDayOfYear(Calendar::Jalali, (uint16_t)y, (uint16_t)(n - jalaliDaysBeforeYear(y) + 1), d);
  return d;
}

CalDate convert(Calendar from, Calendar to, const CalDate& d) {
  return (from == to) ? d : fromDays(to, toDays(from, d));
}

// ---------------------------------------------------------------------------
// Week day
// ---------------------------------------------------------------------------

unsigned weekdayFromDays(int64_t days) {
  int64_t w = (days + 4) % 7;  // 1970-01-01 was a Thursday (4)
  if (w < 0) w += 7;
  return (unsigned)w;
}

uint8_t dayOfWeek(Calendar cal, const CalDate& d) { return (uint8_t)weekdayFromDays(toDays(cal, d)); }

unsigned weekdayFromUnix(int64_t unixSec) { return weekdayFromDays(floorDiv(unixSec, 86400)); }

// ---------------------------------------------------------------------------
// Unix time
// ---------------------------------------------------------------------------

int64_t toUnix(Calendar cal, const CalDateTime& dt) {
  return (int64_t)toDays(cal, dt.date) * 86400 + (int64_t)toSeconds(dt.time);
}

CalDateTime fromUnix(Calendar cal, int64_t unixSec) {
  const int64_t days = floorDiv(unixSec, 86400);
  CalDateTime dt;
  dt.date = fromDays(cal, (int32_t)days);
  dt.time = fromSeconds((uint32_t)(unixSec - days * 86400));
  return dt;
}

// ---------------------------------------------------------------------------
// Text
// ---------------------------------------------------------------------------

bool parseYmd(const char* s, CalDate& out) {
  if (s == nullptr) return false;

  // Each character is checked before the next is read, so a short text is
  // rejected at its terminating NUL and never over-read.
#define ZK_DIGIT(i) isDigit(s[i])
#define ZK_SEP(i) ((s[i] == '/') || (s[i] == '-'))
  if (!(ZK_DIGIT(0) && ZK_DIGIT(1) && ZK_DIGIT(2) && ZK_DIGIT(3) && ZK_SEP(4) && ZK_DIGIT(5) &&
        ZK_DIGIT(6) && ZK_SEP(7) && ZK_DIGIT(8) && ZK_DIGIT(9)))
    return false;
  if (s[10] != '\0' && s[10] != ' ') return false;

  out.year = (uint16_t)((s[0] - '0') * 1000 + (s[1] - '0') * 100 + (s[2] - '0') * 10 + (s[3] - '0'));
  out.month = (uint8_t)((s[5] - '0') * 10 + (s[6] - '0'));
  out.mday = (uint8_t)((s[8] - '0') * 10 + (s[9] - '0'));
#undef ZK_DIGIT
#undef ZK_SEP
  return true;
}

void formatYmd(const CalDate& d, char* out) {
  const uint16_t y = (uint16_t)(d.year % 10000);
  out[0] = (char)('0' + y / 1000);
  out[1] = (char)('0' + (y / 100) % 10);
  out[2] = (char)('0' + (y / 10) % 10);
  out[3] = (char)('0' + y % 10);
  out[4] = '/';
  out[5] = (char)('0' + (d.month / 10) % 10);
  out[6] = (char)('0' + d.month % 10);
  out[7] = '/';
  out[8] = (char)('0' + (d.mday / 10) % 10);
  out[9] = (char)('0' + d.mday % 10);
  out[10] = '\0';
}

void formatHms(const CalTime& t, char* out) {
  out[0] = (char)('0' + (t.hour / 10) % 10);
  out[1] = (char)('0' + t.hour % 10);
  out[2] = ':';
  out[3] = (char)('0' + (t.min / 10) % 10);
  out[4] = (char)('0' + t.min % 10);
  out[5] = ':';
  out[6] = (char)('0' + (t.sec / 10) % 10);
  out[7] = (char)('0' + t.sec % 10);
  out[8] = '\0';
}

const char* jalaliMonthName(unsigned month) {
  static const char* const names[12] = {"Farvardin", "Ordibehesht", "Khordad", "Tir",
                                        "Mordad",    "Shahrivar",   "Mehr",    "Aban",
                                        "Azar",      "Dey",         "Bahman",  "Esfand"};
  if (month < 1 || month > 12) return "";
  return names[month - 1];
}

const char* jalaliWeekdayName(unsigned weekday) {
  static const char* const names[7] = {"Yekshanbe", "Doshanbe", "Seshanbe", "Chaharshanbe",
                                       "Panjshanbe", "Jomeh",    "Shanbe"};
  if (weekday > 6) return "";
  return names[weekday];
}

}  // namespace zamankit
