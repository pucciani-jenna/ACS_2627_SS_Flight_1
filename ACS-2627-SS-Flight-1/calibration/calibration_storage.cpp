#include "calibration_storage.h"
#include "calibration_data.h"
#include "axes_check_math.h"
#include "data_logger.h"
#include <Arduino.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <math.h>

namespace {
constexpr char kHeader[]="ACS_CAL_V1_LSM6DSV80Xx3_BMP581x3_FS2_GY250\n";
constexpr char kFilename[]="CALIB.CFG";
// Sequential scalar text format, independent of C++ struct padding.
// Change the version before changing field order in visit().
char text[12288];
struct Archive {
    bool loading, ok=true;
    size_t pos=sizeof(kHeader)-1;
    void number(float& v) {
        if (!ok) return;
        if (loading) {
            char* end=nullptr; errno=0;
            v=strtof(text+pos,&end);
            if (end==text+pos || *end!='\n' || errno || !isfinite(v)) {ok=false;return;}
            pos=end-text+1;
        } else {
            if (!isfinite(v)) {ok=false;return;}
            append("%.9g\n",static_cast<double>(v));
        }
    }
    void number(uint32_t& v) {
        if (!ok) return;
        if (loading) {
            if (text[pos]<'0' || text[pos]>'9') {ok=false;return;}
            char* end=nullptr; errno=0;
            unsigned long value=strtoul(text+pos,&end,10);
            if (end==text+pos || *end!='\n' || errno || value>UINT32_MAX) {ok=false;return;}
            v=static_cast<uint32_t>(value); pos=end-text+1;
        } else append("%lu\n",static_cast<unsigned long>(v));
    }
    void number(bool& v) {
        uint32_t value=v?1:0;number(value);
        if (value>1) ok=false;
        if (loading && ok) v=value!=0;
    }
    void number(uint8_t& v) {
        uint32_t value=v;number(value);if(value>255)ok=false;
        if(loading && ok)v=static_cast<uint8_t>(value);
    }
    void sign(int8_t& v) {
        bool negative=v<0;number(negative);
        if(loading && ok)v=negative?-1:1;
        if(v!=1 && v!=-1)ok=false;
    }
    void vector(float (&v)[3]) {for(auto& x:v)number(x);}
    template<class T> void append(const char* format,T v) {
        const int count=snprintf(text+pos,sizeof(text)-pos,format,v);
        if(count<0 || static_cast<size_t>(count)>=sizeof(text)-pos)ok=false;
        else pos+=count;
    }
};
void capture(Archive& a,CalibrationCapture& c) {
    a.vector(c.accelMeanMps2);a.vector(c.accelStdDevMps2);a.vector(c.gyroMeanRadps);
    a.number(c.gyroRmsRadps);a.number(c.temperatureC);
    a.number(c.accelSamples);a.number(c.gyroSamples);a.number(c.temperatureSamples);
    a.number(c.capturedAtMs);a.number(c.captured);a.number(c.accepted);
}
void visit(Archive& a,CalibrationData& d) {
    for(auto& i:d.imus) {
        for(auto& c:i.faces)capture(a,c);
        capture(a,i.lastAttempt);a.number(i.lastAttemptFace);
        a.number(i.settingsChecked);a.number(i.settingsPassed);
        for(auto& x:i.axisMap)a.number(x);
        for(auto& x:i.axisSign)a.sign(x);
        a.number(i.axesValidated);a.number(i.axesCheckedAtMs);
        a.vector(i.gyroBiasRadps);a.number(i.gyroReferenceTemperatureC);
        a.vector(i.gyroTempBiasSlopeRadpsPerC);a.number(i.gyroCaptured);
        a.number(i.gyroValidated);a.number(i.gyroTemperatureFitted);
        a.vector(i.lowGBiasMps2);a.vector(i.lowGScale);a.number(i.lowGFitted);a.number(i.lowGValidated);
        a.vector(i.highGBiasMps2);a.vector(i.highGScale);a.number(i.highGOffsetChecked);a.number(i.highGValidated);
    }
    for(auto& b:d.barometers) {
        a.number(b.pressureOffsetPa);a.number(b.groundPressurePa);a.number(b.groundTemperatureC);
        a.number(b.absoluteOffsetMeasured);a.number(b.groundCaptured);
    }
}
bool valid(const CalibrationData& d) {
    for(const auto& i:d.imus) {
        if(i.lastAttemptFace>5 || (i.settingsPassed && !i.settingsChecked) ||
           (i.gyroValidated && !i.gyroCaptured) || (i.lowGValidated && !i.lowGFitted) ||
           (i.highGValidated && !i.highGOffsetChecked))return false;
        int axes[3],signs[3];
        for(unsigned j=0;j<3;++j) {
            axes[j]=i.axisMap[j];signs[j]=i.axisSign[j];
            if(i.lowGScale[j]<=0 || i.lowGScale[j]>10 || i.highGScale[j]<=0 || i.highGScale[j]>10)return false;
        }
        if(i.axesValidated && (!i.settingsPassed || !axes_check::rightHanded(axes,signs)))return false;
    }
    return true;
}
uint32_t checksum(size_t length) {
    uint32_t hash=2166136261UL;
    for(size_t n=0;n<length;++n) {hash^=static_cast<uint8_t>(text[n]);hash*=16777619UL;}
    return hash;
}
bool decode(CalibrationData& candidate) {
    if(strncmp(text,kHeader,sizeof(kHeader)-1)!=0)return false;
    Archive a{true};visit(a,candidate);
    if(!a.ok || !valid(candidate))return false;
    char expected[32];snprintf(expected,sizeof(expected),"checksum=%08lx\n",static_cast<unsigned long>(checksum(a.pos)));
    return strcmp(text+a.pos,expected)==0;
}
}

