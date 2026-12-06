"""Government-weather reference calculator used by the laptop calibration menu."""
from dataclasses import dataclass
from datetime import datetime, timezone
import json
import math
import re
import urllib.parse
import urllib.request
import terminal_ui as ui

OBSERVATIONS_URL = "https://aviationweather.gov/api/data/metar"
FORMULA_URL = "https://www.weather.gov/epz/wxcalc_stationpressure"
MIN_PRESSURE_PA = 30000.0
MAX_PRESSURE_PA = 125000.0
MIN_TEMPERATURE_C = -60.0
MAX_TEMPERATURE_C = 80.0


@dataclass(frozen=True)
class Observation:
    station: str
    name: str
    observed_at: datetime
    temperature_c: float
    altimeter_hpa: float
    raw_report: str


def number(value, minimum, maximum, label):
    if isinstance(value, bool):
        raise ValueError(f"{label} must be a number.")
    try:
        value = float(value)
    except (ValueError, TypeError) as error:
        raise ValueError(f"{label} is missing or is not a number.") from error
    if not math.isfinite(value) or not minimum <= value <= maximum:
        raise ValueError(f"{label} must be between {minimum:g} and {maximum:g}.")
    return value


def decode_observation(records, station):
    if not isinstance(records, list):
        raise ValueError("The weather service returned an unexpected response.")
    matches = [
        record for record in records
        if isinstance(record, dict) and record.get("icaoId") == station
    ]
    if not matches:
        raise ValueError(f"No recent observation was returned for {station}.")
    # Validate timestamps before choosing the latest observation.
    for record in matches:
        number(record.get("obsTime"), 1, 4102444800, "Observation timestamp")
    record = max(matches, key=lambda item: float(item["obsTime"]))
    return Observation(
        station=station,
        name=str(record.get("name", station)),
        observed_at=datetime.fromtimestamp(float(record["obsTime"]), timezone.utc),
        temperature_c=number(
            record.get("temp"), MIN_TEMPERATURE_C, MAX_TEMPERATURE_C, "Temperature (C)"
        ),
        # The AWC JSON altim field uses hPa, unlike the raw Axxxx METAR token.
        altimeter_hpa=number(record.get("altim"), 800, 1100, "Altimeter setting (hPa)"),
        raw_report=str(record.get("rawOb", "")),
    )


def fetch_observation(station):
    station = station.strip().upper()
    if not re.fullmatch(r"[A-Z0-9]{4}", station):
        raise ValueError("Enter a four-character station ID, such as KMGC.")
    url = OBSERVATIONS_URL + "?" + urllib.parse.urlencode(
        {"ids": station, "format": "json"}
    )
    request = urllib.request.Request(
        url, headers={"User-Agent": "ACS-LaunchPad-Reference/1.0"}
    )
    with urllib.request.urlopen(request, timeout=15) as response:
        if response.status == 204:
            raise ValueError(f"No recent observation is available for {station}.")
        payload = response.read(1024 * 1024 + 1)
    if len(payload) > 1024 * 1024:
        raise ValueError("Weather response exceeds the expected size.")
    return decode_observation(json.loads(payload), station)


def pad_pressure_pa(altimeter_hpa, elevation_m):
    """NWS station-pressure approximation, evaluated at the pad elevation."""
    altimeter_hpa = number(altimeter_hpa, 800, 1100, "Altimeter setting (hPa)")
    elevation_m = number(elevation_m, -500, 6000, "Pad elevation above sea level (m)")
    pressure = altimeter_hpa * 100.0 * (
        (288.0 - 0.0065 * elevation_m) / 288.0
    ) ** 5.2561
    return number(pressure, MIN_PRESSURE_PA, MAX_PRESSURE_PA, "Estimated pressure (Pa)")


def run(save_values):
    ui.panel("GOVERNMENT WEATHER | LAUNCH REFERENCE", [
        "Source  NOAA / National Weather Service",
        "Enter a reporting station and your pad elevation above sea level.",
        "The calculated values can be saved to the Teensy SD configuration.",
        "[m] Cancel",
    ])
    print("  Pressure method: " + FORMULA_URL)
    print("  Default station KMGC: confirm it is representative of your field.")
    station = input("  Station ID [KMGC] > ").strip().upper() or "KMGC"
    if station == "M":
        return
    elevation_text = input("  Pad elevation ABOVE SEA LEVEL [metres; m cancels] > ").strip()
    if elevation_text.lower() == "m":
        return

    try:
        elevation = number(elevation_text, -500, 6000, "Pad elevation (m)")
        print(f"Fetching latest observation for {station}...")
        observation = fetch_observation(station)
        pressure = pad_pressure_pa(observation.altimeter_hpa, elevation)
    except (OSError, ValueError) as error:
        print(f"Weather calculation failed: {error}")
        print("Use option 4 for manually obtained government reference values.")
        return

    age_minutes = (
        datetime.now(timezone.utc) - observation.observed_at
    ).total_seconds() / 60.0
    ui.panel("OBSERVATION & CALCULATED INPUTS", [
        f"Station        {observation.station} - {observation.name}",
        "Observed UTC   " + observation.observed_at.strftime("%Y-%m-%d %H:%M:%S"),
        f"Age            {age_minutes:.1f} minutes (laptop clock)",
        f"Altimeter      {observation.altimeter_hpa:.2f} hPa",
        f"Pad elevation  {elevation:.2f} m above sea level",
        "",
        f"PRESSURE INPUT       {pressure:.3f} Pa",
        f"TEMPERATURE INPUT    {observation.temperature_c:.3f} C",
        "",
        "Pressure is estimated from the nearby report and standard atmosphere.",
        "Temperature is observed at the reporting station.",
        "Review station and observation time before saving for this flight.",
    ])
    print("  Raw METAR: " + observation.raw_report)
    print()
    if input("  Save these values to LAUNCHPAD.CFG? [y/N] > ").strip().lower() == "y":
        save_values(pressure, observation.temperature_c)
    else:
        print("Calculated values were not saved.")
