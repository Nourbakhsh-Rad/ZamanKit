/**
 * @file TzRule.cpp
 * @brief POSIX TZ parser and UTC <-> local conversion. No heap, no globals.
 */
#include "TzRule.h"

#include <string.h>

namespace zamankit {

namespace {

inline int64_t floorDiv(int64_t a, int64_t b) {
  int64_t q = a / b;
  if ((a % b != 0) && ((a < 0) != (b < 0))) --q;
  return q;
}

inline int64_t floorMod(int64_t a, int64_t b) { return a - floorDiv(a, b) * b; }

inline bool isAlpha(char c) {
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}
inline bool isDigit(char c) { return c >= '0' && c <= '9'; }

// --- parsing helpers --------------------------------------------------------

bool parseName(const char*& p, char* out) {
  size_t n = 0;
  if (*p == '<') {
    ++p;
    while (*p && *p != '>') {
      const char c = *p;
      if (!(isAlpha(c) || isDigit(c) || c == '+' || c == '-')) return false;
      if (n >= TZ_NAME_MAX - 1) return false;
      out[n++] = c;
      ++p;
    }
    if (*p != '>' || n == 0) return false;
    ++p;
  } else {
    while (isAlpha(*p)) {
      if (n >= TZ_NAME_MAX - 1) return false;
      out[n++] = *p++;
    }
    if (n < 3) return false;
  }
  out[n] = '\0';
  return true;
}

/** Reads 1..maxDigits decimal digits. Fails if more digits follow. */
bool parseUInt(const char*& p, int32_t& v, int maxDigits) {
  if (!isDigit(*p)) return false;
  int32_t x = 0;
  int n = 0;
  while (isDigit(*p)) {
    if (++n > maxDigits) return false;
    x = x * 10 + (*p - '0');
    ++p;
  }
  v = x;
  return true;
}

/** Parses [+|-]hh[:mm[:ss]] into signed seconds. */
bool parseHms(const char*& p, int32_t& secs, int32_t maxHours) {
  int sign = 1;
  if (*p == '+' || *p == '-') {
    if (*p == '-') sign = -1;
    ++p;
  }
  int32_t h = 0, m = 0, s = 0;
  if (!parseUInt(p, h, 3) || h > maxHours) return false;
  if (*p == ':') {
    ++p;
    if (!parseUInt(p, m, 2) || m > 59) return false;
    if (*p == ':') {
      ++p;
      if (!parseUInt(p, s, 2) || s > 59) return false;
    }
  }
  secs = sign * (h * 3600 + m * 60 + s);
  return true;
}

bool parseRule(const char*& p, TzRule::Rule& r) {
  memset(&r, 0, sizeof(r));
  int32_t v = 0;
  if (*p == 'M') {
    ++p;
    r.type = TzRule::Rule::M;
    if (!parseUInt(p, v, 2) || v < 1 || v > 12) return false;
    r.month = (uint8_t)v;
    if (*p++ != '.') return false;
    if (!parseUInt(p, v, 1) || v < 1 || v > 5) return false;
    r.week = (uint8_t)v;
    if (*p++ != '.') return false;
    if (!parseUInt(p, v, 1) || v > 6) return false;
    r.wday = (uint8_t)v;
  } else if (*p == 'J') {
    ++p;
    r.type = TzRule::Rule::J;
    if (!parseUInt(p, v, 3) || v < 1 || v > 365) return false;
    r.day = (uint16_t)v;
  } else if (isDigit(*p)) {
    r.type = TzRule::Rule::N;
    if (!parseUInt(p, v, 3) || v > 365) return false;
    r.day = (uint16_t)v;
  } else {
    return false;
  }
  r.timeSec = 2 * 3600;  // POSIX default: 02:00:00
  if (*p == '/') {
    ++p;
    if (!parseHms(p, r.timeSec, 167)) return false;
  }
  return true;
}

// --- rule evaluation --------------------------------------------------------

/** Epoch day number on which `r` fires in `year`. */
int64_t ruleDay(const TzRule::Rule& r, int32_t year) {
  const int64_t jan1 = daysFromCivil(year, 1, 1);
  switch (r.type) {
    case TzRule::Rule::J: {
      // Day 1..365, February 29 is never counted.
      int64_t n = r.day;
      if (isLeapYear(year) && n >= 60) ++n;
      return jan1 + (n - 1);
    }
    case TzRule::Rule::N:
      return jan1 + r.day;
    default: {  // M
      const int64_t first = daysFromCivil(year, r.month, 1);
      const int wd1 = (int)floorMod(first + 4, 7);  // 1970-01-01 was Thursday
      int day = 1 + ((int)r.wday - wd1 + 7) % 7 + (r.week - 1) * 7;
      if ((unsigned)day > daysInMonth(year, r.month)) day -= 7;  // "last"
      return first + (day - 1);
    }
  }
}

int32_t yearOf(int64_t secs) {
  int32_t y;
  unsigned m, d;
  civilFromDays(floorDiv(secs, 86400), y, m, d);
  return y;
}

}  // namespace

// ---------------------------------------------------------------------------
// LocalTime / TzRule
// ---------------------------------------------------------------------------
LocalTime::LocalTime()
    : year(1970),
      month(1),
      day(1),
      hour(0),
      minute(0),
      second(0),
      weekday(4),
      yearDay(0),
      utcOffsetSec(0),
      isDst(false) {
  abbrev[0] = '\0';
}

TzRule::TzRule() : stdOffset(0), dstOffset(0), hasDst(false) {
  memset(stdName, 0, sizeof(stdName));
  memset(dstName, 0, sizeof(dstName));
  memset(&start, 0, sizeof(start));
  memset(&end, 0, sizeof(end));
  memcpy(stdName, "UTC", 4);
}

bool TzRule::parse(const char* posixTz) {
  if (!posixTz) return false;
  const char* p = posixTz;
  TzRule t;  // work on a copy so a failed parse leaves *this untouched
  memset(t.stdName, 0, sizeof(t.stdName));

  if (!parseName(p, t.stdName)) return false;
  int32_t west = 0;
  if (!parseHms(p, west, 24)) return false;  // offset is required
  t.stdOffset = -west;                       // POSIX: positive = west

  t.hasDst = false;
  if (*p != '\0') {
    if (!parseName(p, t.dstName)) return false;
    t.hasDst = true;
    if (*p != '\0' && *p != ',') {
      int32_t dstWest = 0;
      if (!parseHms(p, dstWest, 24)) return false;
      t.dstOffset = -dstWest;
    } else {
      t.dstOffset = t.stdOffset + 3600;  // POSIX default: one hour ahead
    }
    if (*p == ',') {
      ++p;
      if (!parseRule(p, t.start)) return false;
      if (*p++ != ',') return false;
      if (!parseRule(p, t.end)) return false;
    } else {
      const char* def = "M3.2.0,M11.1.0";  // POSIX/US default rule
      if (!parseRule(def, t.start)) return false;
      ++def;  // skip ','
      if (!parseRule(def, t.end)) return false;
    }
  }
  if (*p != '\0') return false;  // trailing garbage

  *this = t;
  return true;
}

TzRule TzRule::fromString(const char* posixTz) {
  TzRule t;
  if (!t.parse(posixTz)) return TzRule();
  return t;
}

bool TzRule::transitions(int32_t year, int64_t& startUtc, int64_t& endUtc) const {
  if (!hasDst) return false;
  // DST starts at the given wall-clock time in standard time and ends at the
  // given wall-clock time in DST.
  startUtc = ruleDay(start, year) * 86400 + start.timeSec - stdOffset;
  endUtc = ruleDay(end, year) * 86400 + end.timeSec - dstOffset;
  return true;
}

int32_t TzRule::utcOffsetAt(int64_t utcSec, bool* isDstOut) const {
  bool dst = false;
  if (hasDst) {
    int64_t s = 0, e = 0;
    transitions(yearOf(utcSec + stdOffset), s, e);
    if (s < e) {
      dst = (utcSec >= s && utcSec < e);  // northern hemisphere
    } else if (s > e) {
      dst = (utcSec >= s || utcSec < e);  // southern: DST spans New Year
    }                                     // s == e: no DST
  }
  if (isDstOut) *isDstOut = dst;
  return dst ? dstOffset : stdOffset;
}

// ---------------------------------------------------------------------------
// Conversions
// ---------------------------------------------------------------------------
LocalTime toLocal(int64_t utcSec, const TzRule& tz) {
  LocalTime lt;
  bool dst = false;
  const int32_t off = tz.utcOffsetAt(utcSec, &dst);

  const int64_t local = utcSec + off;
  const int64_t days = floorDiv(local, 86400);
  const int64_t sod = local - days * 86400;

  unsigned m, d;
  civilFromDays(days, lt.year, m, d);
  lt.month = (uint8_t)m;
  lt.day = (uint8_t)d;
  lt.hour = (uint8_t)(sod / 3600);
  lt.minute = (uint8_t)((sod % 3600) / 60);
  lt.second = (uint8_t)(sod % 60);
  lt.weekday = (uint8_t)floorMod(days + 4, 7);  // 1970-01-01 was Thursday
  lt.yearDay = (uint16_t)(days - daysFromCivil(lt.year, 1, 1));
  lt.utcOffsetSec = off;
  lt.isDst = dst;
  strncpy(lt.abbrev, dst ? tz.dstName : tz.stdName, TZ_NAME_MAX - 1);
  lt.abbrev[TZ_NAME_MAX - 1] = '\0';
  return lt;
}

ToUtcResult toUtc(const LocalTime& lt, const TzRule& tz, bool preferStd) {
  const int64_t localSecs =
      daysFromCivil(lt.year, lt.month, lt.day) * 86400 +
      (int64_t)lt.hour * 3600 + (int64_t)lt.minute * 60 + lt.second;

  ToUtcResult r;
  r.status = ToUtcStatus::Ok;
  r.isDst = false;

  if (!tz.hasDst) {
    r.utcSec = localSecs - tz.stdOffset;
    return r;
  }

  // Try both offsets; a candidate is valid if the zone really is in that
  // state at the resulting UTC instant.
  const int64_t uStd = localSecs - tz.stdOffset;
  const int64_t uDst = localSecs - tz.dstOffset;
  bool d = false;
  const bool okStd = (tz.utcOffsetAt(uStd, &d) == tz.stdOffset) && !d;
  const bool okDst = (tz.utcOffsetAt(uDst, &d) == tz.dstOffset) && d;

  if (okStd && okDst) {
    r.status = ToUtcStatus::Ambiguous;
    // The caller chooses the interpretation explicitly. In every ordinary
    // zone the DST reading is the first occurrence; in a zone with negative
    // DST (e.g. Europe/Dublin) it is the second.
    r.utcSec = preferStd ? uStd : uDst;
    r.isDst = !preferStd;
  } else if (okStd) {
    r.utcSec = uStd;
    r.isDst = false;
  } else if (okDst) {
    r.utcSec = uDst;
    r.isDst = true;
  } else {
    // Skipped local time: use the offset in effect before the change.
    r.status = ToUtcStatus::Nonexistent;
    r.utcSec = uStd;
    tz.utcOffsetAt(uStd, &r.isDst);
  }
  return r;
}

}  // namespace zamankit
