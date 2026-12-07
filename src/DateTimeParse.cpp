#include "DateTimeParse.h"

#include <string.h>

namespace zamankit {

namespace {

inline bool isDigit(char c) { return c >= '0' && c <= '9'; }
inline bool isAlpha(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
inline char lower(char c) { return (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c; }

void skipWs(const char*& p) {
  while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') ++p;
}

// separators between the parts of a text date
void skipSeps(const char*& p) {
  while (*p == ' ' || *p == '\t' || *p == ',' || *p == '-' || *p == '/' || *p == '.') ++p;
}

// Maximal run of digits, at most maxDigits. Returns the count, 0 for none, -1 for too many.
int readNum(const char*& p, uint32_t& v, int maxDigits) {
  int n = 0;
  v = 0;
  while (isDigit(*p)) {
    if (++n > maxDigits) return -1;
    v = v * 10u + (uint32_t)(*p - '0');
    ++p;
  }
  return n;
}

// Exactly n digits (more digits may follow).
bool readFixed(const char*& p, int n, uint32_t& v) {
  v = 0;
  for (int i = 0; i < n; ++i) {
    if (!isDigit(p[i])) return false;
    v = v * 10u + (uint32_t)(p[i] - '0');
  }
  p += n;
  return true;
}

size_t wordLen(const char* p) {
  size_t n = 0;
  while (isAlpha(p[n])) ++n;
  return n;
}

bool wordEq(const char* p, size_t n, const char* lowerLiteral) {
  if (strlen(lowerLiteral) != n) return false;
  for (size_t i = 0; i < n; ++i) {
    if (lower(p[i]) != lowerLiteral[i]) return false;
  }
  return true;
}

const char* const kMonths[12] = {"january", "february", "march",     "april",   "may",      "june",
                                 "july",    "august",   "september", "october", "november", "december"};
const char* const kDays[7] = {"sunday", "monday", "tuesday", "wednesday", "thursday", "friday", "saturday"};

// Index of the name that the n letters at p abbreviate (at least 3 letters), or -1.
int matchName(const char* p, size_t n, const char* const* names, int count) {
  if (n < 3) return -1;
  for (int i = 0; i < count; ++i) {
    const size_t len = strlen(names[i]);
    if (n > len) continue;
    bool ok = true;
    for (size_t k = 0; k < n; ++k) {
      if (lower(p[k]) != names[i][k]) {
        ok = false;
        break;
      }
    }
    if (ok) return i;
  }
  return -1;
}

uint32_t expandYear(uint32_t yy, int digits, uint8_t pivot) {
  if (digits >= 3) return yy;
  return (yy >= pivot) ? 1900u + yy : 2000u + yy;
}

// ---- zone offsets --------------------------------------------------------

// 1 = parsed, 0 = not a zone here, -1 = zone with an impossible value
int parseSignedOffset(const char*& p, int32_t& off) {
  const char* q = p;
  const int sign = (*q == '-') ? -1 : 1;
  ++q;
  uint32_t hh = 0, mm = 0;
  const int n = readNum(q, hh, 4);
  if (n == 1 || n == 2) {
    if (*q == ':') {
      ++q;
      if (readNum(q, mm, 2) != 2) return 0;
    }
  } else if (n == 4) {
    mm = hh % 100u;
    hh /= 100u;
  } else {
    return 0;
  }
  if (hh > 23 || mm > 59) return -1;
  off = sign * (int32_t)(hh * 3600u + mm * 60u);
  p = q;
  return 1;
}

int parseZoneAt(const char*& p, int32_t& off) {
  if ((*p == 'Z' || *p == 'z') && !isAlpha(p[1])) {
    off = 0;
    ++p;
    return 1;
  }
  if (*p == '+' || *p == '-') return parseSignedOffset(p, off);
  const size_t n = wordLen(p);
  if (n < 2 || n > 4) return 0;
  struct Z {
    const char* name;
    int hours;
  };
  static const Z zones[] = {{"ut", 0},   {"utc", 0},  {"gmt", 0},  {"est", -5}, {"edt", -4}, {"cst", -6},
                            {"cdt", -5}, {"mst", -7}, {"mdt", -6}, {"pst", -8}, {"pdt", -7}};
  for (size_t i = 0; i < sizeof(zones) / sizeof(zones[0]); ++i) {
    if (!wordEq(p, n, zones[i].name)) continue;
    p += n;
    off = zones[i].hours * 3600;
    if (zones[i].hours == 0 && (*p == '+' || *p == '-')) {  // UTC+3:30, GMT-5
      return parseSignedOffset(p, off);
    }
    return 1;
  }
  return 0;
}

// ---- time of day -----------------------------------------------------------

// "am" / "pm" after optional spaces. Returns true and moves `end` past it.
bool peekMeridiem(const char* r, bool& pm, const char*& end) {
  while (*r == ' ') ++r;
  if (wordLen(r) == 2 && (lower(r[0]) == 'a' || lower(r[0]) == 'p') && lower(r[1]) == 'm') {
    pm = lower(r[0]) == 'p';
    end = r + 2;
    return true;
  }
  return false;
}

// fraction digits after the decimal point -> microseconds (digits beyond the sixth are dropped)
bool readFraction(const char*& p, uint32_t& us) {
  if (!isDigit(*p)) return false;
  us = 0;
  int n = 0;
  while (isDigit(*p)) {
    if (n < 6) {
      us = us * 10u + (uint32_t)(*p - '0');
      ++n;
    }
    ++p;
  }
  while (n < 6) {
    us *= 10u;
    ++n;
  }
  return true;
}

// 1 = time parsed into f, 0 = not a time here, -1 = a time with impossible values
int parseTimeAt(const char*& p, DateTimeFields& f, bool allowCompact) {
  const char* q = p;
  uint32_t h = 0, m = 0, s = 0, us = 0;
  const int nh = readNum(q, h, 6);
  if (nh < 1) return 0;
  bool pm = false;
  const char* afterMer = nullptr;
  if (*q == ':') {
    if (nh > 2) return 0;
    ++q;
    if (readNum(q, m, 2) != 2) return 0;
    if (*q == ':') {
      ++q;
      if (readNum(q, s, 2) != 2) return 0;
      if (*q == '.' || *q == ',') {
        ++q;
        if (!readFraction(q, us)) return 0;
      }
    }
  } else if (nh <= 2 && peekMeridiem(q, pm, afterMer)) {
    // "11 pm": the hour only
  } else if (allowCompact && (nh == 4 || nh == 6) && *q != '-' && *q != '/') {
    // (a '-' or '/' right after the digits would make "2026-03-20" look like the time 20:26)
    if (nh == 4) {
      m = h % 100u;
      h /= 100u;
    } else {
      s = h % 100u;
      m = (h / 100u) % 100u;
      h /= 10000u;
      if (*q == '.' || *q == ',') {
        ++q;
        if (!readFraction(q, us)) return 0;
      }
    }
  } else {
    return 0;
  }
  if (!afterMer && peekMeridiem(q, pm, afterMer)) {
    // fall through to the 12-hour handling below
  }
  if (afterMer) {
    if (h < 1 || h > 12) return -1;
    h = h % 12u + (pm ? 12u : 0u);
    q = afterMer;
  }
  if (!isValidTime(h, m, s)) return -1;
  f.hour = (uint8_t)h;
  f.minute = (uint8_t)m;
  f.second = (uint8_t)s;
  f.usec = us;
  f.hasTime = true;
  p = q;
  return 1;
}

// ---- dates -------------------------------------------------------------------

// "20th", "1st": skips the English ordinal suffix after a day number
void skipOrdinal(const char*& p) {
  static const char* const suf[4] = {"st", "nd", "rd", "th"};
  const size_t n = wordLen(p);
  if (n != 2) return;
  for (int i = 0; i < 4; ++i) {
    if (wordEq(p, n, suf[i])) {
      p += 2;
      return;
    }
  }
}

bool setDate(DateTimeFields& f, uint32_t y, uint32_t m, uint32_t d) {
  if (!isValidDate((int32_t)y, m, d)) return false;
  f.year = (int32_t)y;
  f.month = (uint8_t)m;
  f.day = (uint8_t)d;
  f.hasDate = true;
  return true;
}

// numeric date: 20/03/2026, 03/20/2026, 2026/03/20, 20.3.26, 20-03-2026
// 1 = parsed, 0 = not a numeric date, -1 = impossible values
int parseNumericDateAt(const char*& p, DateTimeFields& f, const DtOptions& opt) {
  const char* q = p;
  uint32_t a = 0, b = 0, c = 0;
  const int na = readNum(q, a, 4);
  if (na < 1) return 0;
  const char sep = *q;
  if (sep != '/' && sep != '.' && sep != '-') return 0;
  ++q;
  const int nb = readNum(q, b, 4);
  if (nb < 1 || *q != sep) return 0;
  ++q;
  const int nc = readNum(q, c, 4);
  if (nc < 1) return 0;

  uint32_t y, m, d;
  if (na == 4) {  // year first
    if (nb > 2 || nc > 2) return 0;
    y = a;
    m = b;
    d = c;
  } else {
    int ny;
    switch (opt.order) {
      case DateOrder::MDY: m = a; d = b; y = c; ny = nc; break;
      case DateOrder::YMD: y = a; m = b; d = c; ny = na; break;
      default:             d = a; m = b; y = c; ny = nc; break;
    }
    if (ny == 3 || ny > 4) return 0;
    if (opt.order == DateOrder::YMD ? (nb > 2 || nc > 2) : (na > 2 || nb > 2)) return 0;
    y = expandYear(y, ny, opt.twoDigitPivot);
  }
  if (!setDate(f, y, m, d)) return -1;
  p = q;
  return 1;
}

// date with a month name; may also read a time that sits before the year (asctime)
int parseTextDateAt(const char*& p, DateTimeFields& f, const DtOptions& opt) {
  const char* q = p;
  skipWs(q);
  size_t n = wordLen(q);
  if (n >= 3 && matchName(q, n, kDays, 7) >= 0) {  // weekday: skipped
    q += n;
    skipSeps(q);
  }
  uint32_t day = 0, year = 0, mon = 0;
  int ny = 0;
  DateTimeFields timeFields;
  bool haveTime = false;

  if (isDigit(*q)) {  // 20 Mar 2026, 20-Mar-26, 2026 Mar 20
    uint32_t a = 0, b = 0;
    const int na = readNum(q, a, 4);
    if (na < 1) return 0;
    if (na <= 2) skipOrdinal(q);
    skipSeps(q);
    const size_t mw = wordLen(q);
    const int mi = matchName(q, mw, kMonths, 12);
    if (mi < 0) return 0;
    mon = (uint32_t)mi + 1u;
    q += mw;
    skipSeps(q);
    const int nb = readNum(q, b, 4);
    if (nb < 1) return 0;
    if (na == 4) {
      if (nb > 2) return 0;
      year = a;
      ny = 4;
      day = b;
    } else {
      if (na > 2) return 0;
      day = a;
      year = b;
      ny = nb;
    }
  } else if (isAlpha(*q)) {  // Mar 20 2026, March 20th, 2026, Mar 20 23:00:00 2026
    const size_t mw = wordLen(q);
    const int mi = matchName(q, mw, kMonths, 12);
    if (mi < 0) return 0;
    mon = (uint32_t)mi + 1u;
    q += mw;
    skipSeps(q);
    const int nd = readNum(q, day, 4);
    if (nd < 1 || nd > 2) return 0;
    skipOrdinal(q);
    const char* r = q;
    skipSeps(r);
    const char* t = r;
    if (parseTimeAt(t, timeFields, false) == 1) {  // asctime: the year follows the time
      skipWs(t);
      uint32_t y = 0;
      ny = readNum(t, y, 4);
      if (ny != 2 && ny != 4) return 0;
      year = y;
      haveTime = true;
      q = t;
    } else {
      q = r;
      uint32_t y = 0;
      ny = readNum(q, y, 4);
      if (ny < 1) return 0;
      year = y;
    }
  } else {
    return 0;
  }

  if (ny == 3 || ny < 1) return 0;
  year = expandYear(year, ny, opt.twoDigitPivot);
  if (!setDate(f, year, mon, day)) return -1;
  if (haveTime) {
    f.hour = timeFields.hour;
    f.minute = timeFields.minute;
    f.second = timeFields.second;
    f.usec = timeFields.usec;
    f.hasTime = true;
  }
  p = q;
  return 1;
}

// optional zone after a time: either attached ("+03:30", "Z") or after spaces ("GMT", " +0330")
DtStatus readZone(const char*& p, DateTimeFields& f) {
  if (!f.hasTime) return DtStatus::Ok;
  const char* z = p;
  skipWs(z);
  int32_t off = 0;
  const int r = parseZoneAt(z, off);
  if (r == -1) return DtStatus::OutOfRange;
  if (r == 1) {
    f.hasOffset = true;
    f.offsetSec = off;
    p = z;
  }
  return DtStatus::Ok;
}

DtStatus finish(const char* p, const DateTimeFields& f, DateTimeFields& out) {
  skipWs(p);
  if (*p) return DtStatus::TrailingText;
  out = f;
  return DtStatus::Ok;
}

}  // namespace

// ---------------------------------------------------------------------------
DtStatus parseIso8601(const char* text, DateTimeFields& out) {
  if (!text) return DtStatus::Empty;
  const char* p = text;
  skipWs(p);
  if (!*p) return DtStatus::Empty;

  uint32_t y = 0, mo = 0, d = 0;
  if (!readFixed(p, 4, y)) return DtStatus::BadFormat;
  bool ext = false;
  if (*p == '-') {
    ext = true;
    ++p;
    if (!readFixed(p, 2, mo) || *p != '-') return DtStatus::BadFormat;
    ++p;
    if (!readFixed(p, 2, d)) return DtStatus::BadFormat;
  } else if (!readFixed(p, 2, mo) || !readFixed(p, 2, d)) {
    return DtStatus::BadFormat;
  }
  if (isDigit(*p)) return DtStatus::BadFormat;

  DateTimeFields f;
  bool dateOk = isValidDate((int32_t)y, mo, d);

  if ((*p == 'T' || *p == 't' || *p == ' ') && isDigit(p[1])) {
    ++p;
    uint32_t h = 0, mi = 0, s = 0, us = 0;
    if (!readFixed(p, 2, h)) return DtStatus::BadFormat;
    if (ext) {
      if (*p != ':') return DtStatus::BadFormat;
      ++p;
      if (!readFixed(p, 2, mi)) return DtStatus::BadFormat;
      if (*p == ':') {
        ++p;
        if (!readFixed(p, 2, s)) return DtStatus::BadFormat;
        if (*p == '.' || *p == ',') {
          ++p;
          if (!readFraction(p, us)) return DtStatus::BadFormat;
        }
      }
    } else {
      if (!readFixed(p, 2, mi)) return DtStatus::BadFormat;
      if (isDigit(*p)) {
        if (!readFixed(p, 2, s)) return DtStatus::BadFormat;
        if (*p == '.' || *p == ',') {
          ++p;
          if (!readFraction(p, us)) return DtStatus::BadFormat;
        }
      }
    }
    if (isDigit(*p)) return DtStatus::BadFormat;
    int32_t off = 0;
    const int rz = parseZoneAt(p, off);  // attached zone only: no spaces in strict ISO
    if (rz == -1) return DtStatus::OutOfRange;
    if (rz == 1) {
      f.hasOffset = true;
      f.offsetSec = off;
    }
    if (*p) return DtStatus::BadFormat;  // anything else: let the general parser look at it
    if (!dateOk || !isValidTime(h, mi, s)) return DtStatus::OutOfRange;
    f.hour = (uint8_t)h;
    f.minute = (uint8_t)mi;
    f.second = (uint8_t)s;
    f.usec = us;
    f.hasTime = true;
  } else if (*p) {
    return DtStatus::BadFormat;
  }
  if (!dateOk) return DtStatus::OutOfRange;
  f.year = (int32_t)y;
  f.month = (uint8_t)mo;
  f.day = (uint8_t)d;
  f.hasDate = true;
  out = f;
  return DtStatus::Ok;
}

DtStatus parseDateTime(const char* text, DateTimeFields& out, const DtOptions& opt) {
  if (!text) return DtStatus::Empty;
  DateTimeFields f;
  const DtStatus iso = parseIso8601(text, f);
  if (iso == DtStatus::Ok) {
    out = f;
    return DtStatus::Ok;
  }
  if (iso != DtStatus::BadFormat) return iso;  // Empty, or ISO syntax with impossible values

  f = DateTimeFields();
  const char* p = text;
  skipWs(p);

  // A time alone ("23:30", "11 pm")?
  {
    const char* q = p;
    DateTimeFields tf;
    const int rt = parseTimeAt(q, tf, false);
    if (rt == -1) return DtStatus::OutOfRange;
    if (rt == 1) {
      f = tf;
      p = q;
      const DtStatus z = readZone(p, f);
      if (z != DtStatus::Ok) return z;
      return finish(p, f, out);
    }
  }

  // A date, then an optional time and zone
  int rd = parseNumericDateAt(p, f, opt);
  if (rd == 0) rd = parseTextDateAt(p, f, opt);
  if (rd == -1) return DtStatus::OutOfRange;
  if (rd == 0) return DtStatus::BadFormat;

  if (!f.hasTime) {
    const char* q = p;
    skipWs(q);
    if ((*q == 'T' || *q == 't') && isDigit(q[1])) {
      ++q;
    } else if (*q == ',') {
      ++q;
      skipWs(q);
    }
    const int rt = parseTimeAt(q, f, false);
    if (rt == -1) return DtStatus::OutOfRange;
    if (rt == 1) p = q;
  }
  const DtStatus z = readZone(p, f);
  if (z != DtStatus::Ok) return z;
  return finish(p, f, out);
}

DtStatus parseDate(const char* text, DateTimeFields& out, const DtOptions& opt) {
  DateTimeFields f;
  const DtStatus st = parseDateTime(text, f, opt);
  if (st != DtStatus::Ok) return st;
  if (!f.hasDate) return DtStatus::BadFormat;
  if (f.hasTime || f.hasOffset) return DtStatus::TrailingText;
  out = f;
  return DtStatus::Ok;
}

DtStatus parseTime(const char* text, DateTimeFields& out) {
  if (!text) return DtStatus::Empty;
  const char* p = text;
  skipWs(p);
  if (!*p) return DtStatus::Empty;
  DateTimeFields f;
  const int rt = parseTimeAt(p, f, true);
  if (rt == -1) return DtStatus::OutOfRange;
  if (rt == 0) return DtStatus::BadFormat;
  const DtStatus z = readZone(p, f);
  if (z != DtStatus::Ok) return z;
  return finish(p, f, out);
}

DtStatus parseHttpDate(const char* text, DateTimeFields& out) {
  DateTimeFields f;
  const DtStatus st = parseDateTime(text, f, DtOptions());
  if (st != DtStatus::Ok) return st;
  if (!f.hasDate || !f.hasTime) return DtStatus::BadFormat;
  if (f.hasOffset && f.offsetSec != 0) return DtStatus::BadFormat;  // HTTP dates are GMT
  f.hasOffset = true;
  f.offsetSec = 0;
  out = f;
  return DtStatus::Ok;
}

DtStatus parseBuildTimestamp(const char* date, const char* time, DateTimeFields& out) {
  if (!date || !time) return DtStatus::Empty;
  DateTimeFields f;
  const char* p = date;
  skipWs(p);
  if (!*p) return DtStatus::Empty;
  const int rd = parseTextDateAt(p, f, DtOptions());
  if (rd == -1) return DtStatus::OutOfRange;
  if (rd == 0) return DtStatus::BadFormat;
  skipWs(p);
  if (*p) return DtStatus::TrailingText;

  const char* t = time;
  skipWs(t);
  if (!*t) return DtStatus::Empty;
  const int rt = parseTimeAt(t, f, false);
  if (rt == -1) return DtStatus::OutOfRange;
  if (rt == 0) return DtStatus::BadFormat;
  return finish(t, f, out);
}

DtStatus parseUtcOffset(const char* text, int32_t& offsetSec) {
  if (!text) return DtStatus::Empty;
  const char* p = text;
  skipWs(p);
  if (!*p) return DtStatus::Empty;
  int32_t off = 0;
  const int r = parseZoneAt(p, off);
  if (r == -1) return DtStatus::OutOfRange;
  if (r == 0) return DtStatus::BadFormat;
  skipWs(p);
  if (*p) return DtStatus::TrailingText;
  offsetSec = off;
  return DtStatus::Ok;
}

int monthFromName(const char* name) {
  if (!name) return 0;
  const size_t n = wordLen(name);
  if (name[n] != '\0') return 0;
  const int i = matchName(name, n, kMonths, 12);
  return i < 0 ? 0 : i + 1;
}

int weekdayFromName(const char* name) {
  if (!name) return -1;
  const size_t n = wordLen(name);
  if (name[n] != '\0') return -1;
  return matchName(name, n, kDays, 7);
}

}  // namespace zamankit
