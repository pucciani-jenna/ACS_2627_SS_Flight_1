#include "calibration.h"
#include "calibration_storage.h"
#include "axes_check.h"

#include <Arduino.h>
#include <stdlib.h>
#include <math.h>
#include <ctype.h>
#include "calibration_config.h"
#include "../src/bmp581.h"
#include "../src/lsm6dsv80.h"
#include "data_logger.h"

namespace {
enum class Display { Menu, Terminal, Dashboard, AxesCheck };
bool calibrationActive = false;
Display display = Display::Menu;
uint32_t lastReadMs = 0;
enum class PadInput { None, Pressure, Temperature };
PadInput padInput = PadInput::None;
char inputLine[40] = {};
size_t inputLength = 0;
bool inputOverflow = false;
float pendingPressurePa = 0;

void printPadReference() {
    const auto& pad = calibration_config::Get();
    if (!pad.valid) {
        Serial.println("No saved launch-pad reference.");
        return;
    }
    Serial.printf("Saved ground pressure: %.3f Pa; ground temperature: %.3f C\n",
                  pad.groundPressurePa, pad.groundTemperatureC);
    Serial.printf("Reference RTC timestamp: %lu (0 means clock unset).\n",
                  static_cast<unsigned long>(pad.recordedAtRtc));
}

void pressurePrompt() {
    Serial.println("+--------------------------------------------------------------------+");
    Serial.println("|                  NOTRE DAME ROCKETRY TEAM (NDRT)                   |");
    Serial.println("|                   ΑΚΣ  |  Apogee Controls System                   |");
    Serial.println("+--------------------------------------------------------------------+");
    Serial.println("|                 LAUNCH-PAD REFERENCE | STEP 1 OF 2                 |");
    Serial.println("+--------------------------------------------------------------------+");
    Serial.println("| ABSOLUTE GROUND PRESSURE [Pa]                                      |");
    Serial.println("| Example  99050 Pa = 990.50 hPa                                     |");
    Serial.println("| Use station pressure at pad elevation.                             |");
    Serial.println("| [m] Cancel    [x] Resume baseline                                  |");
    Serial.println("+--------------------------------------------------------------------+");
    Serial.println("PAD_PRESSURE>");
}

void temperaturePrompt() {
    Serial.println("+--------------------------------------------------------------------+");
    Serial.println("|                  NOTRE DAME ROCKETRY TEAM (NDRT)                   |");
    Serial.println("|                   ΑΚΣ  |  Apogee Controls System                   |");
    Serial.println("+--------------------------------------------------------------------+");
    Serial.println("|                 LAUNCH-PAD REFERENCE | STEP 2 OF 2                 |");
    Serial.println("+--------------------------------------------------------------------+");
    Serial.println("| AMBIENT / REFERENCE TEMPERATURE [degrees C]                        |");
    Serial.println("| Example  18.5                                                      |");
    Serial.println("| [m] Cancel    [x] Resume baseline                                  |");
    Serial.println("+--------------------------------------------------------------------+");
    Serial.println("PAD_TEMPERATURE>");
}


void printMenu() {
    // This marker is also the laptop launcher's handshake.
    Serial.println("\nCalibration display menu");
    Serial.println("+--------------------------------------------------------------------+");
    Serial.println("|                  NOTRE DAME ROCKETRY TEAM (NDRT)                   |");
    Serial.println("|                   ΑΚΣ  |  Apogee Controls System                   |");
    Serial.println("+--------------------------------------------------------------------+");
    Serial.println("|                        CALIBRATION CONTROL                         |");
    Serial.println("+--------------------------------------------------------------------+");
    Serial.println("| DISPLAYS                                                           |");
    Serial.println("|   [1]  Live terminal sensor readings                               |");
    Serial.println("|   [2]  Existing sensor dashboard - X-Y / Y-Z circles               |");
    Serial.println("|   [3]  Local website                                     PLANNED   |");
    Serial.println("|                                                                    |");
    Serial.println("| LAUNCH-PAD REFERENCE                                               |");
    Serial.println("|   [4]  Enter pressure and temperature manually                     |");
    Serial.println("|   [5]  Government-weather calculator (laptop menu.py)              |");
    Serial.println("|                                                                    |");
    Serial.println("| SENSOR CHECKS                                                      |");
    Serial.println("|   [6]  Check IMU axes and settings                                  |");
    Serial.println("|   [7]  Save calibration and show status                             |");
    Serial.println("|                                                                    |");
    Serial.println("|   [m/h] Menu / help       [x] Resume baseline collection           |");
    Serial.println("+--------------------------------------------------------------------+");
    Serial.println();
}


void handlePadInput(int command) {
    if (inputLength == 0 && (command == 'm' || command == 'x')) {
        padInput = PadInput::None;
        inputOverflow = false;
        Serial.println("PAD_CONFIG CANCELLED");
        if (command == 'x') CalibrationEnd();
        else printMenu();
        return;
    }
    if (command == '\r' || command == '\n') {
        if (inputLength == 0 && !inputOverflow) return;
        inputLine[inputLength] = 0;
        char* end;
        const float value = strtof(inputLine, &end);
        while (isspace(static_cast<unsigned char>(*end))) ++end;
        const bool pressure = padInput == PadInput::Pressure;
        const float minimum = pressure ? calibration_config::kMinPressurePa : calibration_config::kMinTemperatureC;
        const float maximum = pressure ? calibration_config::kMaxPressurePa : calibration_config::kMaxTemperatureC;
        const bool valid = !inputOverflow && end != inputLine && *end == 0 &&
                           isfinite(value) && value >= minimum && value <= maximum;
        inputLength = 0;
        inputOverflow = false;
        if (!valid) {
            Serial.printf("Enter a number between %.1f and %.1f.\n", minimum, maximum);
            if (pressure) pressurePrompt(); else temperaturePrompt();
            return;
        }
        if (pressure) {
            pendingPressurePa = value;
            padInput = PadInput::Temperature;
            temperaturePrompt();
        } else {
            const bool saved = calibration_config::Save(pendingPressurePa, value);
            padInput = PadInput::None;
            Serial.println(saved ? "PAD_CONFIG SAVED to LAUNCHPAD.CFG" :
                                   "PAD_CONFIG FAILED: check SD card. Reference was not updated in RAM.");
            printPadReference();
            printMenu();
        }
    } else if (command == '\b' || command == 127) {
        if (inputLength) --inputLength;
    } else if (command >= 32 && command < 127) {
        if (inputLength < sizeof(inputLine)-1) inputLine[inputLength++] = static_cast<char>(command);
        else inputOverflow = true;
    }
}

void handleCommand(int command) {
    switch (command) {
        case '7':
            display = Display::Menu;
            Serial.println(CalibrationSave() ? "CALIBRATION SAVED to CALIB.CFG" : "CALIBRATION SAVE FAILED - check SD card");
            CalibrationPrintStatus();
            Serial.println("CALIBRATION_STATUS END");
            break;
        case '6':
            display = Display::AxesCheck;
            AxesCheckBegin();
            break;
        case '1':
            display = Display::Terminal;
            Serial.println("Terminal readings. Send m for menu or x for baseline.");
            break;
        case '2':
            display = Display::Dashboard;
            Serial.println("Streaming for sensor_dashboard.exe.");
            Serial.println("With a serial monitor: close it, then run the dashboard in calibration/calibration ui/.");
            Serial.println("With menu.py: the launcher handles the port handoff.");
            Serial.println("Esc exits the dashboard. Send m to return to the device menu.");
            break;
        case '3':
            display = Display::Menu;
            Serial.println("Option 3: local website is planned and is not implemented.");
            printMenu();
            break;
        case '5':
            display = Display::Menu;
            Serial.println("Run menu.py in calibration/calibration ui/ and choose 5 for NOAA data.");
            Serial.println("The laptop previews the estimate and can save it through option 4.");
            break;
        case '4':
            display = Display::Menu;
            printPadReference();
            padInput = PadInput::Pressure;
            inputLength = 0;
            inputOverflow = false;
            pressurePrompt();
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
            Serial.println("Select 1, 2, 3, 4, 5, 6, 7, m, or x.");
            break;
    }
}
}

