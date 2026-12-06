"""Consistent NDRT / Alpha Kappa Sigma terminal presentation."""
import os
import sys
import textwrap

INNER = 66
GOLD = "\033[38;2;218;183;65m"
NAVY = "\033[48;2;12;35;64m"
RESET = "\033[0m"
_color = False


def setup():
    global _color
    for stream in (sys.stdout, sys.stderr):
        if hasattr(stream, "reconfigure"):
            stream.reconfigure(encoding="utf-8", errors="replace")
    _color = sys.stdout.isatty() and "NO_COLOR" not in os.environ
    if _color and os.name == "nt":
        import ctypes
        from ctypes import wintypes

        kernel = ctypes.windll.kernel32
        kernel.GetStdHandle.argtypes = [wintypes.DWORD]
        kernel.GetStdHandle.restype = wintypes.HANDLE
        kernel.GetConsoleMode.argtypes = [wintypes.HANDLE, ctypes.POINTER(wintypes.DWORD)]
        kernel.SetConsoleMode.argtypes = [wintypes.HANDLE, wintypes.DWORD]
        handle = kernel.GetStdHandle(-11 & 0xFFFFFFFF)
        mode = wintypes.DWORD()
        _color = bool(
            kernel.GetConsoleMode(handle, ctypes.byref(mode))
            and kernel.SetConsoleMode(handle, mode.value | 4)
        )


def paint(text, color=GOLD):
    return color + text + RESET if _color else text


def border(left="+", right="+"):
    print(paint(left + "-" * (INNER + 2) + right))


def row(text="", centered=False, branded=False):
    lines = textwrap.wrap(str(text), width=INNER, break_long_words=True) or [""]
    for line in lines:
        padded = line.center(INNER) if centered else line.ljust(INNER)
        content = paint(" " + padded + " ", NAVY + GOLD) if branded else " " + padded + " "
        print(paint("|") + content + paint("|"))


def heading(title, subtitle=None):
    print()
    border()
    row("NOTRE DAME ROCKETRY TEAM (NDRT)", centered=True, branded=True)
    row("ΑΚΣ  |  Apogee Controls System", centered=True, branded=True)
    border()
    row(title, centered=True)
    if subtitle:
        row(subtitle, centered=True)
    border()


def panel(title, lines):
    heading(title)
    for line in lines:
        row(line)
    border()
    print()


def main_menu(port):
    heading("CALIBRATION CONTROL", f"Teensy 4.1  |  {port}  |  115200 baud")
    row("DISPLAYS")
    row("  [1]  Live terminal readings")
    row("  [2]  Sensor dashboard - X-Y and Y-Z circles")
    row("  [3]  Local website                         PLANNED")
    border()
    row("LAUNCH-PAD REFERENCE")
    row("  [4]  Enter pressure and temperature manually")
    row("  [5]  Government-weather calculator")
    border()
    row("SENSOR CHECKS")
    row("  [6]  Check IMU axes and settings")
    row("  [7]  Save calibration and show status")
    border()
    row("  [x]  Resume baseline collection and exit")
    border()
    print()
