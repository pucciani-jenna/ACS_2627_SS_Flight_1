#include "axes_check.h"
#include "axes_check_math.h"
#include "calibration_data.h"
#include "calibration_storage.h"
#include "../src/lsm6dsv80.h"
#include "data_logger.h"
#include <Arduino.h>

namespace {
unsigned pose=0;
bool collecting=false, settingsOk=false;
uint32_t started=0;
struct Capture {
    unsigned count=0, gyroCount=0, temperatureCount=0;
    float mean[3]{}, m2[3]{}, gyroMean[3]{}, gyroSquared=0, temperatureMean=0;
};
Capture captures[3];
int axes[3][3], signs[3][3];
const char* poses[]={"+X", "-X", "+Y", "-Y", "+Z", "-Z"};
void prompt() {
    if (pose<6) {
        Serial.printf("\nSTEP %u/6: point the board's %s arrow straight UP.\n", pose+1, poses[pose]);
        Serial.println("Support the board securely. Hold still, then send c.");
    }
    Serial.println("[c] Capture  [r] Restart/settings  [m] Menu  [x] Baseline");
    Serial.println("AXES_CHECK>");
}
void finish() {
    collecting=false;
    bool accepted=true;
    int measuredAxis[3]{}, measuredSign[3]{};
    for (unsigned i=0;i<3;++i) {
        auto& v=captures[i];
        const int axis=axes_check::dominantAxis(v.mean);
        float scatter=0;
        if (v.count>1) for (unsigned j=0;j<3;++j) scatter+=v.m2[j]/(v.count-1);
        const float rms=sqrtf(scatter);
        const float gyroRms=v.gyroCount ? sqrtf(v.gyroSquared/v.gyroCount) : 999;
        bool ok=v.count>=100 && v.gyroCount>=100 && axis>=0 && rms<0.35f && gyroRms<0.15f;
        const int sign=axis>=0 && v.mean[axis]<0 ? -1 : 1;
        if (pose%2 && (axis!=axes[i][pose/2] || sign!=-signs[i][pose/2])) ok=false;
        Serial.printf("IMU%u %s | N=%u gyroN=%u | accel [%.3f %.3f %.3f] m/s^2\n",
            i+1, ok ? "PASS" : "RETRY", v.count, v.gyroCount, v.mean[0],v.mean[1],v.mean[2]);
        Serial.printf("  Accel scatter %.3f m/s^2 | gyro RMS %.4f rad/s\n", rms, gyroRms);
        auto& imu=CalibrationGetData().imus[i];
        CalibrationCapture record{};
        for (unsigned j=0;j<3;++j) {
            record.accelMeanMps2[j]=v.mean[j];
            record.accelStdDevMps2[j]=v.count>1 ? sqrtf(v.m2[j]/(v.count-1)) : 0;
            record.gyroMeanRadps[j]=v.gyroMean[j];
        }
        record.gyroRmsRadps=gyroRms;
        record.temperatureC=v.temperatureMean;
        record.accelSamples=v.count;
        record.gyroSamples=v.gyroCount;
        record.temperatureSamples=v.temperatureCount;
        record.capturedAtMs=millis();
        record.captured=true;
        record.accepted=ok;
        imu.lastAttempt=record;
        imu.lastAttemptFace=pose;
        accepted &= ok;
        measuredAxis[i]=axis; measuredSign[i]=sign;
    }
    if (accepted) {
        // Commit all three face captures together only when the pose passes.
        for (unsigned i=0;i<3;++i)
            CalibrationGetData().imus[i].faces[pose]=CalibrationGetData().imus[i].lastAttempt;
        if (pose%2==0) for (unsigned i=0;i<3;++i) {
            axes[i][pose/2]=measuredAxis[i]; signs[i][pose/2]=measuredSign[i];
        }
        ++pose;
        if (pose==6) {
            Serial.println("\nBOARD AXES expressed in each IMU's native axes:");
            for (unsigned i=0;i<3;++i) {
                const bool ok=axes_check::rightHanded(axes[i], signs[i]);
                auto& imu=CalibrationGetData().imus[i];
                imu.axesValidated=ok;
                imu.axesCheckedAtMs=millis();
                if (ok) for (unsigned j=0;j<3;++j) {
                    imu.axisMap[j]=axes[i][j];
                    imu.axisSign[j]=signs[i][j];
                }
                Serial.printf("IMU%u: board X=%c%c  Y=%c%c  Z=%c%c | %s\n",i+1,
                    signs[i][0]>0?'+':'-', 'X'+axes[i][0],
                    signs[i][1]>0?'+':'-', 'X'+axes[i][1],
                    signs[i][2]>0?'+':'-', 'X'+axes[i][2],
                    ok ? "PASS" : "FAIL - repeated axis or left-handed board labels");
            }
            bool allValid=true;
            for(const auto& imu:CalibrationGetData().imus)allValid &= imu.axesValidated;
            if(allValid)Serial.println(CalibrationSave() ?
                "CALIBRATION SAVED to CALIB.CFG. Restored automatically on next boot." :
                "CALIBRATION SAVE FAILED. Results are RAM-only. Check SD and retry save from menu 7.");
            else Serial.println("Mapping validation failed. Previous SD calibration was not replaced.");
            Serial.println("Valid mappings apply to normal readings; calibration captures remain native XYZ.");
            Serial.println("Bias/scale fitting, gyro rotations, high-g and barometers remain unchecked.");
        }
    } else Serial.println("Pose rejected. Reposition/hold still and retry this same step.");
    prompt();
}
}
void AxesCheckBegin() {
    pose=0; collecting=false; settingsOk=true;
    // Restart only the axes session. Existing coefficient fields are separate.
    for (auto& imu:CalibrationGetData().imus) {
        for (auto& face:imu.faces) face=CalibrationCapture{};
        imu.lastAttempt=CalibrationCapture{};
        imu.lastAttemptFace=0;
        imu.axesValidated=false;
        imu.axesCheckedAtMs=0;
    }
    for (unsigned i=0;i<3;++i) for (unsigned j=0;j<3;++j) { axes[i][j]=-1; signs[i][j]=0; }
    Serial.println("\n+--------------------------------------------------------------------+");
    Serial.println("| NDRT | ΑΚΣ | AXES AND SETTINGS CHECK                               |");
    Serial.println("+--------------------------------------------------------------------+");
    Serial.println("Expected: low-g +/-2 g, gyro +/-250 deg/s, both 120 Hz, high performance.");
    Serial.println("Readback codes are followed by expected codes in parentheses.");
    for (unsigned i=0;i<3;++i) {
        auto& imu=CalibrationGetData().imus[i];
        imu.settingsChecked=true;
        imu.settingsPassed=PrintImuSettings(i);
        settingsOk=imu.settingsPassed && settingsOk;
    }
    Serial.println("High-g is OFF in current firmware. This is a bench check, not flight approval.");
    Serial.println("Define/mark a RIGHT-HANDED board X,Y,Z frame first (X cross Y = Z).");
    Serial.println("At rest, an upward-pointing accelerometer axis reads about +9.80665 m/s^2.");
    Serial.println("Each capture waits 1 s, then averages 2 s of new samples from all IMUs.");
    Serial.println("Bench limits: 100 samples/channel, dominant 1g +/-1.5, cross-axis <2 m/s^2,");
    Serial.println("accel scatter <0.35 m/s^2, gyro RMS <0.15 rad/s. No bias is subtracted.");
    if (!settingsOk) Serial.println("SETTINGS FAILED. Capture blocked. Fix wiring/settings, then r to recheck.");
    prompt();
}
void AxesCheckCommand(int command) {
    if (command=='r') AxesCheckBegin();
    else if (command=='c' && !collecting && pose<6) {
        if (!settingsOk) { Serial.println("Capture blocked by settings failure."); prompt(); return; }
        for (auto& v:captures) v=Capture{};
        started=millis(); collecting=true;
        Serial.println("Settling 1 s, then sampling 2 s. Keep still...");
    } else if (command=='c' && pose>=6) {
        Serial.println("Check already complete. Send r to restart or m for menu.");
        prompt();
    }
}
void AxesCheckService() {
    if (!collecting) return;
    const uint32_t elapsed=millis()-started;
    if (elapsed>=3000) { finish(); return; }
    for (unsigned i=0;i<3;++i) {
        ImuReading reading{};
        ReadFreshImu(i,reading); // Drain stale outputs during the settling interval too.
        if (elapsed<1000) continue;
        auto& v=captures[i];
        if (reading.lowG.fresh) {
            const float a[]={reading.lowG.x,reading.lowG.y,reading.lowG.z};
            ++v.count;
            for (unsigned j=0;j<3;++j) {
                const float delta=a[j]-v.mean[j];
                v.mean[j]+=delta/v.count;
                v.m2[j]+=delta*(a[j]-v.mean[j]);
            }
        }
        if (reading.temperatureFresh) {
            ++v.temperatureCount;
            v.temperatureMean+=(reading.temperatureC-v.temperatureMean)/v.temperatureCount;
        }
        if (reading.gyro.fresh) {
            ++v.gyroCount;
            const float g[]={reading.gyro.x,reading.gyro.y,reading.gyro.z};
            for (unsigned j=0;j<3;++j) v.gyroMean[j]+=(g[j]-v.gyroMean[j])/v.gyroCount;
            v.gyroSquared+=reading.gyro.x*reading.gyro.x+reading.gyro.y*reading.gyro.y+reading.gyro.z*reading.gyro.z;
        }
    }
}
