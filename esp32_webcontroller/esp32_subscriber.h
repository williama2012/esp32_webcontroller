/**
    Created By: Sven Engberg
    Created Date: Dec 2026
    Description:
        Optional MQTT subscriber framework for the esp32 webcontroller.

        Architecture:
        - This module owns the topic -> callback table; esp32_mqtt.h owns
          the transport and exposes only subscribe/connected/handler hooks
          (single responsibility; PubSubClient stays encapsulated there).
        - PubSubClient supports exactly one global message callback, so all
          fan-out happens here in subscriber_dispatch().
        - The subscription set is compile-time (the table below), matching
          how this repo toggles features: uncomment the include in
          esp32_webcontroller.h before burning. Tradeoff accepted: the
          subscriber list is a deployment decision, not user config, so no
          runtime registration API is carried.
        - (Re)subscribing happens in subscriber_loop() right after each
          (re)connect, so the subscription always tracks the connection.
        - Wildcards follow esp32_topic_match.h ('+' = one level).

        Threading: callbacks run on core 1 (the loop task, reached from
        mqtt_loop() -> PubSubClient::loop()). If a callback writes a value
        the core-0 server task reads, copy through a local first.

        Example registration (future LCD feeds, replacing the dead HTTP GET
        blocks in esp32_webcontroller.h):
          subscriber_add("esp32/192.168.0.35/data", on_remote_sensor);
*/
#ifndef ESP32_SUBSCRIBER_H
#define ESP32_SUBSCRIBER_H
#include <Arduino.h>
#include "esp32_mqtt.h"
#include "esp32_topic_match.h"
#include "esp32_helpers.h"

// Max concurrent subscriptions (one LCD feed line = one row).
#define SUBSCRIBER_MAX_TOPICS 4

typedef void (*subscriber_cb_t)(const String &topic, const String &payload);

struct subscriber_entry {
  const char *topic;
  subscriber_cb_t callback;
};

// Compile-time subscription table: one row per optional feed.
static subscriber_entry subscriber_table[SUBSCRIBER_MAX_TOPICS];
static int subscriber_count = 0;
static boolean subscriber_subscribed = false;

static void subscriber_dispatch(const String &topic, const String &payload);

// Call from PreSetup: wire the dispatch callback into the transport.
void subscriber_init() {
  mqtt_set_message_handler(subscriber_dispatch);
}

// Register one topic with its callback; call from PreSetup before the
// first loop() tick. Over-limit rows are dropped with a log (fail visible,
// not silent).
void subscriber_add(const char *topic, subscriber_cb_t callback) {
  if (subscriber_count >= SUBSCRIBER_MAX_TOPICS) {
    PrintCore("Subscriber table full; dropped: " + String(topic));
    return;
  }
  subscriber_table[subscriber_count].topic = topic;
  subscriber_table[subscriber_count].callback = callback;
  subscriber_count++;
}

// Call from loop(): (re)subscribe when the connection is fresh.
void subscriber_loop() {
  if (!mqtt_connected()) {
    subscriber_subscribed = false;  // connection gone; re-subscribe on return
    return;
  }
  if (subscriber_subscribed || subscriber_count == 0) { return; }
  for (int i = 0; i < subscriber_count; i++) {
    if (!mqtt_subscribe(subscriber_table[i].topic)) {
      PrintCore("Subscribe failed: " + String(subscriber_table[i].topic));
      return;
    }
  }
  subscriber_subscribed = true;
}

// Inbound entry point (registered in subscriber_init). Runs on core 1;
// first matching row wins, so topics in the table must not overlap.
static void subscriber_dispatch(const String &topic, const String &payload) {
  for (int i = 0; i < subscriber_count; i++) {
    if (esp32_topic_matches(subscriber_table[i].topic, topic.c_str(), topic.length())) {
      subscriber_table[i].callback(topic, payload);
      return;
    }
  }
}

#endif
