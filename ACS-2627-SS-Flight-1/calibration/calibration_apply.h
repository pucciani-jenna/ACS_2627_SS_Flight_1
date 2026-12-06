#pragma once
#include "calibration_data.h"
#include "data_logger.h"

// Inputs are engineering units in native sensor XYZ. Gravity is NOT subtracted.
inline void CalibrationApplyImu(unsigned index,ImuReading& r) {
    if(index>=3)return;
    const auto& c=CalibrationGetData().imus[index];
    auto convert=[&](VectorReading& v,const float bias[3],const float scale[3],bool corrected) {
        if(!v.fresh)return;
        float xyz[]={v.x,v.y,v.z};
        if(corrected)for(unsigned j=0;j<3;++j)xyz[j]=(xyz[j]-bias[j])*scale[j];
        float out[]={xyz[0],xyz[1],xyz[2]};
        if(c.axesValidated)for(unsigned j=0;j<3;++j)out[j]=c.axisSign[j]*xyz[c.axisMap[j]];
        v.x=out[0];v.y=out[1];v.z=out[2];
    };
    convert(r.lowG,c.lowGBiasMps2,c.lowGScale,c.lowGValidated);
    convert(r.highG,c.highGBiasMps2,c.highGScale,c.highGValidated);
    float bias[]={c.gyroBiasRadps[0],c.gyroBiasRadps[1],c.gyroBiasRadps[2]};
    if(c.gyroValidated && c.gyroTemperatureFitted) {
        // Without a fresh temperature, do not present an incompletely corrected rate as fresh.
        if(!r.temperatureFresh)r.gyro.fresh=false;
        else for(unsigned j=0;j<3;++j)
            bias[j]+=c.gyroTempBiasSlopeRadpsPerC[j]*(r.temperatureC-c.gyroReferenceTemperatureC);
    }
    const float unit[]={1,1,1};
    convert(r.gyro,bias,unit,c.gyroValidated);
}
