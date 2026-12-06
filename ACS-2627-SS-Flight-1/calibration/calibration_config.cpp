#include "calibration_config.h"
#include "calibration_data.h"

#include <Arduino.h>
#include <math.h>
#include <stdio.h>
#include <ctype.h>

#include "data_logger.h"

namespace calibration_config {
namespace {
LaunchPadReference& reference = CalibrationGetData().launchPad;

bool parse(const char* text, LaunchPadReference& result) {
    unsigned long timestamp = 0;
    int consumed = 0;
    const int fields = sscanf(text,
        "ACS_PAD_V1\npressure_pa=%f\ntemperature_c=%f\nrecorded_at_rtc=%lu\n%n",
        &result.groundPressurePa, &result.groundTemperatureC, &timestamp, &consumed);
    if (fields != 3 || consumed == 0 || text[consumed] != '\0' ||
        !isfinite(result.groundPressurePa) || !isfinite(result.groundTemperatureC) ||
        result.groundPressurePa < kMinPressurePa || result.groundPressurePa > kMaxPressurePa ||
        result.groundTemperatureC < kMinTemperatureC || result.groundTemperatureC > kMaxTemperatureC)
        return false;
    result.recordedAtRtc = timestamp;
    result.valid = true;
    return true;
}
}

bool Load() {
    reference = LaunchPadReference{};
    char text[192];
    LaunchPadReference candidate;
    if ((DataLoggerReadTextFile(kFilename, text, sizeof(text)) && parse(text, candidate)) ||
        (DataLoggerReadTextFile("LAUNCHPAD.CFG.bak", text, sizeof(text)) && parse(text, candidate))) {
        reference = candidate;
        return true;
    }
    return false;
}

bool Save(float groundPressurePa, float groundTemperatureC) {
    if (!isfinite(groundPressurePa) || !isfinite(groundTemperatureC) ||
        groundPressurePa < kMinPressurePa || groundPressurePa > kMaxPressurePa ||
        groundTemperatureC < kMinTemperatureC || groundTemperatureC > kMaxTemperatureC)
        return false;

    const uint32_t now = Teensy3Clock.get();
    const uint32_t timestamp = now >= 1577836800UL ? now : 0;
    char text[192];
    const int length = snprintf(text, sizeof(text),
        "ACS_PAD_V1\npressure_pa=%.6f\ntemperature_c=%.6f\nrecorded_at_rtc=%lu\n",
        groundPressurePa, groundTemperatureC, static_cast<unsigned long>(timestamp));
    if (length < 0 || static_cast<size_t>(length) >= sizeof(text) ||
        !DataLoggerWriteTextFile(kFilename, text))
        return false;

    reference = {groundPressurePa, groundTemperatureC, timestamp, true};
    return true;
}

const LaunchPadReference& Get() {
    return reference;
}
}
