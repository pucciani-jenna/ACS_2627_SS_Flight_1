#include "calibration.h"

#include <Arduino.h>
#include "../src/bmp581.h"
#include "../src/lsm6dsv80.h"
#include "data_logger.h"

namespace {
enum class Display { Menu, Terminal, Dashboard };
bool calibrationActive = false;
Display display = Display::Menu;
uint32_t lastReadMs = 0;

void printMenu() {
    Serial.println("\nCalibration display menu");
    Serial.println("1 - Terminal sensor readings");
    Serial.println("2 - Existing sensor_dashboard ASCII board view (laptop)");
    Serial.println("3 - Local website (planned)");
    Serial.println("m/h - Back to this menu");
    Serial.println("x - Return to baseline collection");
    Serial.println("Calibration display only; coefficient capture will be added later.");
}

void handleCommand(int command) {
    switch (command) {
        case '1':
            display = Display::Terminal;
            Serial.println("Terminal readings. Send m for menu or x for baseline.");
            break;
        case '2':
            display = Display::Dashboard;
            Serial.println("Streaming for sensor_dashboard.exe.");
            Serial.println("With a serial monitor: close it, then run .\\sensor_dashboard.exe COM4.");
            Serial.println("With menu.py: the launcher handles the port handoff.");
            Serial.println("Esc exits the dashboard. Send m to return to the device menu.");
            break;
        case '3':
            display = Display::Menu;
            Serial.println("Option 3: local website is planned and is not implemented.");
            printMenu();
            break;
        case 'c':
        case 'm':
        case 'h':
            display = Display::Menu;
            printMenu();
            break;
        case 'x':
            CalibrationEnd();
            break;
        case 'q':
            // Preserve the existing dashboard's close-SD-log shortcut.
            if (DataLoggerIsInitialized()) {
                Serial.println(DataLoggerClose() ? "SD log closed" : "SD log close failed");
            } else {
                Serial.println("No SD log is open");
            }
            break;
        case '\r':
        case '\n':
        case ' ':
            break;
        default:
            Serial.println("Select 1, 2, 3, m, or x.");
            break;
    }
}
}

void CalibrationBegin() {
    if (calibrationActive) return;
    calibrationActive = true;
    display = Display::Menu;
    lastReadMs = millis();
    printMenu();
}

void CalibrationEnd() {
    calibrationActive = false;
    display = Display::Menu;
    Serial.println("Baseline collection resumed in the same SD log if it is still open.");
}

bool CalibrationIsActive() {
    return calibrationActive;
}

void CalibrationService() {
    if (!calibrationActive) return;
    for (unsigned bytes = 0; bytes < 32 && calibrationActive && Serial.available(); ++bytes) {
        handleCommand(Serial.read());
    }
    if (!calibrationActive || display == Display::Menu) return;

    const uint32_t intervalMs = display == Display::Terminal ? 200 : 100;
    const uint32_t nowMs = millis();
    if (nowMs - lastReadMs < intervalMs) return;
    lastReadMs = nowMs;

    // Use the existing reader text format parsed by sensor_dashboard.cpp.
    // These are display samples; the baseline log remains paused.
    LoggedTelemetrySample sample{};
    useIMU(sample);
    useAltimeter(sample);
}
