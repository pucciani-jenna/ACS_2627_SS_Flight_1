NDRT | Alpha Kappa Sigma | Axes and settings check
Added 2026-12-05

Upload the teensy41 firmware. From the repository root run:
  python "calibration/calibration ui/menu.py" COM4
Choose 6. Alternatively use a 115200-baud serial monitor, send c then 6.
Only one program can own COM4 at a time.

Mark a right-handed board frame before starting (X cross Y = Z).
The labels refer to the whole PCB, not each sensor's individual axes.
Follow +X, -X, +Y, -Y, +Z, -Z UP instructions. Support the board
securely, press c, and keep still for the full 3-second capture.
A rejected pose is repeated. r restarts, m returns to menu, x resumes baseline.

All three IMUs are checked together. Expected current settings:
LSM6DSV80X ID, BDU on, low-g +/-2g, gyro +/-250deg/s, both 120Hz and
high-performance mode, self-tests off, hardware accel offset correction off.
High-g ODR must be off to match current firmware. This is not a flight-range
recommendation. A failed settings readback blocks captures.

Each capture settles 1s then collects fresh readings for 2s. Minimum 100
samples per channel. Provisional bench acceptance limits: dominant acceleration
within 1.5m/s^2 of 9.80665; other axes within 2m/s^2; combined acceleration
standard deviation below 0.35m/s^2; gyro vector RMS below 0.15rad/s.
These broad limits check gross orientation, activity and motion, not accuracy.
A high gyro bias can also cause rejection and should be investigated.

Opposite faces must reverse the same sensor axis. Final mappings must use
three distinct axes and form a right-handed frame. Each IMU's mapping is
printed separately. Photograph or copy the terminal summary for your record.
Accepted six-face summaries, latest-attempt diagnostics and valid axis mappings
are retained in shared RAM (calibration_data.h, CalibrationGetData()). They
survive leaving/re-entering the menu. A new axes session clears its face
captures and invalidates its mapping until completed. A successful complete
check automatically saves CALIB.CFG on SD. Boot reloads it into RAM.
Menu option 7 saves again and prints calibration status. Wait for SAVED.
Valid mappings apply to normal readings, including the dashboard and CSV log.
Bias/scale corrections apply only when their validation flags are true.
Calibration captures always remain native XYZ with no user corrections.
No bias/scale fitting procedure has been implemented yet.
Gyro rotation axis/sign checks, high-g validation and BMP581 checks remain
separate work. Normal telemetry appends pause while calibration is active.
Firmware build and simulated checks do not replace testing the physical PCB.
