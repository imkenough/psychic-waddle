/**
 * @file main.cpp
 * @brief MotoNav - Beeline Moto style navigation display for ESP32-C3 + ILI9341
 * @version 0.1.0
 * 
 * Main entry point. Initializes hardware, display, and runs the main loop.
 */

#include <Arduino.h>
#include "config.h"
#include "display/DisplayManager.h"
#include "ui/UIScreen.h"
#include "sim/Simulator.h"

// Global instances
DisplayManager displayManager;
Simulator simulator;

// Timing
uint32_t lastFrameTime = 0;
uint32_t frameCount = 0;
uint32_t fpsUpdateTime = 0;
float currentFPS = 0;

// Button handling
bool lastButtonState = HIGH;
uint32_t buttonPressTime = 0;
bool buttonHandled = false;

// LED blink for status (since Serial may not work)
uint32_t lastLedBlink = 0;
bool ledState = false;

// Forward declaration
void handleButton(uint32_t now);

void setup() {
    // Initialize onboard LED
    pinMode(PIN_ONBOARD_LED, OUTPUT);
    digitalWrite(PIN_ONBOARD_LED, LOW);
    
    // Initialize BOOT button (GPIO 9) with pull-up
    pinMode(PIN_BOOT_BUTTON, INPUT_PULLUP);
    
    // Initialize display
    if (!displayManager.begin()) {
        // Display init failed - blink LED rapidly
        while (true) {
            digitalWrite(PIN_ONBOARD_LED, HIGH);
            delay(100);
            digitalWrite(PIN_ONBOARD_LED, LOW);
            delay(100);
        }
    }
    
    // Display init success - slow blink
    for (int i = 0; i < 3; i++) {
        digitalWrite(PIN_ONBOARD_LED, HIGH);
        delay(200);
        digitalWrite(PIN_ONBOARD_LED, LOW);
        delay(200);
    }
    
    // Initialize simulator with a test route
    simulator.begin();
    
    // Show splash screen
    displayManager.showSplashScreen();
    delay(1500);
    
    // Start with compass screen
    displayManager.setScreen(SCREEN_COMPASS);
    
    lastFrameTime = millis();
    fpsUpdateTime = millis();
}

void loop() {
    uint32_t now = millis();
    
    // Handle button input
    handleButton(now);
    
    // Update simulator (generates fake position data)
    simulator.update(now);
    
    // Update display with current data
    displayManager.update(now, simulator.getPositionData());
    
    // Calculate FPS
    frameCount++;
    if (now - fpsUpdateTime >= 1000) {
        currentFPS = frameCount * 1000.0f / (now - fpsUpdateTime);
        frameCount = 0;
        fpsUpdateTime = now;
    }
    
    // Blink LED to show alive (1Hz)
    if (now - lastLedBlink >= 500) {
        ledState = !ledState;
        digitalWrite(PIN_ONBOARD_LED, ledState);
        lastLedBlink = now;
    }
    
    // Non-blocking delay to yield to other tasks
    // Target frame time for TARGET_FPS
    uint32_t frameTime = millis() - now;
    uint32_t targetFrameTime = 1000 / TARGET_FPS;
    if (frameTime < targetFrameTime) {
        delay(targetFrameTime - frameTime);
    }
}

void handleButton(uint32_t now) {
    bool currentState = digitalRead(PIN_BOOT_BUTTON);
    
    // Button is active LOW (pressed = LOW)
    if (currentState == LOW && lastButtonState == HIGH) {
        // Button pressed
        buttonPressTime = now;
        buttonHandled = false;
    } 
    else if (currentState == HIGH && lastButtonState == LOW) {
        // Button released
        uint32_t pressDuration = now - buttonPressTime;
        
        if (pressDuration >= BUTTON_LONG_PRESS_MS) {
            // Long press - toggle WiFi upload mode (future feature)
            displayManager.showMessage("WiFi Toggle\n(Not in v0.1)", 2000);
        } 
        else if (pressDuration >= BUTTON_DEBOUNCE_MS && !buttonHandled) {
            // Short press - cycle screens
            displayManager.cycleScreen();
            buttonHandled = true;
        }
    }
    else if (currentState == LOW && lastButtonState == LOW && !buttonHandled) {
        // Check for long press while holding
        if (now - buttonPressTime >= BUTTON_LONG_PRESS_MS) {
            displayManager.showMessage("WiFi Toggle\n(Not in v0.1)", 2000);
            buttonHandled = true;
        }
    }
    
    lastButtonState = currentState;
}