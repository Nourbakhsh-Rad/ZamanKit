/**
 * @file TzBuilder.h
 * @brief Builds a POSIX TZ string from user-level settings.
 *
 * For devices where the user enters the time zone and the DST rule on a
 * screen or a web page instead of typing a POSIX string. Two ways of giving a
 * DST change are supported, and they can be mixed:
 *
 *  1. **Weekday rule**: "the 1st Sunday of March at 23:30",
 *     "the 3rd Tuesday of October at 00:00" (week 5 = the last one).
 *     Becomes the POSIX rule `Mm.w.d/time`.
 *  2. **Date rule**: "20 March at 23:00", "18 December at 22:00", the same
 *     date every year. Becomes the POSIX rule `Jn/time`, where `n` is the day
 *     of the year counted as in a non-leap year, so the rule stays on the
 *     same calendar date in leap years. February 29 cannot be expressed.
 *
 * Meaning of the times, as in POSIX:
 *  - the start time is the local **standard** time on the clock just before
 *    DST begins;
 *  - the end time is the local **DST** time on the clock just before DST ends.
 *
 * The offset is given in seconds **east** of UTC (Tehran = +3:30 = 12600,
 * New York = -5:00 = -18000). The function writes it in the POSIX way (west
 * positive) itself.
 *
 * No heap, no globals, no float. The result is checked by parsing it back with
 * TzRule, so a string that is returned always has the meaning that was asked
 * for.
 *
 * @code
 *   char tz[zamankit::TZ_POSIX_MAX];
 *   using zamankit::TzTransition;
 *   TzTransition start = TzTransition::weekdayRule(3, 1, 0, 23, 30);   // 1st Sunday of March, 23:30
 *   TzTransition end   = TzTransition::weekdayRule(10, 3, 2, 0, 0);    // 3rd Tuesday of October, 00:00
 *   zamankit::buildPosixTz(tz, sizeof tz, 12600, &start, &end);
 *   // tz = "<+0330>-3:30<+0430>,M3.1.0/23:30,M10.3.2/0"
 * @endcode
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "TzRule.h"

namespace zamankit {

/** Buffer size that is always enough for a generated string (with the NUL). */
enum { TZ_POSIX_MAX = 96 };

/** Weekday numbers used by the weekday rule (POSIX: 0 = Sunday). */
namespace TzWeekday {
enum : uint8_t { Sunday = 0, Monday, Tuesday, Wednesday, Thursday, Friday, Saturday };
}

/** One DST change, given in one of the two user-level ways. */
struct TzTransition {
  enum Kind : uint8_t { MonthWeekday = 0, MonthDay = 1 };

  uint8_t kind;     ///< MonthWeekday or MonthDay
  uint8_t month;    ///< 1..12
  uint8_t week;     ///< MonthWeekday: 1..5, 5 = the last such weekday of the month
  uint8_t weekday;  ///< MonthWeekday: 0 = Sunday .. 6 = Saturday
  uint8_t day;      ///< MonthDay: 1..31 (February: 1..28)
  int32_t timeSec;  ///< Local wall-clock time of the change in seconds (+-167 h allowed, as POSIX)

  /**
   * "The `week`-th `weekday` of `month`" at hour:minute:second.
   * `week` 1 is the first time that weekday occurs in the month, 5 the last.
   */
  static TzTransition weekdayRule(uint8_t month, uint8_t week, uint8_t weekday, int hour,
                                  int minute = 0, int second = 0);

  /** "`day` `month`" every year at hour:minute:second. */
  static TzTransition dateRule(uint8_t month, uint8_t day, int hour, int minute = 0,
                               int second = 0);
};

/** Result of buildPosixTz(). */
enum class TzBuildStatus : uint8_t {
  Ok = 0,
  BadOffset,       ///< offset or DST saving outside +-24 h, or a DST saving of 0
  BadTransition,   ///< month, week, weekday, day or time out of range; only one transition given
  BadName,         ///< name is not 3..11 letters, or 1..11 of letters, digits, '+' and '-'
  BufferTooSmall,  ///< output buffer too small (TZ_POSIX_MAX is always enough)
  Mismatch,        ///< the parsed result differs from the request (should not happen)
};

/**
 * @brief Writes a POSIX TZ string.
 *
 * @param out          Output buffer (TZ_POSIX_MAX bytes are always enough). Set to "" on failure.
 * @param outSize      Size of `out`.
 * @param utcOffsetSec Standard-time offset, seconds EAST of UTC (Tehran 12600, New York -18000).
 * @param dstStart     Start of DST, or nullptr for a zone without DST.
 * @param dstEnd       End of DST, or nullptr for a zone without DST. Both or none.
 * @param dstSaveSec   How much the clock moves at the start of DST. Default 3600. A negative
 *                     value is allowed (Ireland, in the tz database's view).
 * @param stdName      Abbreviation of the standard time, or nullptr. Letters only, 3..11 characters
 *                     ("CET"), or 1..11 of letters, digits, '+' and '-' ("+0330"); the second kind
 *                     is written in angle brackets. nullptr gives "+0330" style names.
 * @param dstName      Same for DST. nullptr gives a name from the DST offset ("+0430").
 */
TzBuildStatus buildPosixTz(char* out, size_t outSize, int32_t utcOffsetSec,
                           const TzTransition* dstStart = nullptr,
                           const TzTransition* dstEnd = nullptr, int32_t dstSaveSec = 3600,
                           const char* stdName = nullptr, const char* dstName = nullptr);

/** Same as buildPosixTz(), but returns the parsed TzRule. */
TzBuildStatus buildTzRule(TzRule& out, int32_t utcOffsetSec,
                          const TzTransition* dstStart = nullptr,
                          const TzTransition* dstEnd = nullptr, int32_t dstSaveSec = 3600,
                          const char* stdName = nullptr, const char* dstName = nullptr);

}  // namespace zamankit
