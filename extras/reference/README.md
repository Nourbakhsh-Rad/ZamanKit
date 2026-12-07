# Reference checks

Independent checks of ZamanKit against other implementations. They need `g++` and Python 3.9+
(for `zoneinfo`) with a system time zone database; each script compiles its own driver.

| Script | What it compares | Against |
|---|---|---|
| `check_calendar.py` | every day 1900-2099 (Gregorian) and 1300-1499 (Jalali): both conversions, round trips, day of week (0 = Sunday), day of year, MJD, JDN, leap years, month lengths | `ref.py` (port of the jalaali-js algorithm, shares no rule with ZamanKit) and Python `datetime` / `calendar` |
| `check_zones.py` | `TzRule` for 8 zones, 2008-2037: every hour, the second before / at / after every transition, wall-clock to UTC around every transition | IANA tz database via `zoneinfo` |
| `check_posix_tz.py` | the POSIX TZ string stored in every zone file of the system tz database, parsed with `TzRule::parse`, 2090-2091: offset and abbreviation at every transition to the second | IANA tz database via `zoneinfo` |

```
python3 check_calendar.py
python3 check_zones.py
python3 check_posix_tz.py
```

The Jalali reference is only valid for years 1178-1633. Zone data changes over time: `check_zones.py` skips Iran before 2023
(Iran abolished DST in 2022) and uses a window where the rules did not change; `check_posix_tz.py` uses 2090-2091, after the last
explicit transition in the database (2086, `Asia/Gaza` and `Asia/Hebron`), so both sides apply the rule text.