void CalibrationBegin() {
    if (calibrationActive) return;
    calibrationActive = true;
    display = Display::Menu;
    lastReadMs = millis();
    padInput = PadInput::None;
    inputLength = 0;
    inputOverflow = false;
    calibration_config::Load();
    printMenu();
}

void CalibrationEnd() {
    calibrationActive = false;
    padInput = PadInput::None;
    inputLength = 0;
    display = Display::Menu;
    Serial.println("Baseline collection resumed in the same SD log if it is still open.");
}

bool CalibrationIsActive() {
    return calibrationActive;
}

void CalibrationService() {
    if (!calibrationActive) return;
    for (unsigned bytes = 0; bytes < 32 && calibrationActive && Serial.available(); ++bytes) {
        const int command = Serial.read();
        if (display == Display::AxesCheck) {
            if (command == 'm' || command == 'h') {
                display = Display::Menu;
                Serial.println("AXES_CHECK MENU");
                printMenu();
            } else if (command == 'x') {
                Serial.println("AXES_CHECK EXIT");
                CalibrationEnd();
            } else AxesCheckCommand(command);
        }
        else if (padInput != PadInput::None) handlePadInput(command);
        else handleCommand(command);
    }
    if (!calibrationActive || display == Display::Menu) return;
    if (display == Display::AxesCheck) { AxesCheckService(); return; }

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
