/**
 * @file TzInfo.h
 * @brief A readable summary of a time zone: what a POSIX TZ string means.
 *
 * For settings pages, admin panels and logs: give a POSIX TZ string (or a
 * TzRule) and a UTC time, get names, offsets, the DST rules in words, the DST
 * start and end of the current year as UTC and local times, and the next
 * change after that time.
 *
 * @code
 *   zamankit::TzInfo info;
 *   if (zamankit::describeTz("CET-1CEST,M3.5.0,M10.5.0/3", utcNow, info)) {
 *     // info.stdName "CET", info.stdOffsetText "+01:00", info.hasDst, info.dstName "CEST",
 *     // info.start.rule "last Sunday of March at 02:00", info.start.local (03:00 CEST),
 *     // info.next.utcSec, info.now (local time now, abbreviation, DST flag)
 *   }
 * @endcode
 *
 * No heap, no globals, no float. All text is written into fixed buffers.
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "TzRule.h"

namespace zamankit {

enum {
  TZ_OFFSET_TEXT_MAX = 12,  ///< "+HH:MM:SS" with the NUL, with room for large hours
  TZ_RULE_TEXT_MAX = 80     ///< the longest text describeRule() writes, with the NUL
};

/** One DST change (a start or an end). */
struct TzChange {
  bool valid;       ///< false when the zone has no DST
  bool toDst;       ///< true: clocks go forward into DST; false: back to standard time
  int32_t shiftSec; ///< how far the clock moves: +3600 at a start, -3600 at an end (as the zone says)
  int64_t utcSec;   ///< the instant of the change, UTC seconds since the epoch
  LocalTime local;  ///< the local time right after the change (new offset and abbreviation applied)
  char rule[TZ_RULE_TEXT_MAX];  ///< the rule in words, e.g. "last Sunday of March at 02:00"

  TzChange();
};

/** Everything about a zone at one moment. */
struct TzInfo {
  bool valid;  ///< false if the TZ text could not be read (everything else is then zero)

  char stdName[TZ_NAME_MAX];            ///< e.g. "CET", or "+0330" for a name written as <+0330>
  int32_t stdOffsetSec;                 ///< seconds EAST of UTC
  char stdOffsetText[TZ_OFFSET_TEXT_MAX];  ///< e.g. "+01:00"

  bool hasDst;
  char dstName[TZ_NAME_MAX];            ///< valid if hasDst
  int32_t dstOffsetSec;                 ///< valid if hasDst, seconds EAST of UTC
  int32_t dstSaveSec;                   ///< dstOffsetSec - stdOffsetSec; negative for "negative DST" zones
  char dstOffsetText[TZ_OFFSET_TEXT_MAX];  ///< valid if hasDst

  LocalTime now;  ///< local time at `utcNow`: fields, abbreviation, DST flag, offset
  int32_t year;   ///< the local year of `now`; `start` and `end` belong to it

  TzChange start;  ///< DST start in `year`   (valid if hasDst)
  TzChange end;    ///< DST end in `year`     (valid if hasDst)
  TzChange next;   ///< the first change after `utcNow`, this year or the next (valid if hasDst)

  TzInfo();
};

/**
 * @brief Offset as text: "+03:30", "-05:00", "+00:00"; ":SS" is added if there are seconds.
 * @return the length, or 0 if `out` is too small (then `out[0]` is NUL when outSize > 0).
 */
size_t formatUtcOffset(int32_t offsetSec, char* out, size_t outSize);

/**
 * @brief A DST rule in words.
 *
 *  - Mm.w.d : "last Sunday of March at 02:00", "first Sunday of November at 02:00"
 *  - Jn     : "day 79 of the year, 29 February not counted, at 23:00"
 *  - n      : "day 60 of the year (0 = 1 January, 29 February counted), at 02:00"
 *
 * The time is the local wall-clock time of the change as the rule gives it (standard time for a start,
 * DST time for an end). It may be negative or beyond 24:00 (POSIX), and has seconds only if the rule does.
 * @return the length, or 0 if `out` is too small.
 */
size_t describeRule(const TzRule::Rule& rule, char* out, size_t outSize);

/** Describes a zone that is already parsed. `utcNow` fixes the year and the "next change". */
void describeTz(const TzRule& tz, int64_t utcNow, TzInfo& out);

/**
 * @brief Parses a POSIX TZ string and describes it.
 * @return false if the string is not valid; `out` is then reset (out.valid == false).
 */
bool describeTz(const char* posixTz, int64_t utcNow, TzInfo& out);

}  // namespace zamankit
