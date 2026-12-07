# Changelog

## 1.0.0 - 2026-12-06

First public release.

- **Calendars** (`ZamanCalendar.h`): Jalali and Gregorian leap years, month lengths, day of year, validation, day and second
  stepping, 12/24 hour conversion, conversion in both directions through one pivot (days since 1970-01-01), Unix time,
  Julian day number, modified Julian day, Persian weekday numbering, Persian month and weekday names, `parseYmd`.
  The Jalali side uses the 33-year arithmetic cycle.
- **Time zones** (`TzRule.h`): POSIX TZ strings (`Mm.w.d`, `Jn`, `n` rules, quoted names, rule times beyond 24 h, negative DST),
  UTC to local and local to UTC with an Ok / Ambiguous / Nonexistent status, DST transitions of a year.
- **TZ builder** (`TzBuilder.h`): a POSIX TZ string from user-level settings (weekday rule or date rule), checked by parsing it back.
- **Zone summary** (`TzInfo.h`): `describeTz()` turns a POSIX TZ string (or a `TzRule`) into names, offsets, the DST rules in words, the DST start and end of the year and the next change; `describeRule()`, `formatUtcOffset()`.
- **Text** (`DateTimeParse.h`): ISO 8601, numeric and named-month dates, HTTP dates, times, zone offsets, build stamps.
- **Codecs** (`DateTimeCodec.h`): Unix seconds / milliseconds / microseconds, DS3231 / DS1307 registers, BCD, NMEA, NTP timestamps with era
  handling, FAT/DOS date and time.
- **Facts** (`DateInfo.h`): weekday, day of year, ISO week, Julian day number, names, n-th weekday of a month.

The time zone, builder, text, codec and facts parts were developed inside ClockCore (up to 0.7.1) and moved here.
