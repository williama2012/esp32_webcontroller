# tests

Build + broker checks for `esp32_webcontroller`. Run from the repo root.

## build_check.ps1

Compiles the sketch both ways it is actually used:

1. **default** — as committed (feature includes commented out)
2. **all-modules** — a temp copy with `esp32_site` / `esp32_led` /
   `esp32_lcd` / `esp32_onewire` / `esp32_dht` / `esp32_subscriber`
   enabled (the "burn" configuration; proves the sensor → publish →
   subscribe paths compile together)

Builds land in `%TEMP%`; the repo is never modified.

```powershell
powershell -ExecutionPolicy Bypass -File tests\build_check.ps1
```

Exit `0` = both pass. Prints the last compiler lines on failure.

## mqtt_smoke_test.py

Broker-side proof before flashing: subscribes to `esp32/+/data` (the
wildcard topic the `temp_logger` refactor will subscribe to) and publishes
the two exact payload shapes `esp32_mqtt.h` sends:

- onewire: `{"temp": 71.4}`
- dht:     `{"temp": 72.1, "hum": 45.0}`

Broker host/port and timing come from `config.json` next to the script.
`publish_topic` is a stand-in device IP — the real device publishes under
its own LAN IP and the wildcard catches it the same way.

```powershell
python tests\mqtt_smoke_test.py
```

Requires `paho-mqtt` (`pip install paho-mqtt`). Exit `0` = PASS.

## run_host_test.bat

Host-side unit test for the subscriber's topic matcher
(`esp32_topic_match.h` — the same file the sketch compiles in).
Compiles it with MSVC `cl` and checks 16 MQTT single-level-wildcard
match/no-match cases. No broker or ESP32 needed; skips with a note if
the VS C++ build tools aren't installed.

```
tests\run_host_test.bat
```

Exit `0` = PASS, `1` = compile or test failure.

## When to run

After any change to `esp32_mqtt.h`, the broker section of `secrets.h`,
`esp32_subscriber.h`, `esp32_topic_match.h`, the sensor blocks in
`esp32_webcontroller.ino`, or the broker config in `tests\config.json`
(matcher changes → `run_host_test.bat`; everything else → both checks).
