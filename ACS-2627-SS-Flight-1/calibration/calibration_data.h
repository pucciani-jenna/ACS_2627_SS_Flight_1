#pragma once
#include <stdint.h>
#include "calibration_config.h"

// All vector coefficients and captures use native sensor XYZ axes and SI units.
// Apply sensor corrections first, then axisMap/axisSign to enter the board frame.
// Working data live in RAM; CalibrationSave/Load persist sensor records on SD.
// A false validity flag means NOT calibrated.
struct CalibrationCapture {
    float accelMeanMps2[3] = {};
    float accelStdDevMps2[3] = {};
    float gyroMeanRadps[3] = {};
    float gyroRmsRadps = 0;
    float temperatureC = 0;
    uint32_t accelSamples = 0;
    uint32_t gyroSamples = 0;
    uint32_t temperatureSamples = 0;
    uint32_t capturedAtMs = 0;
    bool captured = false;
    bool accepted = false;
};

struct ImuCalibrationData {
    // Face order: +board X, -board X, +board Y, -board Y, +board Z, -board Z UP.
    CalibrationCapture faces[6];
    CalibrationCapture lastAttempt;
    uint8_t lastAttemptFace = 0;
    bool settingsChecked = false;
    bool settingsPassed = false;
    // board[j] = axisSign[j] * native[axisMap[j]]. Ignore until axesValidated.
    uint8_t axisMap[3] = {0, 1, 2};
    int8_t axisSign[3] = {1, 1, 1};
    bool axesValidated = false;
    uint32_t axesCheckedAtMs = 0;

    // Reserved for future capture/fitting procedures. Defaults are not a fit.
    float gyroBiasRadps[3] = {};
    float gyroReferenceTemperatureC = 0;
    float gyroTempBiasSlopeRadpsPerC[3] = {};
    bool gyroCaptured = false;
    bool gyroValidated = false;
    bool gyroTemperatureFitted = false;
    float lowGBiasMps2[3] = {};
    float lowGScale[3] = {1, 1, 1};
    bool lowGFitted = false;
    bool lowGValidated = false;
    float highGBiasMps2[3] = {};
    float highGScale[3] = {1, 1, 1};
    bool highGOffsetChecked = false;
    bool highGValidated = false;
};

struct BarometerCalibrationData {
    float pressureOffsetPa = 0;
    float groundPressurePa = 0;
    float groundTemperatureC = 0;
    bool absoluteOffsetMeasured = false;
    bool groundCaptured = false;
};

struct CalibrationData {
    ImuCalibrationData imus[3];
    BarometerCalibrationData barometers[3];
    calibration_config::LaunchPadReference launchPad;
};

// One shared instance across translation units; no dynamic allocation.
// Calibration writes here. Runtime consumers must check each validity flag.
inline CalibrationData& CalibrationGetData() {
    static CalibrationData data;
    return data;
}
