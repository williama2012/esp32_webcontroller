# ESP32 Web Controller

An Arduino-based ESP32 web server that provides real-time control and monitoring of GPIO pins, LED matrices, and sensor data through an embedded web interface. The firmware runs a dual-core architecture — WiFi and HTTP handling on Core 0, application logic on Core 1 — and serves a full web UI (HTML/CSS/JS) embedded in flash memory.

## Key Concepts

- **Dual-core execution** — WiFi/server on Core 0, main loop on Core 1
- **Modular hardware abstraction** — sensors and displays enabled via `#ifdef` preprocessor flags
- **In-flash web assets** — HTML, CSS, and JS are embedded with `incbin` (no SD card needed)
- **Command API** — string-parsed commands (`an`, `digital`, `lcd`, `led`, etc.) for pin and display control

## Entry Points

- [`esp32_webcontroller/esp32_webcontroller.ino`](esp32_webcontroller/esp32_webcontroller.ino) — Arduino sketch entry point (`setup` / `loop`)
- [`esp32_webcontroller/index.js`](esp32_webcontroller/index.js) — Client-side UI logic (pin sliders, matrix editor, terminal)
- [`esp32_webcontroller/index.html`](esp32_webcontroller/index.html) — Main controller page
- [`esp32_webcontroller/matrix.html`](esp32_webcontroller/matrix.html) — LED matrix editor page

## Hardware Modules (compile-time enabled)

| Module | Header | Purpose |
|---|---|---|
| LED Matrix | `esp32_led.h` | 22×22 Adafruit NeoPixel matrix with per-pixel color and text scrolling |
| LCD Display | `esp32_lcd.h` | I2C LCD (LiquidCrystal_I2C), currently commented out in the main include |
| DHT Sensor | `esp32_dht.h`, `esp32_dht22.h` | DHT11/DHT22 temperature & humidity |
| 1-Wire (DS18B20) | `esp32_onewire.h` | Dallas Temperature sensors over 1-Wire bus |
| Timers | `esp32_timer.h` | Non-blocking timer class (up to 32 timers) |

## High-Level Architecture

The ESP32 runs an `WebServer` on port 80 with 15+ route handlers. Static web assets are compiled into the firmware binary via `incbin.h`. The device connects to WiFi, advertises itself via mDNS (`esp32.local`), and serves both a control panel and an LED matrix editor. It also acts as an HTTP client, polling external servers for sensor data (DHT, 1-Wire) to display on a local LCD.

See [docs/architecture.md](docs/architecture.md) for the full system diagram.

## Configuration

- [`esp32_webcontroller/secrets.h`](esp32_webcontroller/secrets.h) — WiFi SSID and password
- [`esp32_webcontroller/sketch.yaml`](esp32_webcontroller/sketch.yaml) — PlatformIO/arduino-cli config (FQBN, port, libraries)
- [`esp32_webcontroller/esp32_webcontroller.h`](esp32_webcontroller/esp32_webcontroller.h) — Version, pin mode table, module includes

## Getting Started

### Flashing

Requires the ESP32 Arduino framework (3.3.11) and these libraries:

- ArduinoJson (7.4.3)
- UrlEncode (1.0.1)
- Bonezegei_DHT11 (1.0.1)
- LiquidCrystal_I2C (2.0.0)
- incbin (0.1.2)
- Adafruit NeoMatrix (1.3.3)
- Adafruit NeoPixel (1.15.5)
- Adafruit GFX Library (1.12.6)
- Adafruit BusIO (1.17.4)
- OneWire (2.3.8)
- DallasTemperature (4.0.6)

Connect the ESP32 to `COM3` (adjust in `sketch.yaml`) and flash with:

```bash
arduino-cli compile --fqbn esp32:esp32:esp32 -p COM3 esp32_webcontroller/
```

### Web Interface

After flashing and connecting to WiFi:

1. Check serial output (115200 baud) for the device IP (e.g., `http://192.168.0.X:80`)
2. Navigate to `/` for the LED matrix editor or `/ctrl` for the pin control panel
3. The device is also reachable via mDNS at `http://esp32.local`

## Project Structure

```
esp32_webcontroller/
├── esp32_webcontroller.ino   # Main sketch (setup, loop, handlers)
├── esp32_webcontroller.h     # Global declarations, route handlers
├── esp32_server.h            # WebServer setup, response helpers
├── esp32_site.h              # Embedded web assets (incbin)
├── esp32_net.h               # HTTP client (net_get, net_post, post_data)
├── esp32_helpers.h           # String parsing, JSON helpers, I2C scanner
├── esp32_timer.h/.cpp        # Non-blocking timer class
├── esp32_led.h               # 22x22 NeoPixel matrix driver
├── esp32_lcd.h               # I2C LCD driver (disabled)
├── esp32_dht.h / esp32_dht22.h  # DHT sensor drivers
├── esp32_onewire.h           # DS18B20 1-Wire driver
├── index.html / matrix.html  # Web UI pages
├── index.js                  # Client-side JavaScript
├── index.css                 # Web UI styles
├── index.min.* / matrix.min.html  # Minified assets (embedded in firmware)
├── secrets.h                 # WiFi credentials
└── sketch.yaml               # Build configuration
```

## API Endpoints

| Route | Method | Purpose |
|---|---|---|
| `/` | GET | LED matrix editor page |
| `/ctrl` | GET | Pin control panel |
| `/data` | GET | Sensor data (src=dht, src=onewire, src=ar, src=dr) |
| `/id` | GET | Return MAC address |
| `/mat` | POST | Set pixel color (x, y, r, g, b) |
| `/mati` | POST | Set pixel by index (p, r, g, b) |
| `/write` | POST | Matrix text output (text, color, x, y) |
| `/analogout` | POST | Analog write (pin, value) |
| `/digitalout` | POST | Digital write (pin, value) |
| `/servo` | POST | Servo write (pin, value) |
| `/analogin` | POST | Analog read (pins as comma-separated list) |
| `/tone` | POST | Tone output (pin, frequency) |
| `/integer` | POST | Integer write (pin, value) |
| `/pulse` | POST | Pulse output (pin, value, time) |
| `/sweep` | POST | Servo/LASER sweep (servo, pwm, low, high, count, delay) |
| `/api` | POST | Command API (`an`, `digital`, `tone`, `lcd`, `led`, `reset`, `p`, `mode`, `timer`, `mem`, `scan_i2c`) |
