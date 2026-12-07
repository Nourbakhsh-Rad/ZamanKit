/**
 * @file DateTimeCodec.h
 * @brief Reads and writes dates and times that arrive as numbers or bytes:
 *        Unix time in different units, RTC (BCD) registers, NMEA fields,
 *        NTP timestamps, FAT/DOS date and time.
 *
 * All helpers are pure functions on DateTimeFields (see DateTimeFields.h):
 * no heap, no state, no libc date functions. Proleptic Gregorian calendar,
 * UTC unless stated otherwise.
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "DateTimeFields.h"

namespace zamankit {

// ---- Unix time in seconds, milliseconds or microseconds -------------------

enum class UnixUnit : uint8_t { Seconds, Millis, Micros };

/**
 * @brief Guesses the unit of a Unix time that somebody typed or pasted.
 *
 * Below 1e11 it is taken as seconds (that reaches year 5138), below 1e14 as
 * milliseconds, otherwise as microseconds. Negative values use their size.
 * This is a heuristic for user input; when you know the unit, say it.
 */
UnixUnit guessUnixUnit(int64_t value);

/** UTC fields of a Unix time in the given unit (rounds toward the past). */
DateTimeFields fromUnix(int64_t value, UnixUnit unit);

/**
 * @brief Unix time in the given unit for the fields. The offset of the fields
 *        is used if they have one, otherwise `defaultOffsetSec`.
 * @return false if the fields have no date or are invalid.
 */
bool toUnix(const DateTimeFields& f, UnixUnit unit, int32_t defaultOffsetSec, int64_t& out);

// ---- BCD and RTC register blocks ------------------------------------------

inline bool isValidBcd(uint8_t v) { return (v & 0x0F) <= 9 && (v >> 4) <= 9; }
inline uint8_t bcdToBin(uint8_t v) { return (uint8_t)((v >> 4) * 10u + (v & 0x0F)); }
inline uint8_t binToBcd(uint8_t v) { return (uint8_t)(((v / 10u) << 4) | (v % 10u)); }

/**
 * @brief Reads the 7 time registers of a DS3231 / DS1307 style RTC.
 *
 * Layout: seconds, minutes, hours (24 h, or 12 h with bit 6 and PM in bit 5),
 * weekday (ignored), date, month (bit 7 = century), year (00..99).
 * The year is 2000 + yy, plus 100 if the century bit is set.
 *
 * @return Ok, BadFormat for a byte that is not valid BCD, OutOfRange for an
 *         impossible date or time.
 */
DtStatus fromRtcRegisters(const uint8_t regs[7], DateTimeFields& out);

/**
 * @brief Writes the 7 registers in 24-hour mode. The weekday register is
 *        computed and written as 1..7 with Sunday = 1.
 * @return false if the fields have no date and time, are invalid, or the year
 *         is outside 2000..2199.
 */
bool toRtcRegisters(const DateTimeFields& f, uint8_t regs[7]);

// ---- NMEA 0183 --------------------------------------------------------------

/** NMEA time field "hhmmss" or "hhmmss.sss". */
DtStatus parseNmeaTime(const char* field, DateTimeFields& out);

/**
 * @brief NMEA date field "ddmmyy".
 * @param pivot two-digit years from `pivot` up are 19yy, below are 20yy. The
 *              default 80 fits GPS (the GPS epoch is 1980).
 */
DtStatus parseNmeaDate(const char* field, DateTimeFields& out, uint8_t pivot = 80);

/** Date and time fields of a sentence such as RMC together. The result is UTC. */
DtStatus parseNmeaDateTime(const char* timeField, const char* dateField, DateTimeFields& out,
                           uint8_t pivot = 80);

// ---- NTP timestamps -----------------------------------------------------------

/** Seconds between the NTP epoch (1900-01-01) and the Unix epoch (1970-01-01). */
enum : int64_t { NTP_UNIX_OFFSET = 2208988800LL };

/**
 * @brief Unix seconds for the 32-bit seconds field of an NTP timestamp.
 *
 * The field wraps every 136 years (the first wrap is on 2036-02-07). The era
 * is chosen so that the result is the closest to `referenceUnixSec`, a time
 * you know to within 68 years (the compile time, the last known good time, the
 * RTC, ...).
 */
int64_t ntpToUnixSec(uint32_t ntpSeconds, int64_t referenceUnixSec);

/** The 32-bit fraction field of an NTP timestamp as microseconds (0..999999). */
uint32_t ntpFractionToUsec(uint32_t fraction);

/** Microseconds (0..999999) as the 32-bit NTP fraction. */
uint32_t usecToNtpFraction(uint32_t usec);

/** Unix time to the two NTP fields (seconds wrap modulo 2^32). */
void unixToNtp(int64_t unixSec, uint32_t usec, uint32_t& ntpSeconds, uint32_t& ntpFraction);

// ---- FAT / DOS date and time -------------------------------------------------------

/**
 * @brief FAT file system date and time words (as on SD cards).
 *
 * Date: bits 15..9 year since 1980, 8..5 month, 4..0 day.
 * Time: bits 15..11 hour, 10..5 minute, 4..0 second / 2. The fields are local
 * time (FAT has no zone); the result has no offset.
 */
DtStatus fromDosDateTime(uint16_t dosDate, uint16_t dosTime, DateTimeFields& out);

/** @return false if the fields are invalid or the year is outside 1980..2107. The seconds are rounded down to even. */
bool toDosDateTime(const DateTimeFields& f, uint16_t& dosDate, uint16_t& dosTime);

}  // namespace zamankit
