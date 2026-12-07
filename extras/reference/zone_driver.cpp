// Reads "U zone unixTime" / "L zone y m d H M S" lines on stdin and answers with TzRule;
// check_zones.py compares the answers with the IANA tz database.
#include <stdio.h>

#include "ZamanKit.h"

using namespace zamankit;

int main() {
  static const char* const kZones[8] = {
      "EST5EDT,M3.2.0,M11.1.0",         // America/New_York
      "PST8PDT,M3.2.0,M11.1.0",         // America/Los_Angeles
      "CET-1CEST,M3.5.0,M10.5.0/3",     // Europe/Berlin
      "GMT0BST,M3.5.0/1,M10.5.0",       // Europe/London
      "<-01>1<+00>,M3.5.0/0,M10.5.0/1", // Atlantic/Azores
      "EET-2EEST,M3.5.0/3,M10.5.0/4",   // Europe/Athens
      "AEST-10AEDT,M10.1.0,M4.1.0/3",   // Australia/Sydney
      "<+0330>-3:30"                    // Asia/Tehran
  };
  TzRule rules[8];
  for (int i = 0; i < 8; ++i)
    if (!rules[i].parse(kZones[i])) {
      printf("PARSE ERROR %d\n", i);
      return 1;
    }

  char kind;
  while (scanf(" %c", &kind) == 1) {
    int zi;
    if (kind == 'U') {
      long long ts;
      if (scanf("%d %lld", &zi, &ts) != 2) return 1;
      bool dst = false;
      const int32_t off = rules[zi].utcOffsetAt(ts, &dst);
      const LocalTime l = toLocal(ts, rules[zi]);
      printf("U %d %lld %d %d %d %u %u %u %u %u %u %s\n", zi, ts, (int)off, (int)dst, (int)l.year,
             (unsigned)l.month, (unsigned)l.day, (unsigned)l.hour, (unsigned)l.minute, (unsigned)l.second,
             (unsigned)l.weekday, l.abbrev);
    } else {
      int y, mo, d, h, mi, s;
      if (scanf("%d %d %d %d %d %d %d", &zi, &y, &mo, &d, &h, &mi, &s) != 7) return 1;
      LocalTime l;
      l.year = y;
      l.month = (uint8_t)mo;
      l.day = (uint8_t)d;
      l.hour = (uint8_t)h;
      l.minute = (uint8_t)mi;
      l.second = (uint8_t)s;
      const ToUtcResult r = toUtc(l, rules[zi]);
      printf("L %d %d %d %d %d %d %d %lld\n", zi, y, mo, d, h, mi, s, (long long)r.utcSec);
    }
  }
  return 0;
}
