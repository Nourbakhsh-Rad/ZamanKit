/**
 * @file ZamanCalendar.h
 * @brief Jalali (Persian) and Gregorian calendar arithmetic and conversion.
 *
 * Everything goes through one pivot: the number of days since 1970-01-01
 * (toDays() / fromDays()). The Gregorian side uses the civil-calendar helpers
 * of TzRule.h, so there is only one copy of that arithmetic in the library.
 *
 * Jalali leap rule: the 33-year arithmetic cycle, `(8 * y + 29) % 33 < 8`. It
 * matches an independent implementation of the official calendar for every day
 * of years 1300..1499 (see extras/reference). Outside that range the official
 * calendar may differ.
 *
 * Conventions of the whole library:
 *  - weekday numbers: 0 = Sunday .. 6 = Saturday (the same as LocalTime and
 *    DateInfo.h). toJalaliWeekday() gives the Persian week, 0 = Saturday .. 6 = Friday;
 *  - Unix time is int64_t seconds, UTC, no leap seconds.
 *
 * No heap, no floating point, no tables in flash, no Arduino.h.
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "DateTimeFields.h"
#include "TzRule.h"

namespace zamankit {

// ---------------------------------------------------------------------------
// Types
// ---------------------------------------------------------------------------

enum class Calendar : uint8_t { Jalali = 0, Gregorian = 1 };
enum class Meridiem : uint8_t { AM = 0, PM = 1 };

/** A calendar date in either calendar (the Calendar value is passed alongside). */
struct CalDate {
  uint16_t year;
  uint8_t month;  ///< 1..12
  uint8_t mday;   ///< 1..31
};

/** A time of day, 24 h. */
struct CalTime {
  uint8_t hour;  ///< 0..23
  uint8_t min;   ///< 0..59
  uint8_t sec;   ///< 0..59
};

struct CalDateTime {
  CalDate date;
  CalTime time;
};

/**
 * Years accepted by isValidDate(). The converters themselves do not enforce a range, but CalDate::year is
 * 16 bits: a day count whose year is below 0 (Gregorian) or 1 (Jalali), or above 65535, is not representable.
 */
enum : uint16_t {
  JALALI_MIN_YEAR = 1300,
  JALALI_MAX_YEAR = 1499,
  GREGORIAN_MIN_YEAR = 1900,
  GREGORIAN_MAX_YEAR = 2099
};

/** Buffer sizes (with the NUL) for formatYmd() and formatHms(). */
enum : uint8_t { YMD_TEXT_SIZE = 11, HMS_TEXT_SIZE = 9 };

// ---------------------------------------------------------------------------
// Calendar basics
// ---------------------------------------------------------------------------

bool isLeapYear(Calendar cal, uint16_t year);
uint16_t daysInYear(Calendar cal, uint16_t year);                     ///< 365 or 366
uint8_t daysInMonth(Calendar cal, uint16_t year, uint8_t month);      ///< 0 if the month is invalid

/** 1-based day of the year (1..366). Does not validate the date. */
uint16_t dayOfYear(Calendar cal, const CalDate& d);
/** Inverse of dayOfYear(). False if `doy` is 0 or beyond the end of the year. */
bool dateFromDayOfYear(Calendar cal, uint16_t year, uint16_t doy, CalDate& out);

/** Real day, and a year inside the ranges above. */
bool isValidDate(Calendar cal, const CalDate& d);
bool isValidTime(const CalTime& t);

void nextDay(Calendar cal, CalDate& d);
void prevDay(Calendar cal, CalDate& d);

// ---------------------------------------------------------------------------
// Time of day
// ---------------------------------------------------------------------------

bool nextSecond(CalTime& t);  ///< true when it rolled over to the next day
bool prevSecond(CalTime& t);  ///< true when it rolled back to the previous day

uint8_t to12h(uint8_t hour24, Meridiem& meridiem);  ///< returns 1..12
uint8_t to24h(uint8_t hour12, Meridiem meridiem);   ///< returns 0..23

uint32_t toSeconds(const CalTime& t);  ///< seconds since 00:00:00
CalTime fromSeconds(uint32_t seconds);  ///< wraps modulo 86400

