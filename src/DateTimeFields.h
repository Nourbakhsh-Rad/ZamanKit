/**
 * @file DateTimeFields.h
 * @brief Broken-down date and time as read from text, numbers or chips.
 *
 * The common result type of the helpers in DateTimeParse.h and
 * DateTimeCodec.h. Calendar is **proleptic Gregorian**. Dates in other
 * calendars (Jalali, Hebrew, Islamic, ...) are converted to Gregorian by the
 * caller first; nothing here knows about them.
 *
 * A parsed value may have only a date, only a time, or both, and may carry a
 * zone offset. The flags say which parts are present.
 */
#pragma once

#include <stdint.h>

#include "TzRule.h"

namespace zamankit {

struct DateTimeFields {
  int32_t year;       ///< full year, e.g. 2026
  uint8_t month;      ///< 1..12
  uint8_t day;        ///< 1..31
  uint8_t hour;       ///< 0..23
  uint8_t minute;     ///< 0..59
  uint8_t second;     ///< 0..60 (60 = leap second; it rolls into the next minute in conversions)
  uint32_t usec;      ///< 0..999999
  bool hasDate;       ///< year, month and day are valid
  bool hasTime;       ///< hour, minute, second and usec are valid
  bool hasOffset;     ///< the text or source gave a zone offset
  int32_t offsetSec;  ///< zone offset in seconds EAST of UTC, valid if hasOffset

  DateTimeFields()
      : year(1970),
        month(1),
        day(1),
        hour(0),
        minute(0),
        second(0),
        usec(0),
        hasDate(false),
        hasTime(false),
        hasOffset(false),
        offsetSec(0) {}
};

/** Result of the parsing helpers. */
enum class DtStatus : uint8_t {
  Ok = 0,
  Empty,        ///< nothing but white space
  BadFormat,    ///< the text does not match a supported format
  OutOfRange,   ///< the format matches but a value is impossible (month 13, 30 February, 25:00)
  TrailingText, ///< a valid value is followed by something else
};

/** True if year, month and day name a real calendar day. */
inline bool isValidDate(int32_t year, unsigned month, unsigned day) {
  return month >= 1 && month <= 12 && day >= 1 && day <= daysInMonth(year, month);
}

/** True if the time of day is possible. A second of 60 is accepted (leap second). */
inline bool isValidTime(unsigned hour, unsigned minute, unsigned second) {
  return hour < 24 && minute < 60 && second <= 60;
}

/** True if the fields that are marked present are all valid. */
inline bool isValid(const DateTimeFields& f) {
  if (f.hasDate && !isValidDate(f.year, f.month, f.day)) return false;
  if (f.hasTime && (!isValidTime(f.hour, f.minute, f.second) || f.usec > 999999u)) return false;
  return true;
}

/**
 * @brief Unix seconds (UTC) of the fields; the microseconds are ignored.
 *
 * Needs a date. A missing time counts as 00:00:00. The offset of the fields is
 * used if they have one; otherwise `defaultOffsetSec` (east of UTC, 0 for UTC)
 * says what zone the local time was in.
 *
 * @return false if there is no date or a field is invalid.
 */
inline bool toUnixSec(const DateTimeFields& f, int32_t defaultOffsetSec, int64_t& out) {
  if (!f.hasDate || !isValid(f)) return false;
  const int32_t off = f.hasOffset ? f.offsetSec : defaultOffsetSec;
  const unsigned h = f.hasTime ? f.hour : 0u, m = f.hasTime ? f.minute : 0u,
                 s = f.hasTime ? f.second : 0u;
  out = unixFromCivil(f.year, f.month, f.day, h, m, s) - off;
  return true;
}

/** Unix microseconds (UTC) of the fields. Same rules as toUnixSec(). */
inline bool toUnixUs(const DateTimeFields& f, int32_t defaultOffsetSec, int64_t& out) {
  int64_t sec = 0;
  if (!toUnixSec(f, defaultOffsetSec, sec)) return false;
  out = sec * 1000000LL + (f.hasTime ? (int64_t)f.usec : 0);
  return true;
}

/** UTC fields of a Unix time. Has date, time and an offset of 0. */
inline DateTimeFields fromUnixSec(int64_t sec, uint32_t usec = 0) {
  DateTimeFields f;
  int64_t days = sec / 86400;
  int64_t rem = sec % 86400;
  if (rem < 0) {
    rem += 86400;
    --days;
  }
  int32_t y;
  unsigned m, d;
  civilFromDays(days, y, m, d);
  f.year = y;
  f.month = (uint8_t)m;
  f.day = (uint8_t)d;
  f.hour = (uint8_t)(rem / 3600);
  f.minute = (uint8_t)((rem / 60) % 60);
  f.second = (uint8_t)(rem % 60);
  f.usec = usec;
  f.hasDate = f.hasTime = f.hasOffset = true;
  f.offsetSec = 0;
  return f;
}

}  // namespace zamankit
