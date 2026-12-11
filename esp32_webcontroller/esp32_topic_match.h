/**
    Created By: Sven Engberg
    Created Date: Dec 2026
    Description:
        MQTT topic-pattern matching used by the subscriber framework.

        Architecture:
        - Pure standard C++ (no Arduino types): this header is also compiled
          by the host-side unit test (tests/topic_match_test.cpp), so the
          matching rules are verified outside the sketch build. That is why
          it lives in its own file instead of in esp32_subscriber.h (which
          drags in Arduino.h and PubSubClient.h).
        - Implements the single-level '+' wildcard from the MQTT spec.
          '#' is intentionally out of scope: the deployment subscribes
          per-device (e.g. esp32/192.168.0.35/data), and multi-level
          matching would add a code path nothing exercises (YAGNI).
*/
#ifndef ESP32_TOPIC_MATCH_H
#define ESP32_TOPIC_MATCH_H

#include <stddef.h>
#include <string.h>

// True if 'topic' matches 'pattern', where a '+' segment matches exactly
// one topic level. Both arguments are null-terminated; topic_len is the
// length of 'topic' without its terminator.
static bool esp32_topic_matches(const char *pattern, const char *topic, size_t topic_len) {
  size_t p = 0, t = 0;
  const size_t pattern_len = strlen(pattern);
  while (p < pattern_len) {
    if (t >= topic_len) { return false; }
    const char pc = pattern[p];
    if (pc == '+') {
      // '+' consumes exactly one level: advance to the separator in both
      // strings, then step past it (if present).
      while (t < topic_len && topic[t] != '/') { t++; }
      while (p < pattern_len && pattern[p] != '/') { p++; }
      if (t < topic_len) { t++; }
      if (p < pattern_len) { p++; }
    } else if (pc != topic[t]) {
      return false;
    } else {
      p++;
      t++;
    }
  }
  return p == pattern_len && t == topic_len;
}

#endif
