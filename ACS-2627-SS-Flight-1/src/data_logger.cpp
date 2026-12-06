#include "data_logger.h"
#include "settings.h"

#include <Arduino.h>
#include <SdFat.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

namespace {
SdFs card;
bool cardReady = false;
FsFile logFile;
char filename[40];
uint32_t lastSyncUs = 0;
uint32_t bufferStartedUs = 0;
bool sessionStarted = false;
bool preallocated = false;
bool syncPending = false;
char buffer[settings::build::kDataLoggerBufferSize];
DataLoggerDiagnostics diagnostics;

constexpr char kHeader[] =
    "elapsed_ms,"
    "i1_low_g_ax_mps2,i1_low_g_ay_mps2,i1_low_g_az_mps2,"
    "i1_high_g_ax_mps2,i1_high_g_ay_mps2,i1_high_g_az_mps2,"
    "i1_gyro_x_radps,i1_gyro_y_radps,i1_gyro_z_radps,"
    "a1_altitude_ft,i1_temperature_c,"
    "i2_low_g_ax_mps2,i2_low_g_ay_mps2,i2_low_g_az_mps2,"
    "i2_high_g_ax_mps2,i2_high_g_ay_mps2,i2_high_g_az_mps2,"
    "i2_gyro_x_radps,i2_gyro_y_radps,i2_gyro_z_radps,"
    "a2_altitude_ft,i2_temperature_c,"
    "i3_low_g_ax_mps2,i3_low_g_ay_mps2,i3_low_g_az_mps2,"
    "i3_high_g_ax_mps2,i3_high_g_ay_mps2,i3_high_g_az_mps2,"
    "i3_gyro_x_radps,i3_gyro_y_radps,i3_gyro_z_radps,"
    "a3_altitude_ft,i3_temperature_c,"
    "a1_pressure_pa,a1_temperature_c,"
    "a2_pressure_pa,a2_temperature_c,"
    "a3_pressure_pa,a3_temperature_c\n";

void failLogger() {
    logFile.close();
    diagnostics.bufferedBytes = 0;
    syncPending = false;
}

bool flushBuffer() {
    const size_t bytes = diagnostics.bufferedBytes;
    if (bytes == 0) {
        return true;
    }
    if (logFile.write(buffer, bytes) != bytes) {
        ++diagnostics.writeFailures;
        failLogger();
        return false;
    }
    diagnostics.bufferedBytes = 0;
    syncPending = true;
    return true;
}

bool writeRow(const char* row, int length, size_t capacity) {
    if (!logFile || length < 0 || static_cast<size_t>(length) >= capacity ||
        static_cast<size_t>(length) > sizeof(buffer)) {
        ++diagnostics.appendFailures;
        return false;
    }

    const size_t bytes = static_cast<size_t>(length);
    if (bytes > sizeof(buffer) - diagnostics.bufferedBytes && !flushBuffer()) {
        ++diagnostics.appendFailures;
        return false;
    }

    if (diagnostics.bufferedBytes == 0) {
        bufferStartedUs = micros();
    }
    memcpy(buffer + diagnostics.bufferedBytes, row, bytes);
    diagnostics.bufferedBytes += bytes;
    return true;
}
}  // namespace

