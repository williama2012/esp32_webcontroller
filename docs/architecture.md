# Architecture

## Overview

The ESP32 Web Controller is a dual-core embedded web server. Core 0 handles WiFi connection and HTTP request processing; Core 1 runs the application loop — reading sensors, updating displays, and polling external data sources. All web assets (HTML, CSS, JS) are embedded in flash memory using the `incbin` library, so the device serves a full UI without any external storage.

## Components

- **`esp32_server.h`** — `WebServer` instance on port 80, 15+ route handlers, JSON response helpers (`send_body`, `send_msg`, `send_rec`)
- **`esp32_webcontroller.h`** — Route handler implementations for pin control, matrix writes, sensor data, and the command API. Defines the global `OnApiCommand` dispatcher.
- **`esp32_site.h`** — Embeds `index.min.html`, `index.min.js`, `index.min.css`, and `matrix.min.html` as C++ string constants via `incbin.h`
- **`esp32_net.h`** — HTTP client with mutex-like `net_busy` guard, `net_get`/`net_post` for outbound requests, `post_data` for sensor telemetry
- **`esp32_helpers.h`** — String parsing (`str_split`, `str_int`), JSON field builder, I2C scanner, blink indicator, serial logger
- **`esp32_led.h`** — 22×22 Adafruit NeoPixel matrix: per-pixel color, text scrolling, brightness control
- **`esp32_timer.h`** — Non-blocking timer class (up to 32 timers), used by the main loop for periodic LCD updates and sensor reads
- **Sensors** — DHT11/DHT22 (`esp32_dht.h`), DS18B20 over 1-Wire (`esp32_onewire.h`), both compile-time optional

## System Diagram

```mermaid
flowchart TD
    User(["User"]) --> Browser["Web Browser"]

    subgraph ESP32["ESP32 (esp32_webcontroller)"]
        Core0["Core 0: WiFi + HTTP Server"]
        Core1["Core 1: Application Loop"]

        Server["WebServer :80"]
        Routes["15+ Route Handlers"]

        LedMatrix["22x22 NeoPixel\nMatrix (LED)"]
        LCD["I2C LCD Display"]
        DHT["DHT11/DHT22\n(Temp + Humidity)"]
        DS18B20["DS18B20\n(1-Wire Temp)"]
        Timers["Timer Manager\n(32 timers)"]

        WiFi_Conn["WiFi STA\nmDNS: esp32.local"]
    end

    subgraph External["External Network"]
        DataServer["External Data\nServer(s)"]
    end

    Browser -->|GET /, /ctrl|\ Core0
    Browser -->|POST /mat, /api, /analogout|\ Core0

    Core0 --> WiFi_Conn
    Core0 --> Server
    Server --> Routes

    Core1 --> Timers
    Core1 --> LedMatrix
    Core1 --> LCD
    Core1 --> DHT
    Core1 --> DS18B20

    Core1 -->|net_get / net_post| DataServer
    DHT -->|I2C| Core1
    DS18B20 -->|1-Wire| Core1
    LCD -->|I2C| Core1
```

## Data Flow

### 1. Web UI Request → Response

```mermaid
sequenceDiagram
    participant U as User / Browser
    participant S as Core 0<br/>WebServer
    participant E as esp32_site.h<br/>(incbin flash)

    U->>S: GET / or /ctrl
    S->>E: Retrieve embedded asset
    E-->>S: HTML/CSS/JS string
    S-->>U: 200 + text/html or text/css or text/javascript
```

- [`esp32_webcontroller/esp32_webcontroller.h:616`](../esp32_webcontroller/esp32_webcontroller.h#L616) — `SetupServer()` registers routes
- [`esp32_webcontroller/esp32_webcontroller.h:328`](../esp32_webcontroller/esp32_webcontroller.h#L328) — `handleGetIndex()` / `handleGetMatrix()` serve embedded HTML
- [`esp32_webcontroller/esp32_site.h`](../esp32_webcontroller/esp32_site.h) — `INCTXT()` macros embed minified assets at compile time

### 2. Pin Control via Command API

```mermaid
sequenceDiagram
    participant U as User
    participant JS as index.js<br/>(client)
    participant S as /api POST
    participant D as OnApiCommand<br/>dispatcher
    participant H as HandleSetParameter

    U->>JS: Adjust slider
    JS->>S: POST /api?cmd=set <pin> <value>
    S->>D: str_split first word = "set"
    D->>H: HandleSetParameter(cmd)
    H->>S: send_body({param, value})
    S-->>JS: 200 {"param":"3","value":512}
    JS-->>U: Slider updated
```

### 3. LED Matrix Editor

```mermaid
sequenceDiagram
    participant U as User
    participant JS as index.js
    participant S as /mat POST
    participant M as esp32_led.h<br/>NeoPixel matrix

    U->>JS: Click matrix grid cell
    JS->>S: POST /mat?x=5&y=10&r=255&g=0&b=0
    S->>M: set_pixel(5, 10, 255, 0, 0)
    M->>M: drawPixel + show()
    S-->>JS: 200 {x, y, r, g, b}
    JS->>JS: Update CSS radial-gradient on grid cell
```

### 4. LCD Display with External Sensor Polling

```mermaid
sequenceDiagram
    participant L as Core 1<br/>main loop
    participant T as Timer.CheckTimer
    participant N as net_get
    participant E as External Server
    participant C as LCD (I2C)

    L->>T: CheckTimer(1)
    T-->>L: triggered
    L->>N: net_get("http://.../data?src=dht")
    N->>E: HTTP GET
    E-->>N: JSON {temp: 72, hum: 45}
    N-->>L: HTTP_CODE_OK + body
    L->>L: deserializeJson(doc, body)
    L->>C: lcd_print(doc["temp"] + " F", 0)
```

## Key Design Decisions

- **Dual-core pinning** — WiFi/server on Core 0, application loop on Core 1. Prevents HTTP blocking from delaying sensor reads and display updates.
- **Precompiled minified assets** — `index.min.html`, `index.min.js`, `index.min.css` are embedded via `incbin.h`. Source files (`index.html`, `index.js`, `index.css`) are for development only.
- **Compile-time module toggles** — Each hardware module (`ESP32_LCD_H`, `ESP32_DHT_H`, `ESP32_ONEWIRE_H`, `ESP32_LED_H`) is controlled by `#ifdef`. Commenting out the `#include` in `esp32_webcontroller.h` disables the entire module, saving flash and RAM.
- **String-based command API** — The `/api` endpoint uses space-delimited string parsing (`str_split`) rather than JSON. Commands like `led color 255,0,0` or `an 3 512` keep the protocol lightweight for constrained environments.
- **`net_busy` mutex** — The HTTP client serializes outbound requests with a `while(net_busy) { delay(100) }` guard. Simple but blocks the core while waiting.
- **Hardcoded server IPs** — `esp32_net.h` contains hardcoded IPs (e.g., `192.168.0.24`) for external sensor polling. Not configurable at runtime.
