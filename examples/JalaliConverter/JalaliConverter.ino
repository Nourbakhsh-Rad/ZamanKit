// JalaliConverter - convert between the Gregorian and Jalali calendars.
// Prints to the Serial monitor at 115200 baud. Works on AVR, ESP8266 and ESP32.

#include <ZamanKit.h>

using namespace zamankit;

static void printDate(const char* label, const CalDate& d) {
  char text[YMD_TEXT_SIZE];
  formatYmd(d, text);
  Serial.print(label);
  Serial.println(text);
}

void setup() {
  Serial.begin(115200);
  delay(500);

  const CalDate gregorian = {2026, 12, 5};
  const CalDate jalali = gregorianToJalali(gregorian);

  printDate("Gregorian  : ", gregorian);
  printDate("Jalali     : ", jalali);
  Serial.print("Month      : ");
  Serial.println(jalaliMonthName(jalali.month));
  Serial.print("Weekday    : ");
  Serial.println(jalaliWeekdayName(dayOfWeek(Calendar::Jalali, jalali)));

  printDate("Back again : ", jalaliToGregorian(jalali));

  // Leap years: Esfand has 30 days in a leap year, 29 otherwise
  for (uint16_t year = 1403; year <= 1405; year++) {
    Serial.print("Esfand ");
    Serial.print(year);
    Serial.print(" has ");
    Serial.print(daysInMonth(Calendar::Jalali, year, 12));
    Serial.println(" days");
  }

  // Read text, validate, convert. parseYmd() checks the form only, so it also accepts 31 Shahrivar.
  CalDate parsed;
  if (parseYmd("1403/12/30", parsed) && isValidDate(Calendar::Jalali, parsed)) {
    printDate("1403/12/30 is Gregorian ", jalaliToGregorian(parsed));
  }
}

void loop() {
}