bool DataLoggerBegin() {
    if (sessionStarted || !card.begin(SdioConfig(FIFO_SDIO))) {
        return false;
    }

    // Freeze the collection-start timestamp for this file. Calendar fields
    // reflect the Teensy RTC setting; verify its date/time before a flight.
    const time_t startTime = static_cast<time_t>(Teensy3Clock.get());
    struct tm calendar = {};
    char dateSuffix[20] = "TIME_UNSET";
    if (gmtime_r(&startTime, &calendar) != nullptr &&
        calendar.tm_year >= 120 && calendar.tm_year <= 199) {
        strftime(dateSuffix, sizeof(dateSuffix), "%Y-%m-%d_%H-%M-%S", &calendar);
    } else {
        Serial.println("SD clock is unset; log filename will contain TIME_UNSET.");
    }

    cardReady = true;
    for (unsigned index = 0; index < 1000; ++index) {
        const int length = snprintf(filename, sizeof(filename), "SS1%03u_%s.CSV",
                                    index, dateSuffix);
        if (length < 0 || static_cast<size_t>(length) >= sizeof(filename)) {
            return false;
        }
        if (card.exists(filename)) {
            continue;
        }
        if (!logFile.open(filename, O_WRONLY | O_CREAT | O_EXCL)) {
            return false;
        }

        preallocated = settings::build::kDataLoggerPreallocateBytes != 0 &&
                       logFile.preAllocate(settings::build::kDataLoggerPreallocateBytes);

        if (logFile.write(kHeader, sizeof(kHeader) - 1) != sizeof(kHeader) - 1 ||
            !logFile.sync()) {
            logFile.close();
            return false;
        }

        lastSyncUs = micros();
        sessionStarted = true;
        return true;
    }
    return false;
}

const char* DataLoggerFilename() {
    return logFile ? filename : "";
}

bool DataLoggerLogPressure(uint32_t tMs, const char* sensor,
                           float pressurePa, float temperatureC) {
    char row[96];
    const int length = snprintf(row, sizeof(row), "%lu,%s,baro,,,,%.8g,%.8g\n",
                                static_cast<unsigned long>(tMs), sensor,
                                pressurePa, temperatureC);
    return writeRow(row, length, sizeof(row));
}

bool DataLoggerLogImu(uint32_t tMs, const char* sensor, ImuChannel channel,
                      float x, float y, float z) {
    const char* name;
    switch (channel) {
        case ImuChannel::LowG:
            name = "low_g_mps2";
            break;
        case ImuChannel::HighG:
            name = "high_g_mps2";
            break;
        case ImuChannel::Gyro:
            name = "gyro_radps";
            break;
        default:
            return false;
    }

    char row[96];
    const int length = snprintf(row, sizeof(row), "%lu,%s,%s,%.8g,%.8g,%.8g,,\n",
                                static_cast<unsigned long>(tMs), sensor,
                                name, x, y, z);
    return writeRow(row, length, sizeof(row));
}

bool DataLoggerLogTelemetry(const LoggedTelemetrySample& sample) {
    char row[768];
    static_assert(settings::build::kDataLoggerBufferSize >= sizeof(row),
                  "SD logger buffer must hold a full CSV row");

    const int timestampLength = snprintf(
        row, sizeof(row), "%llu.%03u",
        static_cast<unsigned long long>(sample.elapsedUs / 1000),
        static_cast<unsigned>(sample.elapsedUs % 1000));

    if (timestampLength < 0 ||
        static_cast<size_t>(timestampLength) >= sizeof(row)) {
        ++diagnostics.appendFailures;
        return false;
    }

    size_t used = static_cast<size_t>(timestampLength);

    auto appendCell = [&](bool fresh, float value) {
        const size_t remaining = sizeof(row) - used;
        const int length = fresh
            ? snprintf(row + used, remaining, ",%.8g", value)
            : snprintf(row + used, remaining, ",");

        if (length < 0 || static_cast<size_t>(length) >= remaining) {
            return false;
        }
        used += static_cast<size_t>(length);
        return true;
    };

    auto appendVector = [&](const VectorReading& reading) {
        return appendCell(reading.fresh, reading.x) &&
               appendCell(reading.fresh, reading.y) &&
               appendCell(reading.fresh, reading.z);
    };

    for (size_t i = 0; i < 3; ++i) {
        const ImuReading& imu = sample.imus[i];
        const PressureReading& baro = sample.barometers[i];

        if (!appendVector(imu.lowG) ||
            !appendVector(imu.highG) ||
            !appendVector(imu.gyro) ||
            !appendCell(baro.fresh, baro.altitudeFt) ||
            !appendCell(imu.temperatureFresh, imu.temperatureC)) {
            ++diagnostics.appendFailures;
            return false;
        }
    }

    for (const PressureReading& baro : sample.barometers) {
        if (!appendCell(baro.fresh, baro.pressurePa) ||
            !appendCell(baro.fresh, baro.temperatureC)) {
            ++diagnostics.appendFailures;
            return false;
        }
    }

    if (used + 1 >= sizeof(row)) {
        ++diagnostics.appendFailures;
        return false;
    }

    row[used++] = '\n';
    row[used] = '\0';
    return writeRow(row, static_cast<int>(used), sizeof(row));
}

