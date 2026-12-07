#include "TzBuilder.h"

#include <string.h>

namespace zamankit {

TzTransition TzTransition::weekdayRule(uint8_t month, uint8_t week, uint8_t weekday, int hour,
                                       int minute, int second) {
  TzTransition t;
  t.kind = MonthWeekday;
  t.month = month;
  t.week = week;
  t.weekday = weekday;
  t.day = 0;
  t.timeSec = hour * 3600 + minute * 60 + second;
  return t;
}

TzTransition TzTransition::dateRule(uint8_t month, uint8_t day, int hour, int minute,
                                    int second) {
  TzTransition t;
  t.kind = MonthDay;
  t.month = month;
  t.week = 0;
  t.weekday = 0;
  t.day = day;
  t.timeSec = hour * 3600 + minute * 60 + second;
  return t;
}

namespace {

const int32_t kMaxOffsetSec = 24 * 3600;    // what TzRule accepts for an offset
const int32_t kMaxTimeSec = 167 * 3600 + 59 * 60 + 59;  // what TzRule accepts for a rule time
const int32_t kDefaultTimeSec = 2 * 3600;   // POSIX default, left out of the string

const uint8_t kDaysNonLeap[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};

// Bounded writer: never writes outside the buffer, remembers an overflow.
struct Writer {
  char* buf;
  size_t cap;
  size_t n;
  bool overflow;

  Writer(char* b, size_t c) : buf(b), cap(c), n(0), overflow(false) {}

