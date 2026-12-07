// Prints every day of both calendars through ZamanKit; check_calendar.py compares with ref.py.
#include <stdio.h>

#include "ZamanKit.h"

using namespace zamankit;

int main() {
  // every Gregorian day 1900-01-01 .. 2099-12-31
  CalDate g = {1900, 1, 1};
  while (g.year <= 2099) {
    const CalDate j = gregorianToJalali(g);
    printf("G %u %u %u %u %u %u %d %d %u %u\n", g.year, g.month, g.mday, j.year, j.month, j.mday,
           (int)modifiedJulianDay(Calendar::Gregorian, g), (int)julianDayNumber(Calendar::Gregorian, g),
           (unsigned)dayOfWeek(Calendar::Gregorian, g), (unsigned)dayOfYear(Calendar::Gregorian, g));
    nextDay(Calendar::Gregorian, g);
  }
  // every Jalali day 1300/01/01 .. 1499/12/end
  for (unsigned y = 1300; y <= 1499; y++)
    for (unsigned m = 1; m <= 12; m++)
      for (unsigned d = 1; d <= daysInMonth(Calendar::Jalali, (uint16_t)y, (uint8_t)m); d++) {
        const CalDate j = {(uint16_t)y, (uint8_t)m, (uint8_t)d};
        const CalDate gg = jalaliToGregorian(j);
        const CalDate back = gregorianToJalali(gg);
        CalDate v;
        const bool ok = dateFromDayOfYear(Calendar::Jalali, (uint16_t)y, dayOfYear(Calendar::Jalali, j), v);
        printf("J %u %u %u %u %u %u %u %u %u %d %d %d\n", y, m, d, gg.year, gg.month, gg.mday, back.year,
               back.month, back.mday, (int)isValidDate(Calendar::Jalali, j), (int)ok,
               (int)(v.year == y && v.month == m && v.mday == d));
      }
  for (unsigned y = 1300; y <= 1499; y++) printf("LJ %u %d\n", y, (int)isLeapYear(Calendar::Jalali, (uint16_t)y));
  for (unsigned y = 1900; y <= 2099; y++) {
    printf("LG %u %d", y, (int)isLeapYear(Calendar::Gregorian, (uint16_t)y));
    for (unsigned m = 1; m <= 12; m++) printf(" %u", (unsigned)daysInMonth(Calendar::Gregorian, (uint16_t)y, (uint8_t)m));
    printf("\n");
  }
  return 0;
}
