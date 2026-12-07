/**
 * @file ZamanKit.h
 * @brief Umbrella header: includes every part of ZamanKit.
 *
 * ZamanKit is a set of stateless date, time and time zone helpers. Nothing in
 * it touches a clock or keeps state; all of it lives in namespace `zamankit`.
 *
 *  - ZamanCalendar.h   Jalali and Gregorian calendars, conversion, Unix time
 *  - TzRule.h          POSIX TZ strings, DST, UTC <-> local time; civil calendar helpers
 *  - TzBuilder.h       POSIX TZ string from user-level settings
 *  - TzInfo.h          a readable summary of a POSIX TZ string (for settings pages and logs)
 *  - DateTimeParse.h   dates, times and zones from text (ISO 8601, HTTP, ...)
 *  - DateTimeCodec.h   Unix units, RTC BCD registers, NMEA, NTP, FAT/DOS
 *  - DateInfo.h        weekday, day of year, ISO week, names, n-th weekday
 *  - DateTimeFields.h  the plain result type of the helpers above
 *
 * Include only the headers you need, or this one.
 */
#pragma once

#include "DateInfo.h"
#include "DateTimeCodec.h"
#include "DateTimeFields.h"
#include "DateTimeParse.h"
#include "TzBuilder.h"
#include "TzInfo.h"
#include "TzRule.h"
#include "ZamanCalendar.h"