  void put(char c) {
    if (n + 1 < cap) {
      buf[n++] = c;
    } else {
      overflow = true;
    }
  }
  void putUInt(uint32_t v) {
    char tmp[10];
    int len = 0;
    do {
      tmp[len++] = (char)('0' + v % 10u);
      v /= 10u;
    } while (v);
    while (len) put(tmp[--len]);
  }
  void putTwoDigits(uint32_t v) {
    put((char)('0' + (v / 10u) % 10u));
    put((char)('0' + v % 10u));
  }
  // [-]h[:mm[:ss]] as POSIX writes offsets and rule times
  void putHms(int32_t secs) {
    uint32_t a;
    if (secs < 0) {
      put('-');
      a = (uint32_t)(-(int64_t)secs);
    } else {
      a = (uint32_t)secs;
    }
    const uint32_t h = a / 3600u, m = (a / 60u) % 60u, s = a % 60u;
    putUInt(h);
    if (m || s) {
      put(':');
      putTwoDigits(m);
      if (s) {
        put(':');
        putTwoDigits(s);
      }
    }
  }
  void finish() {
    if (cap == 0) return;
    buf[overflow ? 0 : n] = '\0';
  }
};

bool isLetter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
bool isNameChar(char c) { return isLetter(c) || (c >= '0' && c <= '9') || c == '+' || c == '-'; }

// Writes a zone name. A user name is validated; without one a name such as
// <+0330> is made from the offset (east positive), as the tz database does.
bool putName(Writer& w, const char* user, int32_t eastSec) {
  if (user) {
    const size_t len = strlen(user);
    if (len == 0 || len > (size_t)TZ_NAME_MAX - 1) return false;
    bool letters = true;
    for (size_t i = 0; i < len; ++i) {
      if (!isNameChar(user[i])) return false;
      if (!isLetter(user[i])) letters = false;
    }
    if (letters && len >= 3) {
      for (size_t i = 0; i < len; ++i) w.put(user[i]);
    } else {
      w.put('<');
      for (size_t i = 0; i < len; ++i) w.put(user[i]);
      w.put('>');
    }
    return true;
  }
  w.put('<');
  w.put(eastSec < 0 ? '-' : '+');
  const uint32_t a = (uint32_t)(eastSec < 0 ? -(int64_t)eastSec : (int64_t)eastSec);
  w.putTwoDigits(a / 3600u);
  const uint32_t m = (a / 60u) % 60u, s = a % 60u;
  if (m || s) w.putTwoDigits(m);
  if (s) w.putTwoDigits(s);
  w.put('>');
  return true;
}

// Fills the TzRule::Rule the parser should find for this transition.
bool toRule(const TzTransition& t, TzRule::Rule& r) {
  memset(&r, 0, sizeof(r));
  if (t.timeSec < -kMaxTimeSec || t.timeSec > kMaxTimeSec) return false;
  if (t.month < 1 || t.month > 12) return false;
  r.timeSec = t.timeSec;
  if (t.kind == TzTransition::MonthWeekday) {
    if (t.week < 1 || t.week > 5 || t.weekday > 6) return false;
    r.type = TzRule::Rule::M;
    r.month = t.month;
    r.week = t.week;
    r.wday = t.weekday;
    return true;
  }
  if (t.kind == TzTransition::MonthDay) {
    if (t.day < 1 || t.day > kDaysNonLeap[t.month - 1]) return false;  // February 29: no
    uint16_t doy = t.day;
    for (uint8_t m = 1; m < t.month; ++m) doy = (uint16_t)(doy + kDaysNonLeap[m - 1]);
    r.type = TzRule::Rule::J;
    r.day = doy;
    return true;
  }
  return false;
}

void putRule(Writer& w, const TzRule::Rule& r) {
  if (r.type == TzRule::Rule::M) {
    w.put('M');
    w.putUInt(r.month);
    w.put('.');
    w.putUInt(r.week);
    w.put('.');
    w.putUInt(r.wday);
  } else {
    w.put('J');
    w.putUInt(r.day);
  }
  if (r.timeSec != kDefaultTimeSec) {
    w.put('/');
    w.putHms(r.timeSec);
  }
}

bool sameRule(const TzRule::Rule& a, const TzRule::Rule& b) {
  return a.type == b.type && a.timeSec == b.timeSec &&
         (a.type == TzRule::Rule::M ? (a.month == b.month && a.week == b.week && a.wday == b.wday)
                                    : a.day == b.day);
}

}  // namespace

TzBuildStatus buildPosixTz(char* out, size_t outSize, int32_t utcOffsetSec,
                           const TzTransition* dstStart, const TzTransition* dstEnd,
                           int32_t dstSaveSec, const char* stdName, const char* dstName) {
  if (!out || outSize == 0) return TzBuildStatus::BufferTooSmall;
  out[0] = '\0';

  if ((dstStart == nullptr) != (dstEnd == nullptr)) return TzBuildStatus::BadTransition;
  const bool hasDst = dstStart != nullptr;
  if (utcOffsetSec < -kMaxOffsetSec || utcOffsetSec > kMaxOffsetSec) return TzBuildStatus::BadOffset;

  TzRule::Rule startRule, endRule;
  int32_t dstEastSec = 0;
  if (hasDst) {
    if (dstSaveSec == 0) return TzBuildStatus::BadOffset;
    dstEastSec = utcOffsetSec + dstSaveSec;
    if (dstEastSec < -kMaxOffsetSec || dstEastSec > kMaxOffsetSec) return TzBuildStatus::BadOffset;
    if (!toRule(*dstStart, startRule) || !toRule(*dstEnd, endRule)) {
      return TzBuildStatus::BadTransition;
    }
  }

  Writer w(out, outSize);
  if (!putName(w, stdName, utcOffsetSec)) {
    out[0] = '\0';
    return TzBuildStatus::BadName;
  }
  w.putHms(-utcOffsetSec);  // POSIX counts offsets west of Greenwich
  if (hasDst) {
    if (!putName(w, dstName, dstEastSec)) {
      out[0] = '\0';
      return TzBuildStatus::BadName;
    }
    if (dstSaveSec != 3600) w.putHms(-dstEastSec);  // one hour more is the POSIX default
    w.put(',');
    putRule(w, startRule);
    w.put(',');
    putRule(w, endRule);
  }
  w.finish();
  if (w.overflow) return TzBuildStatus::BufferTooSmall;

  // Parse it back with the engine that will use it and compare with the request.
  TzRule probe;
  if (!probe.parse(out)) {
    out[0] = '\0';
    return TzBuildStatus::Mismatch;
  }
  bool same = probe.stdOffset == utcOffsetSec && probe.hasDst == hasDst;
  if (same && hasDst) {
    same = probe.dstOffset == dstEastSec && sameRule(probe.start, startRule) &&
           sameRule(probe.end, endRule);
  }
  if (!same) {
    out[0] = '\0';
    return TzBuildStatus::Mismatch;
  }
  return TzBuildStatus::Ok;
}

TzBuildStatus buildTzRule(TzRule& out, int32_t utcOffsetSec, const TzTransition* dstStart,
                          const TzTransition* dstEnd, int32_t dstSaveSec, const char* stdName,
                          const char* dstName) {
  char buf[TZ_POSIX_MAX];
  const TzBuildStatus st =
      buildPosixTz(buf, sizeof buf, utcOffsetSec, dstStart, dstEnd, dstSaveSec, stdName, dstName);
  if (st != TzBuildStatus::Ok) return st;
  return out.parse(buf) ? TzBuildStatus::Ok : TzBuildStatus::Mismatch;
}

}  // namespace zamankit
