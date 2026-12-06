#pragma once

#include <stdint.h>


namespace calibration_config {
constexpr const char* kFilename = "LAUNCHPAD.CFG";
constexpr float kMinPressurePa = 30000.0f;
constexpr float kMaxPressurePa = 125000.0f;
constexpr float kMinTemperatureC = -60.0f;
constexpr float kMaxTemperatureC = 80.0f;

struct LaunchPadReference {
    float groundPressurePa = 0;
    float groundTemperatureC = 0;
    uint32_t recordedAtRtc = 0;  
    bool valid = false;
};

bool Load();
bool Save(float groundPressurePa, float groundTemperatureC);
const LaunchPadReference& Get();
}