bool CalibrationSave() {
    CalibrationData snapshot=CalibrationGetData();
    if(!valid(snapshot))return false;
    memcpy(text,kHeader,sizeof(kHeader));
    Archive a{false};visit(a,snapshot);
    if(!a.ok)return false;
    const uint32_t hash=checksum(a.pos);
    const int count=snprintf(text+a.pos,sizeof(text)-a.pos,"checksum=%08lx\n",static_cast<unsigned long>(hash));
    if(count<0 || static_cast<size_t>(count)>=sizeof(text)-a.pos)return false;
    return DataLoggerWriteTextFile(kFilename,text);
}
bool CalibrationLoad() {
    CalibrationData candidate{};
    bool loaded=DataLoggerReadTextFile(kFilename,text,sizeof(text)) && decode(candidate);
    if(!loaded) {
        candidate=CalibrationData{};
        loaded=DataLoggerReadTextFile("CALIB.CFG.bak",text,sizeof(text)) && decode(candidate);
    }
    if(!loaded)return false;
    // Launch-pad reference is owned by LAUNCHPAD.CFG, not this snapshot.
    candidate.launchPad=CalibrationGetData().launchPad;
    CalibrationGetData()=candidate;
    return true;
}
void CalibrationPrintStatus() {
    Serial.println("CALIBRATION STATUS | NDRT | Alpha Kappa Sigma");
    for(unsigned n=0;n<3;++n) {
        const auto& i=CalibrationGetData().imus[n];
        Serial.printf("IMU%u: axes=%s gyro-bias=%s accel-fit=%s high-g=%s\n",n+1,
            i.axesValidated?"VALID":"MISSING",i.gyroValidated?"VALID":"MISSING",
            i.lowGValidated?"VALID":"MISSING",i.highGValidated?"VALID":"MISSING");
    }
    Serial.println("Validated corrections applied in normal readings. Missing steps remain uncorrected.");
    Serial.println("Status flags do not establish apogee-prediction or flight readiness.");
}
