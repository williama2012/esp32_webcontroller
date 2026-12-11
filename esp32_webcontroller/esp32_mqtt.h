/**
    Created By: Sven Engberg
    Created Date: Dec 2026
    Description:
        MQTT publishing module for sensor readings.

        Architecture:
        - PubSubClient is owned by the loop task (core 1): mqtt_loop() and
          every mqtt_publish_data() call come from that core, so no mutex is
          needed (tradeoff: keeping the client single-core is cheaper than a
          locked client shared with the core-0 server task, and the server
          task never needs to publish).
        - Broker config lives in secrets.h, same place as the wifi config.
        - Topic is esp32/<ip>/data: the device's own LAN ip is in the topic
          so subscribers can identify the device from the topic alone. The
          topic is re-resolved on every (re)connect, so a DHCP ip change is
          harmless (tradeoff: subscribers must match on a wildcard, e.g.
          esp32/+/data, not a fixed topic).

        Payloads are small fixed-shape JSON (no ArduinoJson doc allocation on
        the hot publish path — why: the shape is known at compile time):
          onewire: {"temp": 72.3}
          dht:     {"temp": 72.3, "hum": 45.2}
*/
#ifndef ESP32_MQTT_H
#define ESP32_MQTT_H
#include <Arduino.h>
#include <WiFiClient.h>
#include <PubSubClient.h>
#include "esp32_helpers.h"
#include "secrets.h"

// Inbound message hook: esp32_subscriber.h registers the dispatch handler;
// without one, inbound messages are dropped (publish-only mode).
typedef void (*mqtt_message_handler_t)(const String &topic, const String &payload);

// keepalive: broker drops the client if no PING arrives for 60s
#define MQTT_KEEPALIVE_SECONDS 60
// socket timeout in SECONDS for connect()/write(): a dead broker can't
// stall the sensor loop (fail-fast: we retry MQTT_RECONNECT_DELAY_MS later)
#define MQTT_SOCKET_TIMEOUT_S 1
// retry cadence when not connected
#define MQTT_RECONNECT_DELAY_MS 5000
// publish cadence, same rate temp_logger used to poll
#define MQTT_PUBLISH_INTERVAL_MS 6000

static WiFiClient _mqttWifi;
static PubSubClient mqttClient(_mqttWifi);
static String mqttClientId;
static String mqttTopic;
static unsigned long mqttNextAttempt = 0;
static unsigned long mqttLastPublish = 0;
static mqtt_message_handler_t mqttHandler = nullptr;

// PubSubClient's single global callback: wraps raw bytes into Strings and
// forwards to the registered handler (all topic fan-out lives in the
// subscriber module's table).
static void mqtt_on_message(char *topic, byte *payload, unsigned int length);

// Store broker settings. Safe before wifi is up (config only; the
// connection attempts start in mqtt_loop()).
void mqtt_init() {
  mqttClient.setServer(mqtt_broker_host, mqtt_broker_port);
  mqttClient.setKeepAlive(MQTT_KEEPALIVE_SECONDS);
  mqttClient.setSocketTimeout(MQTT_SOCKET_TIMEOUT_S);
  mqttClient.setCallback(mqtt_on_message);  // inbound path (no-op if no handler)
}

// Client id = esp32-<mac>: stable across reboots so several devices running
// the same sketch never share an id on the broker. Built lazily because
// WiFi.macAddress() is not populated until wifi init.
static void mqtt_ensure_client_id() {
  if (mqttClientId.length() > 0) { return; }
  uint8_t mac[6];
  WiFi.macAddress(mac);
  if (mac[0] == 0) { return; }
  static char buf[18];
  snprintf(buf, sizeof(buf), "esp32-%02x%02x%02x%02x%02x%02x",
    mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
  mqttClientId = buf;
}

// Call from loop() on core 1: drives reconnect + keepalive.
void mqtt_loop() {
  if (WiFi.status() != WL_CONNECTED) { return; }
  if (mqttClient.connected()) {
    mqttClient.loop();  // PING keepalive + any inbound traffic
    return;
  }
  unsigned long now = millis();
  if (now < mqttNextAttempt) { return; }
  mqttNextAttempt = now + MQTT_RECONNECT_DELAY_MS;
  mqtt_ensure_client_id();
  if (mqttClientId.length() == 0) { return; }
  mqttTopic = "esp32/" + WiFi.localIP().toString() + "/data";
  // 2.8.0: both connect() forms use a clean session; the 3-arg form is
  // only for when auth is enabled on the broker
  boolean ok = (strlen(mqtt_username) > 0)
    ? mqttClient.connect(mqttClientId.c_str(), mqtt_username, mqtt_password)
    : mqttClient.connect(mqttClientId.c_str());
  if (ok) {
    PrintCore("MQTT connected: " + mqttTopic);
    mqttLastPublish = 0;  // publish the first reading immediately
  }
}

// PubSubClient calls this on core 1 from mqtt_loop().
static void mqtt_on_message(char *topic, byte *payload, unsigned int length) {
  if (mqttHandler == nullptr) { return; }  // publish-only mode
  mqttHandler(String(topic), String(reinterpret_cast<char *>(payload), length));
}

// True when a broker session is open (subscriber_loop() uses this to
// (re)establish subscriptions after a reconnect).
static boolean mqtt_connected() {
  return mqttClient.connected();
}

// Subscribe one topic (QoS 0); false when not connected.
static boolean mqtt_subscribe(const char *topic) {
  if (!mqttClient.connected()) { return false; }
  return mqttClient.subscribe(topic, 0);
}

// Register the inbound message handler (esp32_subscriber.h calls this from
// PreSetup). Callbacks run on core 1 — the same task as loop() — so they
// don't race with display code.
void mqtt_set_message_handler(mqtt_message_handler_t handler) {
  mqttHandler = handler;
}

// Fixed 1-2 field shape -> manual build is cheaper than a JsonDocument
// allocation every publish (see module note on payload design).
static String mqtt_payload(float temp, float hum, bool include_hum) {
  String p;
  p.reserve(48);
  p = "{\"temp\":" + String(temp);
  if (include_hum) { p += ",\"hum\":" + String(hum); }
  p += "}";
  return p;
}

// true when the message was accepted; on failure we drop the client so the
// next loop() tick reconnects clean (no salvage on a half-open socket).
static bool mqtt_publish_raw(const char *topic, const char *payload) {
  if (!mqttClient.connected()) { return false; }
  if (mqttClient.publish(topic, payload)) { return true; }
  PrintCore("MQTT publish failed; reconnecting");
  mqttClient.disconnect();
  return false;
}

// Publish an onewire reading (temperature only, no humidity).
// Rate limited to one message per MQTT_PUBLISH_INTERVAL_MS.
void mqtt_publish_data(float temp) {
  unsigned long now = millis();
  if (now - mqttLastPublish < MQTT_PUBLISH_INTERVAL_MS) { return; }
  mqttLastPublish = now;
  mqtt_publish_raw(mqttTopic.c_str(), mqtt_payload(temp, 0.0f, false).c_str());
}

// Publish a DHT reading (temperature + humidity).
// Rate limited to one message per MQTT_PUBLISH_INTERVAL_MS.
void mqtt_publish_data(float temp, float hum) {
  unsigned long now = millis();
  if (now - mqttLastPublish < MQTT_PUBLISH_INTERVAL_MS) { return; }
  mqttLastPublish = now;
  mqtt_publish_raw(mqttTopic.c_str(), mqtt_payload(temp, hum, true).c_str());
}

#endif
