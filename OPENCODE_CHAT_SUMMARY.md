# OpenCode Chat Summary - NavDisplay Project

## Project Overview
**ESP32-C3 SuperMini + ILI9341 Navigation Display** - Beeline Moto-style navigation display that receives routes from phone via BLE/WiFi.

**Hardware:** ESP32-C3 SuperMini (LOLIN C3 Mini) + ILI9341 TFT
**Wiring (from pinss.txt):**
- TFT_MOSI -> GPIO 6
- TFT_SCLK -> GPIO 4
- TFT_CS   -> GPIO 10
- TFT_DC   -> GPIO 7
- TFT_RST  -> GPIO 20
- TFT_MISO -> GPIO 5
- TFT_LED  -> 3.3V

---

## Milestone Progress

### ✅ M0 Complete - Display & Config Framework
**Firmware:** `firmware_M0_display_test.ino`
- Display driver wrapper (Adafruit_ILI9341 with custom SPI pins)
- 6-screen UI: Boot, Connecting, Navigation, Route List, Settings, Error
- Large turn arrows (Left/Right/Straight/UTurn) with color coding (green/yellow/red)
- Distance countdown, street names, progress bar, status bar
- NVS config: brightness, rotation, BLE name, WiFi creds, units, turn distances
- Serial debug menu (12 commands)
- Navigation simulation (auto-advances turns every 2s)
- Memory: 312KB free heap (95% free)

### ✅ M1 Complete - BLE Peripheral
**Firmware:** `firmware_M1_ble.ino`
- BLE GATT service (Nordic UART compatible UUIDs)
  - Service: `6E400001-B5A3-F393-E0A9-E50E24DCCA9E`
  - RX: `6E400002-...` (Write Without Response)
  - TX: `6E400003-...` (Notify)
- JSON protocol for phone ↔ device communication
- Commands: route, nav_start, nav_stop, config, ping, reboot
- Events: connected, route_loaded, turn_update, battery, gps_fix, error, pong
- Route parsing: 50 turns max, lat/lon/dist/dir/street
- Fragmented write handling (MTU fix for 20-byte chunks)
- Stack overflow fix: deferred callbacks/responses to main loop
- Tested with nRF Connect app

### ✅ M2 Complete - WiFi + Web Upload
**Firmware:** `firmware_M2_wifi.ino` (3MB app partition)
- WiFi AP mode: `NavDisplay-AP` (192.168.4.1, pass: navigate123)
- AsyncWebServer on port 80
- Web UI at http://192.168.4.1 with drag-drop GPX/JSON upload
- Route storage to SPIFFS (`/routes/*.json`)
- REST APIs: GET/POST `/api/route`, `/api/routes`, `/api/status`
- GPX parser (basic `<trkpt>` extraction with turn detection)
- JSON parser (phone app format + direct route format)
- Async WiFi scan (non-blocking)
- BLE still working (no regression)
- Memory: 107KB free heap (33% free)

---

## Repository Structure
```
navigation-display/
├── src/
│   ├── main.cpp                    # Entry point, milestone selection
│   ├── config/                     # NVS config management
│   │   ├── Config.h/.cpp
│   ├── display/                    # ILI9341 wrapper + Beeline UI
│   │   ├── Display.h/.cpp
│   │   └── screens/
│   ├── comm/                       # Communication layer
│   │   ├── BleService.h/.cpp       # BLE GATT peripheral
│   │   ├── Protocol.h/.cpp         # JSON protocol definitions
│   │   └── WifiManager.h/.cpp      # WiFi AP + AsyncWebServer
│   └── navigation/                 # Navigation engine
│       ├── NavTypes.h
│       ├── Geo.h/.cpp              # Haversine, bearing, RDP
│       ├── Route.h/.cpp            # GPX/JSON parsing
│       └── NavEngine.h/.cpp        # State machine + callbacks
├── platformio.ini                  # Build config (huge_app.csv partition)
├── pinss.txt                       # Original wiring reference
├── .gitignore
└── commit_msg.txt
```

