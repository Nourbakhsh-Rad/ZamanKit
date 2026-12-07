#include "TzInfo.h"

#include "DateInfo.h"

namespace zamankit {

namespace {

// Bounded writer; always leaves room for the terminating NUL.
struct Out {
  char* buf;
  size_t cap;
  size_t len;
  bool ok;

  void put(char c) {
    if (len + 1 < cap) {
      buf[len] = c;
    } else {
      ok = false;
    }
    ++len;
  }
  void str(const char* s) {
    while (*s) put(*s++);
  }
  void num(uint32_t v, uint8_t minDigits = 1) {
    char tmp[10];
    uint8_t n = 0;
    do {
      tmp[n++] = (char)('0' + v % 10);
      v /= 10;
    } while (v != 0);
    while (n < minDigits) {
      put('0');
      --minDigits;
    }
    while (n > 0) put(tmp[--n]);
  }
  // HH:MM, or HH:MM:SS when there are seconds; the sign only if negative
  void clock(int32_t sec) {
    if (sec < 0) put('-');
    const uint32_t a = (uint32_t)(sec < 0 ? -(int64_t)sec : (int64_t)sec);
    num(a / 3600, 2);
    put(':');
    num((a % 3600) / 60, 2);
    if (a % 60 != 0) {
      put(':');
      num(a % 60, 2);
    }
  }
  size_t finish() {
    if (cap == 0) return 0;
    if (!ok) {
      buf[0] = '\0';
      return 0;
    }
    buf[len] = '\0';
    return len;
  }
};

void copyName(char* dst, const char* src) {
  size_t i = 0;
  for (; i + 1 < TZ_NAME_MAX && src[i] != '\0'; ++i) dst[i] = src[i];
  dst[i] = '\0';
}

void fillChange(TzChange& c, const TzRule& tz, int64_t utcSec, bool toDst) {
  c.valid = true;
  c.toDst = toDst;
  c.shiftSec = toDst ? tz.dstOffset - tz.stdOffset : tz.stdOffset - tz.dstOffset;
  c.utcSec = utcSec;
  c.local = toLocal(utcSec, tz);
  describeRule(toDst ? tz.start : tz.end, c.rule, sizeof c.rule);
}

}  // namespace

TzChange::TzChange() : valid(false), toDst(false), shiftSec(0), utcSec(0), local() { rule[0] = '\0'; }

TzInfo::TzInfo()
    : valid(false),
      stdOffsetSec(0),
      hasDst(false),
      dstOffsetSec(0),
      dstSaveSec(0),
      now(),
      year(0),
      start(),
      end(),
      next() {
  stdName[0] = '\0';
  stdOffsetText[0] = '\0';
  dstName[0] = '\0';
  dstOffsetText[0] = '\0';
}

size_t formatUtcOffset(int32_t offsetSec, char* out, size_t outSize) {
  if (out == nullptr || outSize == 0) return 0;
  Out o = {out, outSize, 0, true};
  o.put(offsetSec < 0 ? '-' : '+');
  o.clock(offsetSec < 0 ? -offsetSec : offsetSec);
  return o.finish();
}

size_t describeRule(const TzRule::Rule& rule, char* out, size_t outSize) {
  if (out == nullptr || outSize == 0) return 0;
  Out o = {out, outSize, 0, true};

  if (rule.type == TzRule::Rule::M) {
    static const char* const ordinal[5] = {"first", "second", "third", "fourth", "last"};
    o.str(ordinal[(rule.week >= 1 && rule.week <= 5) ? rule.week - 1 : 4]);
    o.put(' ');
    o.str(weekdayName(rule.wday));
    o.str(" of ");
    o.str(monthName(rule.month));
  } else if (rule.type == TzRule::Rule::J) {
    o.str("day ");
    o.num(rule.day);
    o.str(" of the year, 29 February not counted,");
  } else {
    o.str("day ");
    o.num(rule.day);
    o.str(" of the year (0 = 1 January, 29 February counted),");
  }
  o.str(" at ");
  o.clock(rule.timeSec);
  return o.finish();
}

void describeTz(const TzRule& tz, int64_t utcNow, TzInfo& out) {
  out = TzInfo();
  out.valid = true;

  copyName(out.stdName, tz.stdName);
  out.stdOffsetSec = tz.stdOffset;
  formatUtcOffset(tz.stdOffset, out.stdOffsetText, sizeof out.stdOffsetText);

  out.now = toLocal(utcNow, tz);
  out.year = out.now.year;
  out.hasDst = tz.hasDst;
  if (!tz.hasDst) return;

  copyName(out.dstName, tz.dstName);
  out.dstOffsetSec = tz.dstOffset;
  out.dstSaveSec = tz.dstOffset - tz.stdOffset;
  formatUtcOffset(tz.dstOffset, out.dstOffsetText, sizeof out.dstOffsetText);

  int64_t s, e;
  if (tz.transitions(out.year, s, e)) {
    fillChange(out.start, tz, s, true);
    fillChange(out.end, tz, e, false);
  }

  // The first change after utcNow: the four changes of this year and the next one, earliest first.
  bool found = false;
  int64_t bestUtc = 0;
  bool bestToDst = false;
  for (int32_t y = out.year; y <= out.year + 1; ++y) {
    if (!tz.transitions(y, s, e)) continue;
    if (s > utcNow && (!found || s < bestUtc)) {
      found = true;
      bestUtc = s;
      bestToDst = true;
    }
    if (e > utcNow && (!found || e < bestUtc)) {
      found = true;
      bestUtc = e;
      bestToDst = false;
    }
  }
  if (found) fillChange(out.next, tz, bestUtc, bestToDst);
}

bool describeTz(const char* posixTz, int64_t utcNow, TzInfo& out) {
  TzRule tz;
  if (posixTz == nullptr || !tz.parse(posixTz)) {
    out = TzInfo();
    return false;
  }
  describeTz(tz, utcNow, out);
  return true;
}

}  // namespace zamankit
