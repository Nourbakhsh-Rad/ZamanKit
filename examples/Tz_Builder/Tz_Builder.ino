/*
  Tz_Builder
  ----------
  Builds POSIX TZ strings from user-level settings, the way a settings screen
  or a web form would give them, and uses the result with TzRule.

  Two ways to give a DST change (they can be mixed):
    1. weekday rule: "the 1st Sunday of March at 23:30"
                     week 1..5 (5 = the last one), weekday 0 = Sunday .. 6 = Saturday
    2. date rule:    "20 March at 23:00", the same date every year
                     (February 29 cannot be expressed)

  The offset is in seconds EAST of UTC (Tehran = +3:30 = 12600). The start time
  is the local standard time just before DST begins; the end time is the local
  DST time just before DST ends.

  Serial monitor at 115200 baud. Nothing here touches the clock.
*/
#include <Arduino.h>

#include <TzBuilder.h>
#include <TzRule.h>

using namespace zamankit;

static void show(const char* title, int32_t eastSec, const TzTransition* start,
                 const TzTransition* end, int32_t saveSec = 3600) {
  char tz[TZ_POSIX_MAX];
  const TzBuildStatus st = buildPosixTz(tz, sizeof tz, eastSec, start, end, saveSec);
  Serial.printf("%s\n  status %u  ->  \"%s\"\n", title, (unsigned)st, tz);
  if (st != TzBuildStatus::Ok) return;

  // Use the result: local time at a few UTC instants of 2026.
  const TzRule rule = TzRule::fromString(tz);
  const int64_t instants[3] = {unixFromCivil(2026, 1, 15, 12, 0, 0),
                               unixFromCivil(2026, 7, 15, 12, 0, 0),
                               unixFromCivil(2026, 12, 18, 18, 0, 0)};
  for (int i = 0; i < 3; ++i) {
    const LocalTime l = toLocal(instants[i], rule);
    Serial.printf("  UTC %lld -> %04d-%02u-%02u %02u:%02u %s (UTC%+ld s)\n", (long long)instants[i],
                  (int)l.year, l.month, l.day, l.hour, l.minute, l.isDst ? "DST" : "std",
                  (long)l.utcOffsetSec);
  }
}

void setup() {
  Serial.begin(115200);
  delay(500);

  // Method 1: weekday rules.
  // Start: 1st Sunday of March at 23:30. End: 3rd Tuesday of October at 00:00.
  const TzTransition s1 = TzTransition::weekdayRule(3, 1, TzWeekday::Sunday, 23, 30);
  const TzTransition e1 = TzTransition::weekdayRule(10, 3, TzWeekday::Tuesday, 0, 0);
  show("Method 1: weekday rules, UTC+3:30", 12600, &s1, &e1);

  // Method 2: dates. Start: 20 March at 23:00. End: 18 December at 22:00.
  const TzTransition s2 = TzTransition::dateRule(3, 20, 23);
  const TzTransition e2 = TzTransition::dateRule(12, 18, 22);
  show("Method 2: dates, UTC+3:30", 12600, &s2, &e2);

  // No DST at all.
  show("No DST, UTC+3:30", 12600, nullptr, nullptr);

  // A known zone: Central Europe, last Sunday of March / October, 02:00 / 03:00
  const TzTransition s3 = TzTransition::weekdayRule(3, 5, TzWeekday::Sunday, 2);
  const TzTransition e3 = TzTransition::weekdayRule(10, 5, TzWeekday::Sunday, 3);
  char tz[TZ_POSIX_MAX];
  buildPosixTz(tz, sizeof tz, 3600, &s3, &e3, 3600, "CET", "CEST");
  Serial.printf("Central Europe with names -> \"%s\"\n", tz);
}

void loop() {}
