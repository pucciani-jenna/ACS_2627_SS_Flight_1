"""Select an existing calibration display from a Windows terminal."""
from pathlib import Path
import argparse
import subprocess
import sys
import time

import serial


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
    print("\nLive readings. Press m to return to the menu, or x to exit calibration.")
    while True:
        text = connection.readline().decode("utf-8", errors="replace")
        if text:
            print(text, end="", flush=True)
        if msvcrt.kbhit():
            key = msvcrt.getwch().lower()
            if key in ("m", "x"):
                connection.write(key.encode("ascii"))
                return key


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("port", nargs="?", default="COM4")
    args = parser.parse_args()
    if sys.platform != "win32":
        parser.error("The existing sensor_dashboard.exe requires Windows.")

    dashboard = Path(__file__).resolve().parent.parent / "sensor_dashboard.exe"
    connection = None
    try:
        connection = connect(args.port)
        enter_menu(connection)
        while True:
            print("\nCalibration display menu")
            print("1 - Terminal readings")
            print("2 - Existing sensor_dashboard ASCII board view")
            print("3 - Local website (planned)")
            print("x - Return to baseline and exit")
            choice = input("Selection: ").strip().lower()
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
                print("Opening sensor_dashboard. Press Esc there to return to this menu.")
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
                print("The local website is planned. Select 1 or 2 for now.")
            elif choice == "x":
                break
            else:
                print("Choose 1, 2, 3, or x.")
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
