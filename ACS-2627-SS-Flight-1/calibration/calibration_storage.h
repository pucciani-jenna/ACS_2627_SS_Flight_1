#pragma once
// SD snapshot of sensor calibration. The launch-pad reference keeps its own file.
bool CalibrationSave();
bool CalibrationLoad(); // On failure, leave current RAM unchanged.
void CalibrationPrintStatus();
