#pragma once
#include <math.h>
namespace axes_check {
// Deliberately broad bench limits, not sensor calibration accuracy requirements.
inline int dominantAxis(const float mean[3]) {
    int axis=0;
    for (int j=1;j<3;++j) if (fabsf(mean[j]) > fabsf(mean[axis])) axis=j;
    if (!isfinite(mean[axis]) || fabsf(fabsf(mean[axis])-9.80665f)>1.5f) return -1;
    for (int j=0;j<3;++j)
        if (!isfinite(mean[j]) || (j!=axis && fabsf(mean[j])>2.0f)) return -1;
    return axis;
}
inline bool rightHanded(const int axis[3], const int sign[3]) {
    for (int j=0;j<3;++j) if (axis[j]<0 || axis[j]>2 || (sign[j]!=1 && sign[j]!=-1)) return false;
    if (axis[0]==axis[1] || axis[0]==axis[2] || axis[1]==axis[2]) return false;
    int inversions=(axis[0]>axis[1])+(axis[0]>axis[2])+(axis[1]>axis[2]);
    return (inversions%2 ? -1 : 1)*sign[0]*sign[1]*sign[2] == 1;
}
}
