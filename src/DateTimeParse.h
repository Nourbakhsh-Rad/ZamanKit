/**
 * @file DateTimeParse.h
 * @brief Reads dates, times and zone offsets from text in common formats.
 *
 * Meant for settings screens, web forms, serial commands, HTTP headers and
 * build stamps. No heap, no locale, no libc date functions. Proleptic
 * Gregorian calendar; other calendars are converted by the caller first.
 *
 * Supported text (case-insensitive, extra white space allowed):
 *
 * | Kind                | Examples                                                        |
 * |---------------------|-----------------------------------------------------------------|
 * | ISO 8601 extended   | `2026-03-20`, `2026-03-20T23:00`, `2026-03-20 23:00:15.25+03:30`, `...Z` |
 * | ISO 8601 basic      | `20260320`, `20260320T230000Z` (also iCalendar and ICS)         |
 * | Numeric with / . -  | `20/03/2026`, `03/20/2026`, `20.3.26`, `2026/03/20` (order set by DtOptions) |
 * | Month names         | `20 March 2026`, `Mar 20, 2026`, `March 20th 2026`, `20-Mar-26` |
 * | With weekday        | `Fri, 20 Mar 2026 23:00:00 GMT` (RFC 2822 / HTTP), `Fri Mar 20 23:00:00 2026` (asctime) |
 * | Time of day         | `23:30`, `23:30:15`, `23:30:15.250`, `11:30 PM`, `11 pm`        |
 * | Compact time        | `2330`, `233015` (parseTime only; a zone only after a space, as `Z` or as `+hhmm`) |
 * | Zone                | `Z`, `UTC`, `GMT`, `+03:30`, `-0500`, `+3`, `UTC+3:30`, `EST`, `PDT`, ... |
 *
 * A numeric date whose first number has four digits is always year-month-day.
 * Otherwise DtOptions::order tells which of day and month comes first.
 * A weekday name is accepted and ignored (it is not checked against the date).
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "DateTimeFields.h"

namespace zamankit {

/** Order of the numbers in a numeric date such as `03/04/2026`. */
enum class DateOrder : uint8_t { DMY, MDY, YMD };

struct DtOptions {
  DateOrder order;        ///< used when the year is not written first with four digits
  uint8_t twoDigitPivot;  ///< two-digit year `yy`: yy >= pivot gives 19yy, otherwise 20yy
  /** Defaults: day first; pivot 69 as in POSIX (69..99 -> 1969..1999, 00..68 -> 2000..2068). */
  DtOptions(DateOrder o = DateOrder::DMY, uint8_t pivot = 69) : order(o), twoDigitPivot(pivot) {}
};

/**
 * @brief Date, time, or date and time, in any supported format.
 *
 * `out.hasDate`, `out.hasTime` and `out.hasOffset` say what the text contained.
 * `out` is only changed on success. A zone is accepted only after a time.
 */
DtStatus parseDateTime(const char* text, DateTimeFields& out, const DtOptions& opt = DtOptions());

/** Date only. A time or zone after the date gives TrailingText. */
DtStatus parseDate(const char* text, DateTimeFields& out, const DtOptions& opt = DtOptions());

/**
 * @brief Time of day only, with an optional zone. Also accepts `2330` and
 *        `233015` (hour and minute, with or without seconds).
 */
DtStatus parseTime(const char* text, DateTimeFields& out);

/** ISO 8601 only (extended and basic). Anything else gives BadFormat. */
DtStatus parseIso8601(const char* text, DateTimeFields& out);

/**
 * @brief The three HTTP date formats (`Sun, 06 Nov 1994 08:49:37 GMT`,
 *        `Sunday, 06-Nov-94 08:49:37 GMT`, `Sun Nov  6 08:49:37 1994`).
 *
 * Needs date and time; the zone must be GMT/UTC if given. The result has an
 * offset of 0. Other text formats are not rejected explicitly.
 */
DtStatus parseHttpDate(const char* text, DateTimeFields& out);

/**
 * @brief The compiler's `__DATE__` ("Mar 20 2026", the day may be space
 *        padded) and `__TIME__` ("23:00:00"). No zone.
 *
 * @code
 *   DateTimeFields f;
 *   parseBuildTimestamp(__DATE__, __TIME__, f);
 * @endcode
 */
DtStatus parseBuildTimestamp(const char* date, const char* time, DateTimeFields& out);

/**
 * @brief A zone offset alone: `+03:30`, `-0500`, `+3`, `Z`, `UTC`, `GMT`,
 *        `UTC+3:30`, `EST`, ... Result in seconds EAST of UTC.
 */
DtStatus parseUtcOffset(const char* text, int32_t& offsetSec);

/** 1..12 for an English month name or abbreviation ("mar", "March", "Sept"), else 0. */
int monthFromName(const char* name);

/** 0 = Sunday .. 6 for an English weekday name or abbreviation ("tue", "Tuesday"), else -1. */
int weekdayFromName(const char* name);

}  // namespace zamankit
