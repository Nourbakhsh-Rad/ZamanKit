/**
 * @file TzRule.h
 * @brief Stateless time zone and DST engine based on POSIX TZ strings.
 *
 * Nothing here touches the clock or any global state. Every consumer passes
 * its own TzRule, so two displays can show two different zones at once.
 *
 * Supported POSIX TZ syntax:
 *
 *     std offset [dst [offset] [,start[/time],end[/time]]]
 *
 *  - Names: 3 or more letters, or any text in angle brackets, for example
 *    `<+0330>`.
 *  - Offsets: `[+|-]hh[:mm[:ss]]`. As in POSIX, a positive offset is WEST of
 *    Greenwich ("EST5" is UTC-5). The library converts it to seconds EAST
 *    of UTC internally.
 *  - Rules: `Mm.w.d` (month, week 1..5 where 5 means "last", weekday 0=Sun),
 *    `Jn` (day 1..365, February 29 is never counted) or `n` (day 0..365,
 *    February 29 is counted in leap years). Optional `/time` is the local
 *    wall-clock time of the change, default 02:00:00, range -167..167 h.
 *  - If DST has no rule, the US rule `M3.2.0,M11.1.0` is used (POSIX default).
 *
 * Examples:
 *     "<+0330>-3:30"                      Iran (no DST)
 *     "CET-1CEST,M3.5.0,M10.5.0/3"         Central Europe
 *     "EST5EDT,M3.2.0,M11.1.0"             US Eastern
 *     "AEST-10AEDT,M10.1.0,M4.1.0/3"       Sydney (southern hemisphere)
 */
#pragma once

#include <stdint.h>

namespace zamankit {

/** Maximum zone abbreviation length, including the terminating NUL. */
enum { TZ_NAME_MAX = 12 };

// ---------------------------------------------------------------------------
// Civil calendar helpers (proleptic Gregorian, valid for the full int64 range
// that makes sense). Algorithms by Howard Hinnant (public domain).
// ---------------------------------------------------------------------------

/** Days since 1970-01-01 for a civil date. `month` is 1..12, `day` is 1..31. */
inline int64_t daysFromCivil(int64_t y, unsigned m, unsigned d) {
  y -= (m <= 2) ? 1 : 0;
  const int64_t era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = (unsigned)(y - era * 400);
  const unsigned doy = (153u * (m > 2 ? m - 3 : m + 9) + 2u) / 5u + d - 1u;
  const unsigned doe = yoe * 365u + yoe / 4u - yoe / 100u + doy;
  return era * 146097 + (int64_t)doe - 719468;
}

/**
 * @brief Unix seconds for a broken-down UTC date and time.
 *
 * What GPS receivers, RTC chips and similar sources report. Plain calendar
 * arithmetic: no validation, no time zone, no leap seconds (a seconds value
 * of 60 simply rolls into the next minute).
 */
inline int64_t unixFromCivil(int64_t year, unsigned month, unsigned day, unsigned hour,
                             unsigned minute, unsigned second) {
  return daysFromCivil(year, month, day) * 86400 + (int64_t)hour * 3600 + (int64_t)minute * 60 +
         (int64_t)second;
}

/** Inverse of daysFromCivil(). */
inline void civilFromDays(int64_t z, int32_t& y, unsigned& m, unsigned& d) {
  z += 719468;
  const int64_t era = (z >= 0 ? z : z - 146096) / 146097;
  const unsigned doe = (unsigned)(z - era * 146097);
  const unsigned yoe = (doe - doe / 1460u + doe / 36524u - doe / 146096u) / 365u;
  const int64_t yy = (int64_t)yoe + era * 400;
  const unsigned doy = doe - (365u * yoe + yoe / 4u - yoe / 100u);
  const unsigned mp = (5u * doy + 2u) / 153u;
  d = doy - (153u * mp + 2u) / 5u + 1u;
  m = mp < 10u ? mp + 3u : mp - 9u;
  y = (int32_t)(yy + (m <= 2 ? 1 : 0));
}

inline bool isLeapYear(int64_t y) {
  return (y % 4 == 0) && ((y % 100 != 0) || (y % 400 == 0));
}

/** Number of days in a month (1..12). */
inline unsigned daysInMonth(int64_t y, unsigned m) {
  static const unsigned char dm[12] = {31, 28, 31, 30, 31, 30,
                                       31, 31, 30, 31, 30, 31};
  return (m == 2 && isLeapYear(y)) ? 29u : dm[(m - 1) % 12];
}

// ---------------------------------------------------------------------------
// Result types
// ---------------------------------------------------------------------------

/** Broken-down local time. */
struct LocalTime {
  int32_t year;          ///< e.g. 2026
  uint8_t month;         ///< 1..12
  uint8_t day;           ///< 1..31
  uint8_t hour;          ///< 0..23
  uint8_t minute;        ///< 0..59
  uint8_t second;        ///< 0..59
  uint8_t weekday;       ///< 0 = Sunday .. 6 = Saturday
  uint16_t yearDay;      ///< 0..365, days since January 1st
  int32_t utcOffsetSec;  ///< Offset applied, seconds EAST of UTC
  bool isDst;            ///< True if DST is in effect
  char abbrev[TZ_NAME_MAX];  ///< Zone abbreviation in effect

