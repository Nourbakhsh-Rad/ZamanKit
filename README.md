# ZamanKit

[![CI](https://github.com/Nourbakhsh-Rad/ZamanKit/actions/workflows/ci.yml/badge.svg)](https://github.com/Nourbakhsh-Rad/ZamanKit/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)

Stateless date, time and time zone helpers for Arduino (ESP32, ESP8266, AVR) and plain C++11, with **Jalali (Persian) and
Gregorian calendars** and a **POSIX TZ / DST engine**.

*Zaman* means "time" in Persian. Nothing in ZamanKit touches a clock or keeps state: no heap, no floating point, no global
variables, no `Arduino.h`, no libc date functions. Every call is a pure function of its arguments, so any number of
displays or tasks can use it at the same time, each with its own time zone.

> **Status: 1.0.0, host-tested only.** The code is covered by host unit tests and by reference checks against independent
> implementations (see [Testing](#testing)). It has **not yet been run on real boards**, and the AVR build is untested; CI
> compiles the examples for Uno, ESP32 and ESP8266, but it has not been run yet.

## Features

- **Jalali and Gregorian calendars**: leap years, month lengths, day of year, validation, day stepping and conversion in both
  directions, Unix time, Julian day, Persian weekday numbering and month and weekday names. The Jalali side uses the
  33-year arithmetic cycle and matches an independent implementation of the official calendar for every day of 1300-1499.
- **Time zones from POSIX TZ strings**: `Mm.w.d`, `Jn` and `n` rules, quoted names such as `<+0330>`, rule times beyond 24 h,
  negative DST, both hemispheres. UTC to local and local to UTC, with a status for repeated and skipped local times.
- **A readable summary of a zone** (`TzInfo.h`): give a POSIX string, get names, offsets, the DST rules in words, the DST start and end of the year and the next change.
- **A TZ string builder** for settings screens: a POSIX string from "the 1st Sunday of March at 23:30" or "20 March at 23:00".
- **Parsers**: ISO 8601 (extended and basic), numeric dates, named months, HTTP dates, times, zone offsets, build stamps.
- **Codecs**: Unix seconds / milliseconds / microseconds, DS3231 and DS1307 registers (BCD), NMEA time and date, NTP
  timestamps with era handling (the 2036 rollover), FAT/DOS date and time.
- **Calendar facts**: weekday, day of year, ISO week, Julian day number, names, the n-th weekday of a month.

## Installation

- **Arduino IDE**: Sketch > Include Library > Add .ZIP Library, or copy the folder to your `libraries` directory.
- **PlatformIO**: `lib_deps = https://github.com/Nourbakhsh-Rad/ZamanKit.git`
- **Plain C++**: add `src/*.cpp` to your build and `src` to the include path (C++11).

## Quick start

```cpp
#include <ZamanKit.h>
using namespace zamankit;

// Jalali <-> Gregorian
CalDate j = gregorianToJalali({2026, 12, 5});            // 1405/09/14
CalDate g = jalaliToGregorian({1403, 12, 30});           // 2025/03/20 (a Jalali leap day)

// One UTC time, several zones. The Jalali date of a local time:
TzRule tehran = TzRule::fromString("<+0330>-3:30");
TzRule berlin = TzRule::fromString("CET-1CEST,M3.5.0,M10.5.0/3");
int64_t utc = 1796428800;                                // from NTP, a GPS or an RTC (see ClockCore)
LocalTime l = toLocal(utc, tehran);                      // fields, abbreviation, DST flag, weekday
CalDate jalali = gregorianToJalali(toCalDate(l));        // 1405/09/14
ToUtcResult r = toUtc(l, berlin);                        // local -> UTC; r.status: Ok, Ambiguous, Nonexistent

// Text in almost any common format
DateTimeFields f;
if (parseDateTime("20/03/2026 11:30 PM +03:30", f) == DtStatus::Ok) {   // day first by default
  int64_t unixSec;
  toUnixSec(f, /*zone if the text has none:*/ 0, unixSec);              // 2026-03-20 20:00:00 UTC
}
```

## What is where

| Header | Contents |
|---|---|
| `ZamanCalendar.h` | `Calendar`, `CalDate`, `CalTime`; `isLeapYear`, `daysInMonth`, `dayOfYear`, `isValidDate`, `nextDay`, `toDays` / `fromDays` (the pivot), `convert`, `jalaliToGregorian`, `gregorianToJalali`, `dayOfWeek`, `toJalaliWeekday`, `julianDayNumber`, `modifiedJulianDay`, `toUnix` / `fromUnix`, `parseYmd`, `formatYmd`, `formatHms`, `jalaliMonthName`, `jalaliWeekdayName`, 12/24 h and second stepping |
| `TzRule.h` | `TzRule` (`parse`, `fromString`, `utcOffsetAt`, `transitions`), `toLocal`, `toUtc`, `LocalTime`; the civil calendar helpers `daysFromCivil`, `civilFromDays`, `unixFromCivil` |
| `TzBuilder.h` | `buildPosixTz`, `buildTzRule`, `TzTransition` |
| `TzInfo.h` | `describeTz` (string or `TzRule` to `TzInfo`), `TzChange`, `describeRule`, `formatUtcOffset` |
| `DateTimeParse.h` | `parseDateTime`, `parseDate`, `parseTime`, `parseIso8601`, `parseHttpDate`, `parseBuildTimestamp`, `parseUtcOffset`, `monthFromName`, `weekdayFromName` |
| `DateTimeCodec.h` | Unix units (`fromUnix`, `toUnix`, `guessUnixUnit`), RTC registers and BCD, NMEA, NTP (`ntpToUnixSec`, `unixToNtp`), FAT/DOS |
| `DateInfo.h` | `weekdayOf`, `dayOfYear`, `isoWeek`, `julianDayNumber`, `nthWeekdayOfMonth`, `monthName`, `weekdayName` |
| `DateTimeFields.h` | the plain result type `DateTimeFields`, `isValid`, `toUnixSec`, `toUnixUs`, `fromUnixSec` |
| `ZamanKit.h` | includes all of the above |

Everything is in namespace `zamankit`. Every function is documented in its header.

## Conventions

- **Weekdays**: 0 = Sunday .. 6 = Saturday everywhere. `toJalaliWeekday()` gives the Persian week, 0 = Saturday .. 6 = Friday.
- **Offsets** are seconds **east** of UTC (Tehran +3:30 = 12600). Only the POSIX strings themselves use the POSIX sign
  (positive = west, `EST5` is UTC-5); the library converts.
- **Unix time** is `int64_t` seconds, UTC, no leap seconds (a second of 60 rolls into the next minute).
- Calendars other than the Gregorian one are converted by `ZamanCalendar.h`; the text parsers check dates against the
  **Gregorian** calendar, so read Jalali text with `parseYmd()` (a form check only) and convert.

## Time zones and DST

```cpp
TzRule berlin = TzRule::fromString("CET-1CEST,M3.5.0,M10.5.0/3");
LocalTime l = toLocal(utcSeconds, berlin);          // UTC -> local
ToUtcResult r = toUtc(localTime, berlin);           // local -> UTC
// r.status: Ok, Ambiguous (repeated hour), Nonexistent (skipped hour)
```

Supported: POSIX TZ strings with `Mm.w.d`, `Jn` and `n` rules, optional `/time` (-167 to 167 h), quoted names such as `<+0330>`, and
southern-hemisphere zones. Iran has used UTC+03:30 all year since 2022: `"<+0330>-3:30"`. A repeated local time resolves to the DST
reading (the first occurrence) unless `preferStd` is set; a skipped local time is read with the offset before the change
(02:30 becomes 03:30).

### What a POSIX TZ string means (`TzInfo.h`)

For a settings page, an admin panel or a log: `describeTz()` reads a string and fills one structure.

```cpp
#include <TzInfo.h>
using namespace zamankit;

TzInfo info;
if (describeTz("CET-1CEST,M3.5.0,M10.5.0/3", utcNow, info)) {
  info.stdName, info.stdOffsetSec, info.stdOffsetText;   // "CET", 3600, "+01:00"
  info.hasDst, info.dstName, info.dstOffsetText;         // true, "CEST", "+02:00"
  info.dstSaveSec;                                       // 3600 (negative for "negative DST" zones)
  info.start.rule;                                       // "last Sunday of March at 02:00"
  info.start.utcSec, info.start.local;                   // 2026-03-29 01:00 UTC, local 03:00:00 CEST
  info.end.rule, info.end.utcSec, info.end.local;        // DST end of the same year
  info.next.toDst, info.next.utcSec, info.next.local;    // the first change after utcNow
  info.now.hour, info.now.abbrev, info.now.isDst;        // the local time at utcNow
}                                                        // false: the string is not valid
```

`start`, `end` and `next` are only filled when `hasDst` is true (`valid` tells). The rule text is `Mm.w.d` ("last Sunday of March at 02:00"),
`Jn` ("day 79 of the year, 29 February not counted, at 23:00") or `n` ("day 60 of the year (0 = 1 January, 29 February counted), at 02:00");
the time is the wall-clock time of the change as the rule gives it, so it may be below 00:00 or beyond 24:00. `formatUtcOffset()` and
`describeRule()` are also available alone. A DST name without rules gets the POSIX default, the US rule (`EST5EDT`).

### Building a POSIX TZ string from user settings

If your device lets the user enter the zone and the DST rule instead of a POSIX string, `TzBuilder.h` writes the string. A DST
change is given in one of two ways, which can be mixed:

```cpp
#include <TzBuilder.h>
using namespace zamankit;

char tz[TZ_POSIX_MAX];

// 1. Weekday rule: 1st Sunday of March at 23:30  ..  3rd Tuesday of October at 00:00
TzTransition s = TzTransition::weekdayRule(3, 1, TzWeekday::Sunday, 23, 30);
TzTransition e = TzTransition::weekdayRule(10, 3, TzWeekday::Tuesday, 0, 0);
buildPosixTz(tz, sizeof tz, 12600, &s, &e);   // UTC+3:30
// "<+0330>-3:30<+0430>,M3.1.0/23:30,M10.3.2/0"

// 2. Date rule: 20 March at 23:00  ..  18 December at 22:00
s = TzTransition::dateRule(3, 20, 23);
e = TzTransition::dateRule(12, 18, 22);
buildPosixTz(tz, sizeof tz, 12600, &s, &e);
// "<+0330>-3:30<+0430>,J79/23,J352/22"
```

| Parameter | Meaning |
|---|---|
| `utcOffsetSec` | Standard-time offset in seconds **east** of UTC. |
| `dstStart`, `dstEnd` | The two transitions, or both `nullptr` for a zone without DST. |
| `dstSaveSec` | How far the clock moves (default 3600; 1800 for Lord Howe; negative allowed). |
| `stdName`, `dstName` | Optional abbreviations (`"CET"`); default is a name such as `<+0330>` made from the offset. |

- A **weekday rule** is `Mm.w.d`: week 1 is the first time that weekday occurs in the month, week 5 the last one; weekday 0 is Sunday.
- A **date rule** is `Jn`: the same calendar date every year, also in leap years. February 29 cannot be expressed.
- The start time is the local **standard** time just before DST begins; the end time is the local **DST** time just before DST
  ends. Times may have minutes and seconds, may be negative, and may exceed 24 h.
- The result is parsed back with `TzRule` and compared with the request, so a returned string always means what was asked.
  Errors are reported as `TzBuildStatus`. `buildTzRule()` returns the parsed `TzRule` directly.

### Reading dates and times in many formats

`DateTimeParse.h` reads, case-insensitively and with extra spaces allowed: ISO 8601 (`2026-03-20T23:00:15.25+03:30`,
`20260320T230000Z`), numeric dates with `/`, `.` or `-` (`20/03/2026`, `03/20/2026`, `2026/03/20`; `DtOptions` sets the order), month
names (`20 March 2026`, `Mar 20, 2026`), HTTP dates (`Fri, 20 Mar 2026 23:00:00 GMT`), times (`23:30`, `11:30 PM`) and zones (`Z`, `+03:30`,
`UTC+3:30`, `EST`). Errors are told apart: `BadFormat`, `OutOfRange` (a value such as 30 February or 25:00), `TrailingText`, `Empty`.

## Accuracy and limits

- Jalali leap years follow the 33-year cycle, which matches the reference implementation of the official calendar for 1300-1499.
  Outside that range the official calendar may differ. `isValidDate()` accepts Jalali 1300-1499 and Gregorian 1900-2099; the
  converters themselves do not enforce a range, but `CalDate::year` is 16 bits (years 0..65535).
- Leap seconds are not modelled (POSIX time).
- Not supported: other calendars (Hijri, Hebrew, ...), localised names other than the Latin-letter Persian names, formatting patterns.
- Everything here is host-tested only so far (see the status note above).

## Examples

| Example | Shows | Boards |
|---|---|---|
| `JalaliConverter` | Gregorian <-> Jalali, names, leap years, text | AVR, ESP8266, ESP32 |
| `TimeZones` | one UTC time in three zones, with DST and the Jalali date for Tehran | AVR, ESP8266, ESP32 |
| `Tz_Info` | what a POSIX TZ string means: names, offsets, rules in words, DST start and end, next change | AVR, ESP8266, ESP32 |
| `Tz_Builder` | a POSIX TZ string from user-level settings | ESP8266, ESP32 (`Serial.printf`) |
| `DateTime_Parse` | type a date in almost any format; shows what was read and the Unix time | ESP8266, ESP32 (`Serial.printf`) |

## Testing

```sh
make -C extras/test           # unit tests with g++, AddressSanitizer and UBSan
make -C extras/test strict    # the same with -Wpedantic -Werror
make -C extras/test lint      # -Wconversion -Wshadow on the calendar module
cd extras/reference && python3 check_calendar.py && python3 check_zones.py && python3 check_posix_tz.py
```

The unit tests cover the calendar module, the POSIX TZ engine (both hemispheres, repeated and skipped local times, 1969, dates
beyond 2038), the builder (a sweep of over 300 generated zones that must parse back with the same meaning), the zone summary (rule texts,
and for nine zones and over 100 times each: `next` is the first change after that time, checked against `TzRule`) and the text
helpers (all formats, the codecs and 300 000 random strings).

The reference checks compare ZamanKit with independent implementations, see [`extras/reference`](extras/reference/README.md):

- every day of 1900-2099 (Gregorian) and 1300-1499 (Jalali) against a separate Jalali implementation and Python `datetime`;
- `TzRule` against the IANA tz database for eight zones, 2008-2037: about 2 million instants and every one of 450 transitions to the
  second;
- the POSIX TZ string of every zone in the system tz database (499 strings), offset and abbreviation, every transition to the second.

## Companion library

[ClockCore](https://github.com/Nourbakhsh-Rad/ClockCore) (same author) is a UTC timekeeping core for ESP32 and ESP8266. It holds
the time; ZamanKit turns it into dates and local times.

## License

MIT, see [LICENSE](LICENSE).
