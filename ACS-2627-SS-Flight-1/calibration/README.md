# Manufacturer sensor sources

Imported December 5, 2026 for the ACS Subscale Flight 1 project.
Files beneath lsm6dsv80x/ and bmp581/ are unmodified manufacturer sources.
SOURCES.json records upstream commits, original paths and verified hashes.

## LSM6DSV80X (STMicroelectronics)

lsm6dsv80x/lsm6dsv80x_reg.c and .h are the official register driver.
The examples/ folder contains ST's polling example and usage notes.

The imported revision exposes these relevant functions.

- lsm6dsv80x_set_xl_self_test
- lsm6dsv80x_set_gy_self_test
- lsm6dsv80x_set_hg_xl_self_test
- lsm6dsv80x_set_xl_offset_mg
- lsm6dsv80x_set_hg_xl_offset_mg

The self-test setters enable the test stimulus. A complete self-test must
capture baseline and stimulated readings, apply the datasheet limits, and
restore normal settings afterward. The offset setters apply supplied
values; they do not measure the required offsets.

This exact-device upstream example set contains no complete stationary
gyro-bias and six-face calibration program. Those measurements still
require a small board-specific calibration procedure.

The imported ST revision uses names such as set_xl_self_test. The older
driver currently under src/ uses names such as xl_self_test_set. Keep each
driver's .c and .h paired and adapt the calling code explicitly before
switching revisions.

Repositories
- https://github.com/STMicroelectronics/lsm6dsv80x-pid
- https://github.com/STMicroelectronics/STMems_Standard_C_drivers

## BMP581 (Bosch Sensortec)

bmp581/bmp5.c, bmp5.h and bmp5_defs.h are the official SensorAPI.
bmp5_selftest.c/.h supply bmp5_selftest_check().
examples/self_test_feature/ demonstrates its use.
examples/read_sensor_data_normal_mode/ demonstrates pressure/temperature
acquisition. examples/common/ contains the manufacturer's interface example
and platform assumptions.

The BMP581 performs its compensation inside the sensor. The API reads the
result and converts its units. A board-specific absolute-pressure reference
check and a session ground-pressure baseline remain separate measurements.
The self-test does not compute those reference offsets.

Repository
- https://github.com/boschsensortec/BMP5_SensorAPI

## Integration status

The driver and Bosch self-test C files passed a Teensy toolchain syntax check.
The examples are manufacturer platform examples and need Teensy SPI/delay
adapters before running on this PCB. They have not been uploaded or hardware
tested here.

This folder is outside PlatformIO's src/ directory. Adding these reference
sources does not compile a second copy of either driver into the baseline
firmware. When building a calibration target later, select one driver version
and connect it to the PCB's existing bus/CS mapping.

Original licenses are included with both source sets.


## Manual mode and numbered displays

The firmware entry point remains calibration.cpp with calibration.h.
Normal startup uses the existing sensor collection and logger. Send c to
enter the calibration display menu. Select 1 for terminal readings, 2 for
the existing sensor_dashboard.exe, or 3 for a planned local website.
Send m or h to return to the menu, or x to resume baseline collection.

Normal log appends pause while calibration mode is active. Selecting a
display reads the existing sensors at 5 Hz (terminal) or 10 Hz (dashboard),
with their current engineering-unit text output. The normal SD log is
still serviced. Returning to baseline resumes the same file if open,
with an uptime gap. Dashboard q still closes that log.

### Laptop menu that launches the existing dashboard

Upload the normal firmware from the inner project directory.

    pio run -e teensy41 -t upload

Close the PlatformIO serial monitor and any existing dashboards, then run
the following in PowerShell.

    & "$env:USERPROFILE\.platformio\penv\Scripts\python.exe" ".\calibration\calibration ui\menu.py" COM4

The launcher enters calibration and displays the numbered choices.
Option 1 shows terminal readings. Press m to return, or x to exit.
Option 2 releases COM4 and runs the existing sensor_dashboard.exe in this
terminal. Its keys 1-3 select IMUs, q closes the SD log, and Esc exits.
After Esc the launcher reopens COM4 and shows the selection menu again.
Option 3 only displays a planned-feature message; no website is started.
Enter x at the menu to return to baseline and exit the launcher.

The launcher uses pyserial from the existing PlatformIO Python environment.
Use the actual COM port if Windows reassigns it. Only one process can own
the serial port at a time.