---

## Key Technical Decisions

1. **BLE MTU Fix:** Used `WRITE_NR` (write without response) + fragmented write buffering to handle 20-byte MTU limit
2. **Stack Overflow Fix:** Deferred ALL callback execution and JSON serialization to main loop via `_pending_callback` and `_pending_response` queues
3. **Partition Scheme:** Switched to `huge_app.csv` (3MB app) to fit AsyncWebServer + BLE + display code
4. **HTML in PROGMEM:** Web UI stored as raw string literal in .cpp to avoid C++ parsing errors
5. **Async WiFi Scan:** Non-blocking `WiFi.scanNetworks(true)` with `scanComplete()` in loop()

---

## Serial Commands (All Milestones)
```
help              - Show all commands
config            - Show current NVS config
screen <0-5>      - Switch screen (boot/connecting/nav/list/settings/error)
bright <0-255>    - Set display brightness
wifi <ssid> <pass> - Set WiFi credentials (STA mode)
wifi ap           - Enable AP mode
wifi scan         - Async WiFi scan
wifi status       - Show WiFi status + IP
wifi routes       - List stored routes
wifi refresh      - Refresh route list
ble <name>        - Set BLE device name
bletest           - Simulate phone route via BLE
bletestrx         - Test RX callback directly
gps <lat> <lon>   - Simulate GPS position
nav               - Toggle navigation simulation
heap              - Show memory info
reset             - Factory reset config
reboot            - Restart device
```

---

## Test with nRF Connect
1. Connect to **"NavDisplay"**
2. Enable notifications on TX (`6E400003-...`)
3. Write to RX (`6E400002-...`):
```json
{"cmd":"route","data":{"name":"Test","turns":[{"lat":40.7128,"lon":-74.0060,"dist":500,"dir":"left","street":"Main St"}]}}
```

---

## Test Web UI
1. Connect to **"NavDisplay-AP"** (password: **navigate123**)
2. Browse to **http://192.168.4.1**
3. Drag-drop GPX or JSON file
4. Tap "Load" on route → navigation screen updates

---

## Current Firmware
**Location:** `.pio/build/lolin_c3_mini/firmware.bin`
**Git Commit:** `e8fb298` (M2 Complete)

---

## Milestone Progress

### ✅ M0 Complete - Display & Config Framework
- Display driver, 6-screen UI, NVS config, serial debug menu

### ✅ M1 Complete - BLE Peripheral
- Nordic UART GATT service, JSON protocol, fragmented write handling, stack overflow fix

### ✅ M2 Complete - WiFi + Web Upload
- AP mode, AsyncWebServer, drag-drop GPX/JSON, SPIFFS storage, REST APIs

### ✅ M3 Complete - Navigation Engine
- State machine (IDLE/LOADED/ACTIVE/ARRIVED/OFF_ROUTE/PAUSED)
- Turn detection with configurable thresholds
- Manual + auto turn advance
- Off-route detection, arrival detection
- Geo utilities: Haversine, bearing, RDP simplification
- GPX/JSON parsers, route serialization
- Callbacks: turn, arrival, off_route, state_change
- Serial commands: nav start/stop/next/prev

### 🔄 M4: Polish UI (Next)
- Smooth turn animations
- Screensaver with auto-dim
- Sunlight readability optimizations
- Marquee scrolling for long street names

### M5: GPS Integration
- UART GPS + phone GPS fusion
- Kalman filter
- Auto-start navigation on GPS fix

### M6: Production Hardening
- OTA updates, watchdog, power management
- Crash logs, versioned releases

---

## Current Firmware
**Location:** `.pio/build/lolin_c3_mini/firmware.bin`
**Git Commit:** `1431815` (M3 Complete)

---

*Generated from OpenCode session - M3 Complete*