  LocalTime();
};

/** Outcome of converting a local time back to UTC. */
enum class ToUtcStatus : uint8_t {
  Ok = 0,           ///< Exactly one UTC instant matches.
  Ambiguous = 1,    ///< The local time occurs twice (clocks went back).
  Nonexistent = 2,  ///< The local time is skipped (clocks went forward).
};

struct ToUtcResult {
  int64_t utcSec;      ///< Resulting UTC seconds since the epoch.
  ToUtcStatus status;  ///< See ToUtcStatus.
  bool isDst;          ///< Whether the chosen instant is in DST.
};

// ---------------------------------------------------------------------------
// TzRule
// ---------------------------------------------------------------------------

/**
 * @brief A parsed time zone rule. Cheap to copy, no heap, no globals.
 *
 * A default-constructed TzRule is plain UTC.
 */
class TzRule {
 public:
  /** One DST transition rule. */
  struct Rule {
    enum Type : uint8_t { M = 0, J = 1, N = 2 };
    uint8_t type;      ///< M, J or N.
    uint8_t month;     ///< M rules: 1..12.
    uint8_t week;      ///< M rules: 1..5 (5 = last).
    uint8_t wday;      ///< M rules: 0..6 (0 = Sunday).
    uint16_t day;      ///< J rules: 1..365, N rules: 0..365.
    int32_t timeSec;   ///< Local wall-clock time of the change, seconds.
  };

  char stdName[TZ_NAME_MAX];
  char dstName[TZ_NAME_MAX];
  int32_t stdOffset;  ///< Seconds EAST of UTC.
  int32_t dstOffset;  ///< Seconds EAST of UTC (valid if hasDst).
  bool hasDst;
  Rule start;  ///< Start of DST, local standard time.
  Rule end;    ///< End of DST, local DST time.

  /** Creates plain UTC. */
  TzRule();

  /**
   * @brief Parses a POSIX TZ string.
   * @return true on success. On failure the object is left unchanged.
   */
  bool parse(const char* posixTz);

  /** Convenience: builds a rule from a string, falling back to UTC on error. */
  static TzRule fromString(const char* posixTz);

  /** UTC offset (seconds east) in effect at a UTC instant. */
  int32_t utcOffsetAt(int64_t utcSec, bool* isDst = nullptr) const;

  /**
   * @brief UTC instants of the DST start and end that belong to `year`.
   * @return false if the zone has no DST (outputs are then untouched).
   *
   * In the southern hemisphere `startUtc` is later in the year than `endUtc`.
   */
  bool transitions(int32_t year, int64_t& startUtc, int64_t& endUtc) const;
};

// ---------------------------------------------------------------------------
// Conversions
// ---------------------------------------------------------------------------

/** Converts UTC seconds since the epoch to local time in the given zone. */
LocalTime toLocal(int64_t utcSec, const TzRule& tz);

/**
 * @brief Converts a local time back to UTC.
 *
 * Only year, month, day, hour, minute and second of `local` are used, and
 * they are normalized arithmetically (for example day 32 rolls over).
 *
 * - Ambiguous local times (the repeated hour when clocks go back) resolve to
 *   the DST reading unless `preferStd` is true. In ordinary zones the DST
 *   reading is the first occurrence of the repeated hour.
 * - Nonexistent local times (the skipped hour when clocks go forward) are
 *   interpreted with the offset in effect before the change, so 02:30 in a
 *   skipped 02:00..03:00 hour becomes 03:30 DST.
 * In both cases `status` tells the caller what happened.
 */
ToUtcResult toUtc(const LocalTime& local, const TzRule& tz,
                  bool preferStd = false);

}  // namespace zamankit
