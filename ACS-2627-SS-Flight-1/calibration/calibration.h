#pragma once

// Manual mode entry point. Call after syncing pending normal log data.
void CalibrationBegin();
void CalibrationService();
void CalibrationEnd();
bool CalibrationIsActive();