### Serial-monitor-only use

    pio device monitor -p COM4 -b 115200

Send c, then 1 for readings. Send m to stop the display and reopen the
menu, or x to resume baseline. If selecting 2 here, close the monitor
with Ctrl+C, then run & ".\calibration\calibration ui\sensor_dashboard.exe" COM4. After Esc, reopen the
monitor and send m or x. A Teensy command cannot itself start a Windows
program; menu.py provides that handoff automatically.

This adds display selection only. Bias capture, coefficient fitting,
manufacturer self-tests and coefficient storage remain pending.
The ASCII view is the existing sensor_dashboard.cpp implementation; its
acceleration-based tilt display is intended for stationary bench checks.

## Central launch-pad reference

Option 4 in the device menu and laptop menu prompts for absolute ground
pressure in Pa and ambient/reference temperature in degrees C. For example,
99050 Pa and 18.5 C are valid example inputs; they are not measured defaults.
The input limits are defined in calibration_config.h.

The firmware saves both values to LAUNCHPAD.CFG on the SD card using
calibration_config.cpp. It reloads the record at startup and on entering
calibration mode. It records the Teensy RTC timestamp, or 0 if the clock
date is unset. Refresh the reference at the launch site for each flight.

The config record has these fields.

    ACS_PAD_V1
    pressure_pa=<entered absolute pressure in Pa>
    temperature_c=<entered ambient/reference temperature in C>
    recorded_at_rtc=<RTC seconds, or 0>

A completed temporary file is synced/closed before replacement. The previous
record is retained as LAUNCHPAD.CFG.bak, and loading falls back to that file
if the primary record is missing or invalid. Read/write operations share the
logger's existing SD filesystem object. If saving fails, the terminal reports
failure and does not replace the reference held in RAM.

Firmware can access the loaded record through calibration_config::Get().
Check its valid flag, then read groundPressurePa and groundTemperatureC.
These are stored reference inputs. Applying them to altitude or atmospheric
density calculations is a later integration step. The current sensor reader
continues to supply the original engineering readings.

In the serial monitor, enter c, then 4. Type each numeric answer and press
Enter. Send m at an empty input prompt to cancel or x to return to baseline.
The laptop menu.py performs the same prompt exchange and reports save status.

The following checks were completed in software: full teensy41 build, config
save/load with mocked storage, invalid-value rejection, backup recovery,
failed-write handling, prompt transmission, cancellation and the existing
dashboard port-handoff regressions. Real SD/power-cycle testing is pending.

## Government-weather calculator (laptop option 5)

Run menu.py as documented above and choose 5. Enter an ICAO reporting station
(default KMGC for a nearby observation) and the pad elevation in metres ABOVE
SEA LEVEL. Station selection is manual; KMGC is not automatically verified as
the closest station to your exact field.

weather_tool.py retrieves the latest METAR JSON from NOAA/NWS Aviation Weather
Center. It validates the returned station, timestamp, air temperature in C,
and altimeter setting in hPa. A missing/invalid field or failed connection
returns to the menu without substituting standard or cached weather.

The pressure approximation matches the NWS station-pressure calculator:

    pressure_pa = altimeter_hpa * 100 * ((288 - 0.0065 * elevation_m) / 288) ** 5.2561

The nearby reported altimeter setting is evaluated at the pad elevation.
This is an estimated pad pressure under a standard-atmosphere assumption.
Air temperature is taken at the reporting station. Actual pad conditions
can differ. The tool displays the observation timestamp, age relative to
the laptop clock, raw report, station, elevation, and output units.
It does not impose a freshness cutoff; the operator reviews the report.

After reviewing, answer y to save. The launcher sends the computed Pa and C
values through the existing option-4 firmware prompts and displays the
firmware's actual save result. The saved LAUNCHPAD.CFG holds those two
reference values and the Teensy timestamp. Station metadata and the original
observation are displayed in the terminal; record them with the flight notes.
Declining the save leaves the previous config intact.

The calculator runs on the laptop using standard Python libraries. It requires
internet for the government observation and uses the existing serial link for
saving. No website is created.

Official sources
- https://aviationweather.gov/data/api/
- https://www.weather.gov/epz/wxcalc_stationpressure

Verified with a live NOAA KMGC response, six calculator/validation/confirmation
tests, automatic serial-value transmission tests, and the existing dashboard
handoff regressions. The firmware menu change passed a Teensy syntax check.
An end-to-end real-board/SD test is pending.


