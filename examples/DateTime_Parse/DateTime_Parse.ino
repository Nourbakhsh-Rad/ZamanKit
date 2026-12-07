/*
  DateTime_Parse
  --------------
  Type a date and time in almost any common format on the serial monitor
  (115200 baud). The sketch shows what was read and the Unix time.

  Examples to try:
    2026-03-20T23:00:00+03:30      20/03/2026 11:30 PM       Mar 20, 2026
    Fri, 20 Mar 2026 23:00:00 GMT  20-Mar-26                 11:30 pm
    @1774051200                    (Unix seconds)            @1774051200123  (milliseconds)

  Commands:
    order dmy | mdy | ymd    order of numbers in 03/04/2026 (default dmy)
    zone +03:30              offset used when the text has no zone (default +00:00)
    dst <start> ; <end>      builds a POSIX TZ string for a UTC offset from two dates
                             in the form "20 March 23:00 ; 18 Dec 22:00" (the year is ignored)

  Jalali dates: read them with parseYmd() and convert with jalaliToGregorian()
  (ZamanCalendar.h) first; the parser here checks dates against the Gregorian calendar.
*/
#include <Arduino.h>
#include <stdlib.h>
#include <string.h>

#include <DateInfo.h>
#include <DateTimeCodec.h>
#include <DateTimeParse.h>
#include <TzBuilder.h>

using namespace zamankit;

static DtOptions g_opt;
static int32_t g_defaultOffset = 0;

static const char* statusText(DtStatus s) {
  switch (s) {
    case DtStatus::Ok:           return "ok";
    case DtStatus::Empty:        return "empty";
    case DtStatus::BadFormat:    return "format not recognised";
    case DtStatus::OutOfRange:   return "impossible value";
    default:                     return "extra text after the value";
  }
}

static void show(const DateTimeFields& f) {
  if (f.hasDate) {
    Serial.printf("  date  %04d-%02u-%02u  (%s, day %u of the year)\n", (int)f.year, f.month, f.day,
                  weekdayName(weekdayOf(f.year, f.month, f.day)), dayOfYear(f.year, f.month, f.day));
  }
  if (f.hasTime) {
    Serial.printf("  time  %02u:%02u:%02u.%06lu\n", f.hour, f.minute, f.second, (unsigned long)f.usec);
  }
  if (f.hasOffset) Serial.printf("  zone  %+ld s from UTC\n", (long)f.offsetSec);
  int64_t unixSec = 0;
  if (toUnixSec(f, g_defaultOffset, unixSec)) {
    Serial.printf("  Unix  %lld s%s\n", (long long)unixSec,
                  f.hasOffset ? "" : " (zone taken from the 'zone' setting)");
  }
}

// "20 March 23:00" without a year: the year is only needed to parse the text, so use one.
static bool parseTransition(const char* text, TzTransition& t) {
  while (*text == ' ') ++text;
  // Split the time off the end: "<date words> <hh:mm>"
  const char* colon = strrchr(text, ':');
  if (!colon) return false;
  const char* timeStart = colon;
  while (timeStart > text && timeStart[-1] != ' ') --timeStart;
  char datePart[32];
  const size_t n = (size_t)(timeStart - text);
  if (n == 0 || n >= sizeof datePart - 6) return false;
  memcpy(datePart, text, n);
  datePart[n] = '\0';
  strcat(datePart, " 2001");  // any non-leap year: the rule repeats every year
  DateTimeFields d, tm;
  if (parseDate(datePart, d, g_opt) != DtStatus::Ok) return false;
  if (parseTime(timeStart, tm) != DtStatus::Ok) return false;
  t = TzTransition::dateRule(d.month, d.day, tm.hour, tm.minute, tm.second);
  return true;
}

static void handle(char* line) {
  if (strncmp(line, "order ", 6) == 0) {
    const char* v = line + 6;
    if (!strcasecmp(v, "dmy")) g_opt.order = DateOrder::DMY;
    else if (!strcasecmp(v, "mdy")) g_opt.order = DateOrder::MDY;
    else if (!strcasecmp(v, "ymd")) g_opt.order = DateOrder::YMD;
    else Serial.println("order: dmy, mdy or ymd");
    return;
  }
  if (strncmp(line, "zone ", 5) == 0) {
    int32_t off = 0;
    const DtStatus st = parseUtcOffset(line + 5, off);
    if (st == DtStatus::Ok) g_defaultOffset = off;
    Serial.printf("  zone: %s (now %+ld s)\n", statusText(st), (long)g_defaultOffset);
    return;
  }
  if (strncmp(line, "dst ", 4) == 0) {
    char* semi = strchr(line + 4, ';');
    if (!semi) {
      Serial.println("  use: dst <start> ; <end>");
      return;
    }
    *semi = '\0';
    TzTransition s, e;
    if (!parseTransition(line + 4, s) || !parseTransition(semi + 1, e)) {
      Serial.println("  could not read the two dates (example: 20 March 23:00 ; 18 Dec 22:00)");
      return;
    }
    char tz[TZ_POSIX_MAX];
    const TzBuildStatus st = buildPosixTz(tz, sizeof tz, g_defaultOffset, &s, &e);
    Serial.printf("  POSIX TZ (offset %+ld s): %s (status %u)\n", (long)g_defaultOffset, tz, (unsigned)st);
    return;
  }
  if (line[0] == '@') {  // a Unix time, unit guessed from its size
    const int64_t v = strtoll(line + 1, nullptr, 10);
    const UnixUnit u = guessUnixUnit(v);
    Serial.printf("  read as %s\n", u == UnixUnit::Seconds ? "seconds" : (u == UnixUnit::Millis ? "milliseconds" : "microseconds"));
    show(fromUnix(v, u));
    return;
  }
  DateTimeFields f;
  const DtStatus st = parseDateTime(line, f, g_opt);
  Serial.printf("  %s\n", statusText(st));
  if (st == DtStatus::Ok) show(f);
}

void setup() {
  Serial.begin(115200);
  delay(500);
  DateTimeFields b;
  if (parseBuildTimestamp(__DATE__, __TIME__, b) == DtStatus::Ok) {
    Serial.printf("Built on %04d-%02u-%02u %02u:%02u:%02u (compiler clock)\n", (int)b.year, b.month,
                  b.day, b.hour, b.minute, b.second);
  }
  Serial.println("Type a date and time, or: order dmy|mdy|ymd, zone +03:30, dst <start> ; <end>, @<unix>");
}

void loop() {
  static char line[96];
  static size_t n = 0;
  while (Serial.available()) {
    const char c = (char)Serial.read();
    if (c == '\n' || c == '\r') {
      if (n) {
        line[n] = '\0';
        handle(line);
        n = 0;
      }
    } else if (n < sizeof line - 1) {
      line[n++] = c;
    }
  }
}