bool DataLoggerService() {
    if (!logFile) {
        return false;
    }

    const uint32_t nowUs = micros();
    if (nowUs - lastSyncUs >= settings::build::kDataLoggerSyncIntervalUs) {
        return DataLoggerForceSync();
    }
    if (diagnostics.bufferedBytes != 0 &&
        (diagnostics.bufferedBytes >= settings::build::kDataLoggerMinFlushBytes ||
         nowUs - bufferStartedUs >= settings::build::kDataLoggerFlushIntervalUs)) {
        return flushBuffer();
    }
    return true;
}

bool DataLoggerForceSync() {
    if (!logFile || !flushBuffer()) {
        return false;
    }
    if (syncPending && !logFile.sync()) {
        ++diagnostics.syncFailures;
        failLogger();
        return false;
    }

    syncPending = false;
    lastSyncUs = micros();
    return true;
}

bool DataLoggerClose() {
    if (!DataLoggerForceSync()) {
        return false;
    }

    // Trim any unused space at the end of the preallocated file.
    const bool trimmed = !preallocated || logFile.truncate();
    const bool closed = logFile.close();
    return trimmed && closed;
}

bool DataLoggerIsInitialized() {
    return static_cast<bool>(logFile);
}

DataLoggerDiagnostics DataLoggerGetDiagnostics() {
    DataLoggerDiagnostics status = diagnostics;
    status.initialized = DataLoggerIsInitialized();
    status.syncPending = syncPending || diagnostics.bufferedBytes != 0;
    return status;
}
// Calibration configuration shares the existing SD filesystem owner.
bool DataLoggerReadTextFile(const char* path, char* contents, size_t capacity) {
    if (!cardReady || capacity == 0) return false;
    FsFile file;
    if (!file.open(path, O_RDONLY)) return false;
    const uint64_t size = file.fileSize();
    if (size >= capacity) {
        file.close();
        return false;
    }
    const int count = file.read(contents, static_cast<size_t>(size));
    const bool readOk = count >= 0 && static_cast<uint64_t>(count) == size;
    const bool closed = file.close();
    if (!readOk || !closed) return false;
    contents[count] = 0;
    return true;
}

bool DataLoggerWriteTextFile(const char* path, const char* contents) {
    if (!cardReady) return false;
    char temporary[64], backup[64];
    if (strlen(path) + 5 > sizeof(temporary)) return false;
    snprintf(temporary, sizeof(temporary), "%s.tmp", path);
    snprintf(backup, sizeof(backup), "%s.bak", path);
    FsFile file;
    if (!file.open(temporary, O_WRONLY | O_CREAT | O_TRUNC)) return false;
    const size_t size = strlen(contents);
    const bool written = file.write(contents, size) == size && file.sync();
    const bool closed = file.close();
    if (!written || !closed) return false;

    // Complete the new file before replacing the previous reference.
    if (card.exists(path)) {
        if (card.exists(backup) && !card.remove(backup)) return false;
        if (!card.rename(path, backup)) return false;
    }
    if (!card.rename(temporary, path)) {
        if (!card.exists(path) && card.exists(backup)) card.rename(backup, path);
        return false;
    }
    return true;
}