## UI file location

The laptop menu, terminal styling, weather calculator and native dashboard
source/executable are grouped under `calibration/calibration ui/`.
Firmware calibration and sensor configuration files stay in `calibration/`.


## Shared runtime calibration data (2026-12-05)

`calibration_data.h` provides one RAM instance through `CalibrationGetData()`.
It contains all three IMU records, all three barometer coefficient records,
and the launch-pad reference used by `calibration_config::Get()`.
The existing launch-pad SD save/load behavior is unchanged.

The axes check retains six accepted face summaries per IMU, latest-attempt
measurements/acceptance, sample counts, sensor temperature when available,
settings pass flags, validated mappings and boot-relative capture timestamps.
These are statistical summaries, not a history of every individual sample.
Starting/restarting option 6 replaces its axes-session records. Merely leaving
the menu does not clear them. Valid axes-check completion automatically saves
`CALIB.CFG`; startup reloads it into RAM. Option 7 saves again and displays status.

Gyro/accelerometer/high-g and barometer coefficient fields are provided for
future fitting procedures. Their validity flags default false; zero biases
and unit scales are defaults, not measured calibrations. No new bias fit or
prediction algorithm is implemented here. A predictor should receive sensor
data after valid bias/scale corrections, axis conversion and state estimation.
Normal IMU readings now apply validated native-frame bias/scale corrections
followed by validated board-frame mappings. The dashboard and CSV use those
same processed values. Axes-check captures stay uncorrected in native XYZ.
Barometer pressure subtracts its measured offset only when that flag is set.

Example runtime access:

```cpp
#include "../calibration/calibration_data.h"
const auto& calibration = CalibrationGetData();
if (calibration.imus[0].axesValidated) {
    // board[j] = axisSign[j] * correctedNative[axisMap[j]]
}
```


## Persistent calibration and battery startup (2026-12-05)

1. Upload the updated firmware and run the laptop menu.
2. Complete option 6. Look for `CALIBRATION SAVED to CALIB.CFG`.
3. Option 7 saves the current sensor records again and shows per-IMU status.
4. Close the normal log with q before disconnecting power. Then reconnect
   battery power with the same SD card installed. No laptop command is needed
   to load saved calibration.
5. On startup the firmware reads CALIB.CFG (or its .bak if necessary), validates
   its schema, current range profile and checksum, and restores sensor records
   into shared RAM. On failure it reports uncalibrated defaults. After USB is
   connected, status is printed again with the normal logger startup report.

The save uses the logger's temporary-file/backup replacement mechanism.
A failed save does not intentionally replace the previous valid file. Save
completion must be observed before removing power. This is SD persistence,
not EEPROM: removing the SD card removes access to saved sensor coefficients.
LAUNCHPAD.CFG remains the independent source of launch-day pressure/temperature.
Sensor calibration can carry between sessions; weather references must be
updated for the actual launch location and conditions.

Stored data include all six accepted face summaries, latest-attempt diagnostics,
counts, temperature summaries, mapping/flags, and coefficient fields for each
IMU and barometer. Captured-at times are milliseconds since the original capture
boot, not current-boot freshness or wall-clock dates. The file stores statistical
summaries, not every individual sample. Format ACS_CAL_V1 uses ordered scalar
text, finite-value checks and an FNV-1a integrity checksum; changes to its field
layout require a new version. Invalid/truncated files are not installed into RAM.

Correction conventions (native sensor coordinates):

- Acceleration: `(measured - bias) * scale`, per axis, then map/sign into board axes.
- Gyro: subtract measured bias and fitted temperature drift, then map/sign.
- Pressure: `measured pressure - pressureOffsetPa`.

A missing correction flag leaves that component uncorrected. Gravity stays in
accelerometer readings. With temperature correction enabled, a missing fresh
sensor temperature invalidates that gyro sample rather than silently applying
an incomplete correction. The quiet calibration reader bypasses user corrections
so calibration is not fitted on top of previous corrections.

Only axis checking currently populates validated results. Gyro-bias capture,
accelerometer fitting, high-g validation and barometer offset capture still need
implementation and bench validation. This persistence change does not establish
apogee-prediction readiness. Existing displayed barometric altitude still uses
its existing standard-atmosphere conversion; launch-relative altitude and the
prediction/state-estimation pipeline remain separate integration work.
