/**
 * @file DateInfo.h
 * @brief Facts about a calendar date: weekday, day of the year, ISO week,
 *        names, the date of "the n-th weekday of a month".
 *
 * Header only, no state. Proleptic Gregorian calendar.
 */
#pragma once

#include <stdint.h>

#include "TzRule.h"

namespace zamankit {

/** Weekday of a date, 0 = Sunday .. 6 = Saturday. */
inline unsigned weekdayOf(int32_t year, unsigned month, unsigned day) {
  const int64_t days = daysFromCivil(year, month, day);  // 1970-01-01 was a Thursday (4)
  int64_t w = (days + 4) % 7;
  if (w < 0) w += 7;
  return (unsigned)w;
}

/** Day of the year, 1..366. */
inline unsigned dayOfYear(int32_t year, unsigned month, unsigned day) {
  return (unsigned)(daysFromCivil(year, month, day) - daysFromCivil(year, 1, 1)) + 1u;
}

inline unsigned daysInYear(int32_t year) { return isLeapYear(year) ? 366u : 365u; }

/** Julian Day Number (the number of the day that starts at noon UTC). */
inline int64_t julianDayNumber(int32_t year, unsigned month, unsigned day) {
  return daysFromCivil(year, month, day) + 2440588;
}

/**
 * @brief ISO 8601 week number, 1..53. `isoYear` receives the year the week
 *        belongs to (it can differ from `year` in early January and late
 *        December).
 */
inline unsigned isoWeek(int32_t year, unsigned month, unsigned day, int32_t& isoYear) {
  const unsigned wd = weekdayOf(year, month, day);
  const int wdMon = (int)((wd + 6) % 7);  // Monday = 0
  const int doy = (int)dayOfYear(year, month, day);
  int week = (doy - 1 - wdMon + 10) / 7;  // week of the date's Thursday, as in ISO 8601
  isoYear = year;
  if (week < 1) {
    isoYear = year - 1;
    // the last week of the previous year: 52 or 53
    const int dec31wd = (int)weekdayOf(isoYear, 12, 31);
    const bool has53 = dec31wd == 4 || (dec31wd == 5 && isLeapYear(isoYear));
    return has53 ? 53u : 52u;
  }
  if (week == 53) {
    const int dec31wd = (int)weekdayOf(year, 12, 31);
    const bool has53 = dec31wd == 4 || (dec31wd == 3 && isLeapYear(year));
    if (!has53) {
      isoYear = year + 1;
      return 1u;
    }
  }
  return (unsigned)week;
}

/**
 * @brief Day of the month of "the `week`-th `weekday` of `month`".
 *
 * Same meaning as the POSIX rule `Mm.w.d`: week 1 is the first time that
 * weekday occurs in the month, week 5 is the last time. Weekday 0 = Sunday.
 */
inline unsigned nthWeekdayOfMonth(int32_t year, unsigned month, unsigned week, unsigned weekday) {
  const unsigned first = weekdayOf(year, month, 1);
  unsigned day = 1 + (weekday + 7 - first) % 7;  // first occurrence
  day += 7 * (week - 1);
  const unsigned dim = daysInMonth(year, month);
  while (day > dim) day -= 7;  // week 5 may not exist: use the last one
  return day;
}

/** English month name, 1..12; "" for anything else. */
inline const char* monthName(unsigned month, bool abbreviated = false) {
  static const char* const full[12] = {"January", "February", "March",     "April",   "May",      "June",
                                       "July",    "August",   "September", "October", "November", "December"};
  static const char* const abbr[12] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                       "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
  if (month < 1 || month > 12) return "";
  return abbreviated ? abbr[month - 1] : full[month - 1];
}

/** English weekday name, 0 = Sunday .. 6; "" for anything else. */
inline const char* weekdayName(unsigned weekday, bool abbreviated = false) {
  static const char* const full[7] = {"Sunday", "Monday", "Tuesday", "Wednesday",
                                      "Thursday", "Friday", "Saturday"};
  static const char* const abbr[7] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
  if (weekday > 6) return "";
  return abbreviated ? abbr[weekday] : full[weekday];
}

}  // namespace zamankit
