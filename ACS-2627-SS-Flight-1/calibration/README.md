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

    & "$env:USERPROFILE\.platformio\penv\Scripts\python.exe" .\calibration\menu.py COM4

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
with Ctrl+C, then run .\sensor_dashboard.exe COM4. After Esc, reopen the
monitor and send m or x. A Teensy command cannot itself start a Windows
program; menu.py provides that handoff automatically.

This adds display selection only. Bias capture, coefficient fitting,
manufacturer self-tests and coefficient storage remain pending.
The ASCII view is the existing sensor_dashboard.cpp implementation; its
acceleration-based tilt display is intended for stationary bench checks.
