#include "DateTimeCodec.h"

#include "DateInfo.h"

namespace zamankit {

namespace {

inline bool isDigit(char c) { return c >= '0' && c <= '9'; }

int64_t floorDiv(int64_t a, int64_t b) {
  int64_t q = a / b;
  if ((a % b != 0) && ((a < 0) != (b < 0))) --q;
  return q;
}

bool twoDigits(const char* p, uint32_t& v) {
  if (!isDigit(p[0]) || !isDigit(p[1])) return false;
  v = (uint32_t)((p[0] - '0') * 10 + (p[1] - '0'));
  return true;
}

}  // namespace

// ---- Unix time --------------------------------------------------------------
UnixUnit guessUnixUnit(int64_t value) {
  const int64_t a = value < 0 ? -value : value;
  if (a < 100000000000LL) return UnixUnit::Seconds;
  if (a < 100000000000000LL) return UnixUnit::Millis;
  return UnixUnit::Micros;
}

DateTimeFields fromUnix(int64_t value, UnixUnit unit) {
  switch (unit) {
    case UnixUnit::Millis: {
      const int64_t sec = floorDiv(value, 1000);
      return fromUnixSec(sec, (uint32_t)((value - sec * 1000) * 1000));
    }
    case UnixUnit::Micros: {
      const int64_t sec = floorDiv(value, 1000000);
      return fromUnixSec(sec, (uint32_t)(value - sec * 1000000));
    }
    default:
      return fromUnixSec(value, 0);
  }
}

bool toUnix(const DateTimeFields& f, UnixUnit unit, int32_t defaultOffsetSec, int64_t& out) {
  int64_t us = 0;
  if (!toUnixUs(f, defaultOffsetSec, us)) return false;
  switch (unit) {
    case UnixUnit::Millis: out = floorDiv(us, 1000); break;
    case UnixUnit::Micros: out = us; break;
    default:               out = floorDiv(us, 1000000); break;
  }
  return true;
}

// ---- RTC registers -------------------------------------------------------------
DtStatus fromRtcRegisters(const uint8_t r[7], DateTimeFields& out) {
  const uint8_t secReg = (uint8_t)(r[0] & 0x7F);  // bit 7 is a halt flag on some chips
  const uint8_t minReg = (uint8_t)(r[1] & 0x7F);
  const bool mode12 = (r[2] & 0x40) != 0;
  const uint8_t hourReg = mode12 ? (uint8_t)(r[2] & 0x1F) : (uint8_t)(r[2] & 0x3F);
  const uint8_t dateReg = (uint8_t)(r[4] & 0x3F);
  const uint8_t monReg = (uint8_t)(r[5] & 0x1F);
  const bool century = (r[5] & 0x80) != 0;
  const uint8_t yearReg = r[6];
  if (!isValidBcd(secReg) || !isValidBcd(minReg) || !isValidBcd(hourReg) || !isValidBcd(dateReg) ||
      !isValidBcd(monReg) || !isValidBcd(yearReg)) {
    return DtStatus::BadFormat;
  }
  unsigned hour = bcdToBin(hourReg);
  if (mode12) {
    const bool pm = (r[2] & 0x20) != 0;
    hour = bcdToBin((uint8_t)(r[2] & 0x1F));
    if (hour < 1 || hour > 12) return DtStatus::OutOfRange;
    hour = hour % 12u + (pm ? 12u : 0u);
  }
  const unsigned minute = bcdToBin(minReg), second = bcdToBin(secReg);
  const int32_t year = 2000 + bcdToBin(yearReg) + (century ? 100 : 0);
  const unsigned month = bcdToBin(monReg), day = bcdToBin(dateReg);
  if (!isValidTime(hour, minute, second) || !isValidDate(year, month, day)) {
    return DtStatus::OutOfRange;
  }
  DateTimeFields f;
  f.year = year;
  f.month = (uint8_t)month;
  f.day = (uint8_t)day;
  f.hour = (uint8_t)hour;
  f.minute = (uint8_t)minute;
  f.second = (uint8_t)second;
  f.hasDate = f.hasTime = true;
  out = f;
  return DtStatus::Ok;
}

bool toRtcRegisters(const DateTimeFields& f, uint8_t r[7]) {
  if (!f.hasDate || !f.hasTime || !isValid(f)) return false;
  if (f.year < 2000 || f.year > 2199) return false;
  const int32_t yy = f.year - 2000;
  r[0] = binToBcd(f.second);
  r[1] = binToBcd(f.minute);
  r[2] = binToBcd(f.hour);  // 24-hour mode
  r[3] = (uint8_t)(weekdayOf(f.year, f.month, f.day) + 1u);
  r[4] = binToBcd(f.day);
  r[5] = (uint8_t)(binToBcd(f.month) | (yy >= 100 ? 0x80 : 0x00));
  r[6] = binToBcd((uint8_t)(yy % 100));
  return true;
}

// ---- NMEA --------------------------------------------------------------------------
DtStatus parseNmeaTime(const char* s, DateTimeFields& out) {
  if (!s || !*s) return DtStatus::Empty;
  uint32_t h = 0, m = 0, sec = 0;
  if (!twoDigits(s, h) || !twoDigits(s + 2, m) || !twoDigits(s + 4, sec)) return DtStatus::BadFormat;
  const char* p = s + 6;
  uint32_t us = 0;
  if (*p == '.') {
    ++p;
    if (!isDigit(*p)) return DtStatus::BadFormat;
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
  }
  if (*p) return DtStatus::TrailingText;
  if (!isValidTime(h, m, sec)) return DtStatus::OutOfRange;
  DateTimeFields f;
  f.hour = (uint8_t)h;
  f.minute = (uint8_t)m;
  f.second = (uint8_t)sec;
  f.usec = us;
  f.hasTime = true;
  f.hasOffset = true;  // NMEA time is UTC
  out = f;
  return DtStatus::Ok;
}

DtStatus parseNmeaDate(const char* s, DateTimeFields& out, uint8_t pivot) {
  if (!s || !*s) return DtStatus::Empty;
  uint32_t d = 0, m = 0, yy = 0;
  if (!twoDigits(s, d) || !twoDigits(s + 2, m) || !twoDigits(s + 4, yy)) return DtStatus::BadFormat;
  if (s[6]) return DtStatus::TrailingText;
  const int32_t year = (int32_t)((yy >= pivot) ? 1900u + yy : 2000u + yy);
  if (!isValidDate(year, m, d)) return DtStatus::OutOfRange;
  DateTimeFields f;
  f.year = year;
  f.month = (uint8_t)m;
  f.day = (uint8_t)d;
  f.hasDate = true;
  f.hasOffset = true;  // UTC
  out = f;
  return DtStatus::Ok;
}

DtStatus parseNmeaDateTime(const char* timeField, const char* dateField, DateTimeFields& out,
                           uint8_t pivot) {
  DateTimeFields t, d;
  DtStatus st = parseNmeaTime(timeField, t);
  if (st != DtStatus::Ok) return st;
  st = parseNmeaDate(dateField, d, pivot);
  if (st != DtStatus::Ok) return st;
  d.hour = t.hour;
  d.minute = t.minute;
  d.second = t.second;
  d.usec = t.usec;
  d.hasTime = true;
  out = d;
  return DtStatus::Ok;
}

// ---- NTP ------------------------------------------------------------------------------
int64_t ntpToUnixSec(uint32_t ntpSeconds, int64_t referenceUnixSec) {
  const int64_t ref = referenceUnixSec + NTP_UNIX_OFFSET;  // reference in NTP seconds
  const int64_t era = floorDiv(ref - (int64_t)ntpSeconds + 2147483648LL, 4294967296LL);
  return (int64_t)ntpSeconds + era * 4294967296LL - NTP_UNIX_OFFSET;
}

uint32_t ntpFractionToUsec(uint32_t fraction) {
  return (uint32_t)(((uint64_t)fraction * 1000000ULL + 2147483648ULL) >> 32);  // rounded
}

uint32_t usecToNtpFraction(uint32_t usec) {
  return (uint32_t)((((uint64_t)usec << 32) + 500000ULL) / 1000000ULL);
}

void unixToNtp(int64_t unixSec, uint32_t usec, uint32_t& ntpSeconds, uint32_t& ntpFraction) {
  ntpSeconds = (uint32_t)((uint64_t)(unixSec + NTP_UNIX_OFFSET) & 0xFFFFFFFFULL);
  ntpFraction = usecToNtpFraction(usec);
}

// ---- FAT ---------------------------------------------------------------------------------
DtStatus fromDosDateTime(uint16_t dosDate, uint16_t dosTime, DateTimeFields& out) {
  const int32_t year = 1980 + (dosDate >> 9);
  const unsigned month = (dosDate >> 5) & 0x0F, day = dosDate & 0x1F;
  const unsigned hour = dosTime >> 11, minute = (dosTime >> 5) & 0x3F, second = (dosTime & 0x1F) * 2u;
  if (!isValidDate(year, month, day) || !isValidTime(hour, minute, second)) return DtStatus::OutOfRange;
  DateTimeFields f;
  f.year = year;
  f.month = (uint8_t)month;
  f.day = (uint8_t)day;
  f.hour = (uint8_t)hour;
  f.minute = (uint8_t)minute;
  f.second = (uint8_t)second;
  f.hasDate = f.hasTime = true;
  out = f;
  return DtStatus::Ok;
}

bool toDosDateTime(const DateTimeFields& f, uint16_t& dosDate, uint16_t& dosTime) {
  if (!f.hasDate || !f.hasTime || !isValid(f)) return false;
  if (f.year < 1980 || f.year > 2107) return false;
  const unsigned sec = f.second > 59 ? 58u : f.second;  // leap second: clamp
  dosDate = (uint16_t)(((f.year - 1980) << 9) | (f.month << 5) | f.day);
  dosTime = (uint16_t)((f.hour << 11) | (f.minute << 5) | (sec / 2u));
  return true;
}

}  // namespace zamankit
