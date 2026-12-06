"""Select an existing calibration display from a Windows terminal."""
from pathlib import Path
import argparse
import subprocess
import sys
import time

import serial
import weather_tool
import terminal_ui as ui


def connect(port):
    try:
        return serial.Serial(port, 115200, timeout=0.1, write_timeout=1)
    except serial.SerialException as error:
        raise RuntimeError(
            f"Could not open {port}. Close the PlatformIO monitor and other dashboards. {error}"
        ) from error


def enter_menu(connection):
    # c enters calibration from baseline and also redisplays the active menu.
    connection.reset_input_buffer()
    connection.write(b"c")
    deadline = time.monotonic() + 10
    while time.monotonic() < deadline:
        line = connection.readline().decode("utf-8", errors="replace")
        if "Calibration display menu" in line:
            return
    raise RuntimeError("No calibration-menu response. Upload the current teensy41 firmware.")


def terminal_view(connection):
    import msvcrt

    connection.reset_input_buffer()
    connection.write(b"1")
    ui.panel("LIVE SENSOR READINGS", [
        "[m] Return to display menu     [x] Resume baseline and exit",
        "Acceleration in m/s^2 | Gyro in rad/s | Pressure in hPa",
    ])
    while True:
        text = connection.readline().decode("utf-8", errors="replace")
        if text:
            print(text, end="", flush=True)
        if msvcrt.kbhit():
            key = msvcrt.getwch().lower()
            if key in ("m", "x"):
                connection.write(key.encode("ascii"))
                return key



def configure_pad(connection, values=None):
    connection.reset_input_buffer()
    connection.write(b"4")
    last_answer = ""
    answered = set()
    deadline = time.monotonic() + 5
    while time.monotonic() < deadline:
        line = connection.readline().decode("utf-8", errors="replace")
        if line:
            print(line, end="", flush=True)
        if line.strip() in ("PAD_PRESSURE>", "PAD_TEMPERATURE>"):
            if values is None:
                last_answer = input("  Enter value [m cancels] > ").strip()
            else:
                prompt = line.strip()
                if prompt in answered:
                    connection.write(b"m")
                    raise RuntimeError("Firmware rejected a calculated input. Check its configured limits.")
                answered.add(prompt)
                value = values[0] if prompt == "PAD_PRESSURE>" else values[1]
                last_answer = f"{value:.6f}"
                print("Value: " + last_answer)
            connection.write((last_answer + "\n").encode("ascii", errors="replace"))
            deadline = time.monotonic() + 5
        if line.startswith(("PAD_CONFIG SAVED", "PAD_CONFIG FAILED", "PAD_CONFIG CANCELLED")):
            return last_answer.lower() == "x"
    connection.write(b"m")
    raise RuntimeError("No launch-pad configuration response. Check the firmware and SD card.")


def axes_check_view(connection):
    connection.reset_input_buffer()
    connection.write(b"6")
    deadline = time.monotonic() + 10
    while time.monotonic() < deadline:
        line = connection.readline().decode("utf-8", errors="replace")
        if line:
            print(line, end="", flush=True)
        if line.strip() == "AXES_CHECK>":
            answer = input("  Select [c capture / r restart / m menu / x exit] > ").strip().lower()
            while answer not in ("c", "r", "m", "x"):
                answer = input("  Enter c, r, m, or x > ").strip().lower()
            connection.write((answer + "\n").encode("ascii"))
            deadline = time.monotonic() + 10
        if line.startswith("AXES_CHECK MENU"):
            return False
        if line.startswith("AXES_CHECK EXIT"):
            return True
    connection.write(b"m")
    raise RuntimeError("No axes-check response. Upload the current firmware and retry.")


def save_calibration(connection):
    connection.reset_input_buffer()
    connection.write(b"7")
    deadline = time.monotonic() + 10
    while time.monotonic() < deadline:
        line = connection.readline().decode("utf-8", errors="replace")
        if line:
            print(line, end="", flush=True)
        if line.strip() == "CALIBRATION_STATUS END":
            return
    raise RuntimeError("No save/status response. Upload the latest firmware.")


def main():
    ui.setup()
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("port", nargs="?", default="COM4")
    args = parser.parse_args()
    if sys.platform != "win32":
        parser.error("The existing sensor_dashboard.exe requires Windows.")

    dashboard = Path(__file__).resolve().parent / "sensor_dashboard.exe"
    connection = None
    try:
        connection = connect(args.port)
        enter_menu(connection)
        while True:
            ui.main_menu(args.port)
            choice = input("  Select an option [1-7 / x] > ").strip().lower()
            if choice == "1":
                if terminal_view(connection) == "x":
                    break
            elif choice == "2":
                if not dashboard.is_file():
                    print(f"Dashboard executable missing: {dashboard}")
                    continue
                connection.write(b"2")
                connection.flush()
                connection.close()
                connection = None
                ui.panel("SENSOR DASHBOARD", [
                    "Opening the existing dashboard on " + args.port,
                    "[1-3] Select IMU    [q] Close SD log    [Esc] Return to menu",
                ])
                try:
                    result = subprocess.run([str(dashboard), args.port], check=False)
                    if result.returncode:
                        print(f"Dashboard exited with code {result.returncode}.")
                except OSError as error:
                    print(f"Could not start the dashboard: {error}")
                finally:
                    # The subprocess has released the port before we reopen it.
                    connection = connect(args.port)
                    enter_menu(connection)
            elif choice == "3":
                ui.panel("LOCAL WEBSITE | PLANNED", [
                    "This display will be implemented in a later project.",
                    "Select [1] or [2] for a current sensor display.",
                ])
            elif choice == "4":
                if configure_pad(connection):
                    break
            elif choice == "5":
                weather_tool.run(lambda pressure, temperature: configure_pad(
                    connection, (pressure, temperature)
                ))
            elif choice == "6":
                if axes_check_view(connection):
                    break
            elif choice == "7":
                save_calibration(connection)
            elif choice == "x":
                break
            else:
                print("Choose 1, 2, 3, 4, 5, 6, 7, or x.")
    except (RuntimeError, serial.SerialException) as error:
        print(f"\n{error}", file=sys.stderr)
        return 1
    except (KeyboardInterrupt, EOFError):
        print("\nLeaving the calibration menu.")
    finally:
        if connection is not None and connection.is_open:
            try:
                connection.write(b"x")
                connection.flush()
            except serial.SerialException:
                pass
            connection.close()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