// ---------------------------------------------------------------------------
// Pivot and conversion
// ---------------------------------------------------------------------------

/** Days since 1970-01-01 (negative before). */
int32_t toDays(Calendar cal, const CalDate& d);
CalDate fromDays(Calendar cal, int32_t days);

CalDate convert(Calendar from, Calendar to, const CalDate& d);
inline CalDate jalaliToGregorian(const CalDate& d) {
  return convert(Calendar::Jalali, Calendar::Gregorian, d);
}
inline CalDate gregorianToJalali(const CalDate& d) {
  return convert(Calendar::Gregorian, Calendar::Jalali, d);
}

// ---------------------------------------------------------------------------
// Week day, Julian day
// ---------------------------------------------------------------------------

/** 0 = Sunday .. 6 = Saturday, for a day count since 1970-01-01. */
unsigned weekdayFromDays(int64_t days);
/** Weekday of a date in either calendar. */
uint8_t dayOfWeek(Calendar cal, const CalDate& d);
/** Weekday (UTC) of a Unix time. */
unsigned weekdayFromUnix(int64_t unixSec);
/** Persian week for a weekday from this library: 0 = Saturday .. 6 = Friday. */
inline unsigned toJalaliWeekday(unsigned weekday) { return (weekday + 1) % 7; }

/** Standard definitions: JDN of 1970-01-01 is 2440588, MJD of 1858-11-17 is 0. */
inline int32_t julianDayNumber(Calendar cal, const CalDate& d) { return toDays(cal, d) + 2440588; }
inline CalDate fromJulianDayNumber(Calendar cal, int32_t jdn) { return fromDays(cal, jdn - 2440588); }
inline int32_t modifiedJulianDay(Calendar cal, const CalDate& d) { return toDays(cal, d) + 40587; }
inline CalDate fromModifiedJulianDay(Calendar cal, int32_t mjd) { return fromDays(cal, mjd - 40587); }

// ---------------------------------------------------------------------------
// Unix time
// ---------------------------------------------------------------------------

/**
 * Seconds since 1970-01-01 00:00:00 for fields written in calendar `cal`.
 * The fields are taken as they are (UTC, or any local time the caller keeps
 * track of); no zone is applied.
 */
int64_t toUnix(Calendar cal, const CalDateTime& dt);
CalDateTime fromUnix(Calendar cal, int64_t unixSec);

// ---------------------------------------------------------------------------
// From the results of the other helpers (local time of a zone, parsed text)
// ---------------------------------------------------------------------------

/** The Gregorian date of a LocalTime (from toLocal()) or of parsed fields, to hand to gregorianToJalali(). */
inline CalDate toCalDate(const LocalTime& l) {
  const CalDate d = {(uint16_t)l.year, l.month, l.day};
  return d;
}
inline CalDate toCalDate(const DateTimeFields& f) {
  const CalDate d = {(uint16_t)f.year, f.month, f.day};
  return d;
}
inline CalTime toCalTime(const LocalTime& l) {
  const CalTime t = {l.hour, l.minute, l.second};
  return t;
}

// ---------------------------------------------------------------------------
// Text
// ---------------------------------------------------------------------------

/**
 * Reads "YYYY/MM/DD" or "YYYY-MM-DD". Checks the form only (digits and
 * separators), not the calendar: use isValidDate() for that. Anything after
 * the 10th character must be the end of the text or a space. Use this for
 * Jalali dates; parseDate() of DateTimeParse.h checks against the Gregorian calendar.
 */
bool parseYmd(const char* text, CalDate& out);
void formatYmd(const CalDate& d, char* out);  ///< "YYYY/MM/DD", YMD_TEXT_SIZE bytes
void formatHms(const CalTime& t, char* out);  ///< "HH:MM:SS", HMS_TEXT_SIZE bytes

/** Persian month name in Latin letters, 1..12 ("Farvardin" .. "Esfand"); "" for anything else. */
const char* jalaliMonthName(unsigned month);
/** Persian weekday name in Latin letters for a weekday of this library (0 = Sunday = "Yekshanbe" .. 6 = "Shanbe"). */
const char* jalaliWeekdayName(unsigned weekday);

}  // namespace zamankit
