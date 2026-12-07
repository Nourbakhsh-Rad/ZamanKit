// Reads "Z idx <posix tz string>" and "U idx unixTime" lines on stdin and answers with TzRule;
// check_posix_tz.py compares the answers with the IANA tz database.
#include <stdio.h>

#include "ZamanKit.h"

using namespace zamankit;

int main() {
  static TzRule rules[1024];
  static bool parsed[1024];
  char kind;
  while (scanf(" %c", &kind) == 1) {
    int idx;
    if (kind == 'Z') {
      char text[160];
      if (scanf("%d %159s", &idx, text) != 2) return 1;
      parsed[idx] = rules[idx].parse(text);
      printf("Z %d %d\n", idx, (int)parsed[idx]);
    } else {
      long long ts;
      if (scanf("%d %lld", &idx, &ts) != 2 || !parsed[idx]) return 1;
      const LocalTime l = toLocal(ts, rules[idx]);
      printf("U %d %lld %d %s\n", idx, ts, (int)l.utcOffsetSec, l.abbrev);
    }
  }
  return 0;
}
