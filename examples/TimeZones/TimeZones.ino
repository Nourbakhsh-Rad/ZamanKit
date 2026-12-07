// TimeZones - one UTC clock shown in several time zones, with DST and the Jalali calendar.
// A real project takes the UTC time from NTP, a GPS or an RTC (see the ClockCore library); here it is a
// fixed start time plus millis(), so the sketch needs no network and no hardware.
// Works on AVR, ESP8266 and ESP32.

#include <ZamanKit.h>

using namespace zamankit;

static const int64_t START_UTC = 1796428800LL;  // 2026-12-05 00:00:00 UTC

static const char* const NAMES[3] = {"Tehran  ", "Berlin  ", "New York"};
static const char* const ZONES[3] = {"<+0330>-3:30", "CET-1CEST,M3.5.0,M10.5.0/3", "EST5EDT,M3.2.0,M11.1.0"};
static TzRule rules[3];

static void show(int zone, int64_t utc) {
  const LocalTime l = toLocal(utc, rules[zone]);

  // Tehran is shown with the Jalali date, the others with the Gregorian date
  CalDate date = toCalDate(l);
  if (zone == 0) date = gregorianToJalali(date);

  char ymd[YMD_TEXT_SIZE];
  char hms[HMS_TEXT_SIZE];
  formatYmd(date, ymd);
  formatHms(toCalTime(l), hms);

  Serial.print(NAMES[zone]);
  Serial.print(" : ");
  Serial.print(ymd);
  Serial.print(' ');
  Serial.print(hms);
  Serial.print("  ");
  Serial.print(l.abbrev);
  Serial.println(l.isDst ? "  (DST)" : "");
}

void setup() {
  Serial.begin(115200);
  delay(500);

  for (int i = 0; i < 3; i++) rules[i].parse(ZONES[i]);

  // The same instant in July: Berlin and New York are on daylight time, Tehran is not
  const CalDateTime july = {{2026, 7, 1}, {12, 0, 0}};
  Serial.println("2026-07-01 12:00 UTC");
  for (int i = 0; i < 3; i++) show(i, toUnix(Calendar::Gregorian, july));
  Serial.println();
}

void loop() {
  const int64_t utcNow = START_UTC + (int64_t)(millis() / 1000);
  for (int i = 0; i < 3; i++) show(i, utcNow);
  Serial.println();
  delay(1000);
}
