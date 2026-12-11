/**
    Host-side unit test for esp32_topic_match.h — the production matcher
    the subscriber framework (esp32_subscriber.h) uses to dispatch inbound
    MQTT messages. Compiling the header itself (not a reimplementation)
    is the point: the sketch and this test exercise the same code.

    Build + run with:  tests\run_host_test.bat
    (or by hand:  cl /nologo /EHsc /W4 topic_match_test.cpp && topic_match_test)

    Cases follow MQTT v3.1.1 single-level wildcard ('+') semantics, applied
    to the per-device topic layout esp32/<ip>/data.
*/
#include <cstdio>
#include <cstring>
#include "../esp32_webcontroller/esp32_topic_match.h"

struct Case {
  const char *pattern;
  const char *topic;
  bool expected;
};

static const Case cases[] = {
  // exact matches
  {"esp32/192.168.0.35/data", "esp32/192.168.0.35/data", true},
  {"esp32/192.168.0.35/data", "esp32/192.168.0.35/temp", false},
  {"esp32/192.168.0.35/data", "esp32/192.168.0.36/data", false},
  // single-level wildcard mid-topic
  {"esp32/+/data", "esp32/192.168.0.99/data", true},
  {"esp32/+/data", "esp32/10.0.0.1/data", true},
  {"esp32/+/data", "esp32/a/b/data", false},       // extra level
  {"esp32/+/data", "esp32/data", false},           // too few levels
  {"esp32/+/data", "node/192.168.0.35/data", false}, // wrong first level
  // trailing wildcard
  {"esp32/192.168.0.35/+", "esp32/192.168.0.35/data", true},
  {"esp32/192.168.0.35/+", "esp32/192.168.0.35", false},
  {"esp32/+", "esp32/192.168.0.35", true},
  {"esp32/+", "esp32/192.168.0.35/data", false},    // '+' is exactly one level
  // length edges
  {"esp32/data", "esp32/data/extra", false},
  {"esp32/data/extra", "esp32/data", false},
  // degenerate single segment
  {"+", "anything", true},
  {"+", "a/b", false},
};

int main() {
  int failed = 0;
  for (const Case &c : cases) {
    const bool got = esp32_topic_matches(c.pattern, c.topic, std::strlen(c.topic));
    if (got == c.expected) {
      std::printf("PASS  %-24s vs %-28s\n", c.pattern, c.topic);
    } else {
      std::printf("FAIL  %-24s vs %-28s (expected %s)\n",
                  c.pattern, c.topic, c.expected ? "match" : "no-match");
      failed++;
    }
  }
  std::printf(failed == 0 ? "RESULT: PASS (%zu cases)\n"
                          : "RESULT: FAIL (%d failures)\n",
              sizeof(cases) / sizeof(cases[0]));
  return failed == 0 ? 0 : 1;
}
