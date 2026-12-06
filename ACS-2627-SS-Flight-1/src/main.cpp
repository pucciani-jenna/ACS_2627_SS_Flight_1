// NOTE: IDK IF DATA LOGGER WORKS, BUT I PUT IT IN THE ORDER THAT BAT HAD IT (- Margaret)
// Default Includes
#include <Arduino.h>

// Component Includes
#include "bmp581.h"
#include "buzzer.h"
#include "led.h"
#include "lsm6dsv80.h"
#include "../calibration/calibration.h"
#include "../calibration/calibration_config.h"
#include "../calibration/calibration_storage.h"

// Data Logging
#include "../include/data_logger.h"

// Library Includes
#include <NonBlockingRtttl.h>

namespace
{
    bool loggerReady = false;
    bool statusPrinted = false;
}

void setup()
{
    Serial.begin(115200);
    while (!Serial && millis() < 4000)
        ;

    pinMode(LSM_CS_1, OUTPUT);
    digitalWrite(LSM_CS_1, HIGH);
    pinMode(LSM_CS_2, OUTPUT);
    digitalWrite(LSM_CS_2, HIGH);
    pinMode(LSM_CS_3, OUTPUT);
    digitalWrite(LSM_CS_3, HIGH);
    pinMode(BMP_CS_1, OUTPUT);
    digitalWrite(BMP_CS_1, HIGH);
    pinMode(BMP_CS_2, OUTPUT);
    digitalWrite(BMP_CS_2, HIGH);
    pinMode(BMP_CS_3, OUTPUT);
    digitalWrite(BMP_CS_3, HIGH);

    SPI.begin();
    SPI1.setMOSI(26);
    SPI1.setMISO(39);
    SPI1.setSCK(27);
    SPI1.begin();

    loggerReady = DataLoggerBegin(); // DATA LOGGER
    calibration_config::Load();
    Serial.println(CalibrationLoad() ? "Sensor calibration restored from SD." :
                   "No valid saved sensor calibration. Using uncalibrated defaults.");
    CalibrationPrintStatus();

    setupLEDs();
    setupIMU();
    setupAltimeter();

    Serial.println("Starting buzzer");
    setupBuzzer();
    Serial.println("Buzzer ready. Send b to replay, t for a 1-second test tone.");
}

void loop()
{
    rtttl::play();
    toggleLEDs();

    static uint32_t previousUs = 0;
    static uint64_t elapsedUs = 0;

    const uint32_t nowUs = micros();
    elapsedUs += static_cast<uint32_t>(nowUs - previousUs);
    previousUs = nowUs;

    if (CalibrationIsActive()) {
        CalibrationService();
        if (loggerReady && !DataLoggerService()) {
            loggerReady = false;
            statusPrinted = false;
        }
        return;
    }

    LoggedTelemetrySample sample{};
    sample.elapsedUs = elapsedUs;

    useIMU(sample);
    useAltimeter(sample);

    if (loggerReady && !DataLoggerLogTelemetry(sample))
    {
        Serial.println("Could not queue SD sample");
    }
    delay(10);

    if (Serial && !statusPrinted)
    {
        if (loggerReady)
        {
            Serial.print("SD log opened: ");
            Serial.println(DataLoggerFilename());
        }
        else
        {
            Serial.println("SD logger unavailable");
        }
        CalibrationPrintStatus();
        Serial.println("Send c for manual calibration mode; x returns to baseline.");
        statusPrinted = true;
    }

    // Bat: 11/13/2026 - Send 'q' to close the log before unplugging the board.
    const int command = Serial.available() > 0 ? Serial.read() : -1;
    if (command == 'c') {
        if (DataLoggerIsInitialized() && !DataLoggerForceSync()) {
            loggerReady = DataLoggerIsInitialized();
            statusPrinted = false;
            Serial.println("SD sync failed; calibration entry cancelled.");
        } else {
            rtttl::stop();
            noTone(BUZZER_PIN);
            CalibrationBegin();
        }
    }
    if (command == 'b') {
        rtttl::stop();
        setupBuzzer();
    }
    if (command == 't') {
        rtttl::stop();
        tone(BUZZER_PIN, 1000, 1000);
        Serial.println("Testing buzzer pin 23 at 1000 Hz for 1 second.");
    }
    if (command == 'q')
    {
        Serial.println("Received q");

        if (DataLoggerIsInitialized())
        {
            const bool closed = DataLoggerClose();
            loggerReady = DataLoggerIsInitialized();
            Serial.println(closed ? "SD log closed" : "SD log close failed");
        }
        else
        {
            Serial.println("No SD log is open");
            const auto sd = DataLoggerGetDiagnostics();
            Serial.printf("SD failures: append=%lu write=%lu sync=%lu\n",
                          static_cast<unsigned long>(sd.appendFailures),
                          static_cast<unsigned long>(sd.writeFailures),
                          static_cast<unsigned long>(sd.syncFailures));
        }
    }

    if (loggerReady && !DataLoggerService())
    {
        loggerReady = false;
        statusPrinted = false;
    }
}
