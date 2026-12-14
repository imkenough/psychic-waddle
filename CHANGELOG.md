# Changelog

All notable changes to this project will be documented in this file.

## [v0.1] - 2026-12-15

### Added
- PlatformIO project structure for ESP32-C3 SuperMini
- Display driver using TFT_eSPI with ILI9341 (240x320)
- Hardware pin configuration (MOSI=6, SCLK=4, CS=10, DC=7, RST=20, MISO=5)
- Display initialization with color bar test and rotation support
- Screen management system with 5 screens:
  - Compass/Bearing screen (main)
  - Route Map screen
  - Status screen
  - No Route screen
  - Splash screen
- Button handling (BOOT button GPIO 9): short press cycles screens, long press for WiFi toggle
- Built-in simulator for testing without GPS/phone
- Geo math library (haversine, bearing, destination, cross-track distance)
- Anti-flicker rendering using TFT_eSprite for compass dial and arrow
- LED status indication (GPIO 8)
- Configurable via `include/config.h`

### Memory Usage
- RAM: 4.3% (14,160 bytes / 327,680 bytes)
- Flash: 4.7% (306,922 bytes / 6,553,600 bytes)

### Known Issues
- USB CDC Serial not working on Seeed XIAO ESP32C3 board (using LED for status instead)
- SPI DMA not supported on ESP32-C3 (library warning, but functional)
- Need to verify display colors/orientation on actual hardware

### Hardware Verification Checklist
- [ ] Screen shows color bars correctly (red, green, blue, white)
- [ ] Text is readable and not mirrored
- [ ] Rotation setting works (0=portrait, 1=landscape)
- [ ] Button press cycles through screens
- [ ] LED blinks at 1Hz when running
- [ ] Simulator generates position updates