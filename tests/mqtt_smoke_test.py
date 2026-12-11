"""
MQTT broker smoke test for the esp32_webcontroller sensor payloads.

Proves, from this machine, that the mosquitto broker accepts the client
shape the ESP32 uses (anonymous for now) and that the exact JSON shapes
esp32_mqtt.h::mqtt_publish_data publishes arrive on the wildcard topic
the temp_logger refactor will subscribe to:

  onewire -> {"temp": 71.4}
  dht     -> {"temp": 72.1, "hum": 45.0}

Usage:
    python tests\\mqtt_smoke_test.py

Broker host/port and timing come from config.json next to this script
(kept out of the code so tests never carry network values inline);
install the client with:
    pip install paho-mqtt

Exit codes: 0 = PASS, 1 = FAIL or config error.
"""
import json
import sys
import time
from pathlib import Path

try:
    import paho.mqtt.client as mqtt
except ImportError:
    sys.exit("paho-mqtt is required: pip install paho-mqtt")

CONFIG_PATH = Path(__file__).with_name("config.json")
SUBSCRIBE_SETTLE_S = 1.0   # let the broker confirm the subscription
PUBLISH_GAP_S = 0.5        # keep the two publishes distinct in time
EXPECTED_MESSAGES = 2      # one per payload shape


def load_config():
    """All broker settings live in config.json (see module note)."""
    with CONFIG_PATH.open() as f:
        return json.load(f)


def main():
    cfg = load_config()
    received = []

    def on_message(client, userdata, msg):
        received.append((msg.topic, msg.payload.decode()))

    client = mqtt.Client(
        mqtt.CallbackAPIVersion.VERSION2,  # paho 2.x API pin
        client_id=cfg["client_id"],
    )
    client.on_message = on_message
    client.connect(cfg["broker_host"], cfg["broker_port"])
    client.loop_start()
    client.subscribe(cfg["subscribe_topic"], qos=0)
    time.sleep(SUBSCRIBE_SETTLE_S)

    # The two exact payload shapes esp32_mqtt.h produces. publish_topic is
    # a stand-in device IP: the real device publishes under its own LAN IP,
    # and the wildcard subscribe_topic catches it the same way.
    client.publish(cfg["publish_topic"], '{"temp": 71.4}')
    time.sleep(PUBLISH_GAP_S)
    client.publish(cfg["publish_topic"], '{"temp": 72.1, "hum": 45.0}')
    time.sleep(cfg["wait_seconds"])

    client.loop_stop()
    client.disconnect()

    for topic, payload in received:
        print(f"RCV {topic} -> {payload}")

    if len(received) == EXPECTED_MESSAGES:
        print(f"PASS: {len(received)} message(s) received")
        return 0
    print(f"FAIL: expected {EXPECTED_MESSAGES} message(s), got {len(received)}")
    return 1


if __name__ == "__main__":
    sys.exit(main())
