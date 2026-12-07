// Tz_Info - what does a POSIX TZ string mean?
// describeTz() turns a string into names, offsets, the DST rules in words, the DST start and end of the
// current year and the next change: what a settings page or a log line needs.
// Prints to the Serial monitor at 115200 baud. Works on AVR, ESP8266 and ESP32.

#include <ZamanKit.h>

using namespace zamankit;

static const int64_t NOW_UTC = 1796428800LL;  // 2026-12-05 00:00:00 UTC (a real project takes it from a clock)

static const char* const ZONES[] = {
  "CET-1CEST,M3.5.0,M10.5.0/3",   // Central Europe
  "<+0330>-3:30",                 // Iran, no DST since 2022
  "AEST-10AEDT,M10.1.0,M4.1.0/3", // Sydney: DST starts later in the year than it ends
  "bad text"
};

static void printLocal(const LocalTime& l) {
  char ymd[YMD_TEXT_SIZE];
  char hms[HMS_TEXT_SIZE];
  formatYmd(toCalDate(l), ymd);
  formatHms(toCalTime(l), hms);
  Serial.print(ymd);
  Serial.print(' ');
  Serial.print(hms);
  Serial.print(' ');
  Serial.print(l.abbrev);
}

static void printChange(const char* label, const TzChange& c) {
  Serial.print(label);
  Serial.print(c.rule);
  Serial.print("  ->  ");
  printLocal(c.local);
  Serial.println();
}

void setup() {
  Serial.begin(115200);
  delay(500);

  for (unsigned i = 0; i < sizeof(ZONES) / sizeof(ZONES[0]); i++) {
    Serial.print("Zone: ");
    Serial.println(ZONES[i]);

    TzInfo info;
    if (!describeTz(ZONES[i], NOW_UTC, info)) {
      Serial.println("  not a valid POSIX TZ string");
      Serial.println();
      continue;
    }

    Serial.print("  standard : ");
    Serial.print(info.stdName);
    Serial.print(' ');
    Serial.println(info.stdOffsetText);

    if (info.hasDst) {
      Serial.print("  daylight : ");
      Serial.print(info.dstName);
      Serial.print(' ');
      Serial.print(info.dstOffsetText);
      Serial.print("  (clock moves ");
      Serial.print(info.dstSaveSec);
      Serial.println(" s)");
      printChange("  DST start: ", info.start);
      printChange("  DST end  : ", info.end);
      Serial.print("  next     : ");
      Serial.print(info.next.toDst ? "to DST, " : "back to standard time, ");
      printLocal(info.next.local);
      Serial.println();
    } else {
      Serial.println("  no DST");
    }

    Serial.print("  now      : ");
    printLocal(info.now);
    Serial.println(info.now.isDst ? "  (DST)" : "");
    Serial.println();
  }
}

void loop() {
}
