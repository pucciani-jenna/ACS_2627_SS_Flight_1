// This is code for the LSM6DSV80X IMU on the Teensy 4.1
#include "lsm6dsv80.h"
#include "data_logger.h"
#include "../calibration/calibration_apply.h"

static SPISettings spiSettings(4000000, MSBFIRST, SPI_MODE3);

int32_t platform_writeLSM(void *handle, uint8_t reg, const uint8_t *buf, uint16_t len) {
  SpiDeviceHandle *dev = static_cast<SpiDeviceHandle *>(handle);

  dev->bus->beginTransaction(spiSettings);
  digitalWrite(dev->cs_pin, LOW);

  dev->bus->transfer(reg & 0x7F);
  for (uint16_t i = 0; i < len; i++) {
    dev->bus->transfer(buf[i]);
  }

  digitalWrite(dev->cs_pin, HIGH);
  dev->bus->endTransaction();
  return 0;
}

int32_t platform_readLSM(void *handle, uint8_t reg, uint8_t *buf, uint16_t len) {
  SpiDeviceHandle *dev = (SpiDeviceHandle *)handle;

  dev->bus->beginTransaction(spiSettings);
  digitalWrite(dev->cs_pin, LOW);

  dev->bus->transfer(reg | 0x80);
  for (uint16_t i = 0; i < len; i++) {
    buf[i] = dev->bus->transfer(0x00);
  }

  digitalWrite(dev->cs_pin, HIGH);
  dev->bus->endTransaction();
  return 0;
}

void platform_delayLSM(uint32_t millisec) {
  delay(millisec);
}

// Sensor Contexts------------------
static stmdev_ctx_t dev_ctx1; static SpiDeviceHandle sensor1_handle;
static stmdev_ctx_t dev_ctx2; static SpiDeviceHandle sensor2_handle;
static stmdev_ctx_t dev_ctx3; static SpiDeviceHandle sensor3_handle;

void init_imu(stmdev_ctx_t *ctx, SpiDeviceHandle *handle, SPIClass *bus, uint8_t cs_pin, const char *label) {
  pinMode(cs_pin, OUTPUT);
  digitalWrite(cs_pin, HIGH);

  handle->bus = bus;
  handle->cs_pin = cs_pin;

  ctx->write_reg = platform_writeLSM;
  ctx->read_reg  = platform_readLSM;
  ctx->mdelay    = platform_delayLSM;
  ctx->handle    = handle;

  // DUMMY ADDRESS SWITCH I2C TO SPI
  uint8_t dummy = 0;
  platform_readLSM(handle, 0x00, &dummy, 1);
  delay(5);
  lsm6dsv80x_sw_reset(ctx);
  delay(50);

  uint8_t whoamI = 0;
  lsm6dsv80x_device_id_get(ctx, &whoamI);
  Serial.printf("%s Device ID: 0x%02X\n", label, whoamI);

  if (whoamI != LSM6DSV80X_ID) {
    Serial.printf("%s mismatch! Check wiring/bus.\n", label);
    return;
  }

  lsm6dsv80x_sw_reset(ctx);
  delay(15);

  lsm6dsv80x_block_data_update_set(ctx, PROPERTY_ENABLE);
  lsm6dsv80x_xl_setup(ctx, LSM6DSV80X_ODR_AT_120Hz, LSM6DSV80X_XL_HIGH_PERFORMANCE_MD);
  lsm6dsv80x_xl_full_scale_set(ctx, LSM6DSV80X_2g);
  lsm6dsv80x_gy_setup(ctx, LSM6DSV80X_ODR_AT_120Hz, LSM6DSV80X_GY_HIGH_PERFORMANCE_MD);
  lsm6dsv80x_gy_full_scale_set(ctx, LSM6DSV80X_250dps);
}

void setupIMU() {
  // Define CS Pins and set them high (inactive)
  pinMode(LSM_CS_1, OUTPUT); digitalWrite(LSM_CS_1, HIGH);
  pinMode(LSM_CS_2, OUTPUT); digitalWrite(LSM_CS_2, HIGH);
  pinMode(LSM_CS_3, OUTPUT); digitalWrite(LSM_CS_3, HIGH);

  // Initialize sensors
  init_imu(&dev_ctx1, &sensor1_handle, &SPI,  LSM_CS_1, "IMU 1");
  init_imu(&dev_ctx2, &sensor2_handle, &SPI1, LSM_CS_2, "IMU 2");
  init_imu(&dev_ctx3, &sensor3_handle, &SPI1, LSM_CS_3, "IMU 3");

  Serial.println("LSM6DSV80X setup finished.");
}

// I might want to fix the order of this later!
// Bat: 11/15/2026 - Raw values are read for the XYZ accelerometer counts with the gyro[3] containing the counts for the gyro, tempRaw has temperature, then conversion to units happens, values are stored and printed
void read_imu(stmdev_ctx_t *ctx, const char *label, ImuReading& reading) {
  int16_t accel[3] = {0};
  int16_t gyro[3] = {0};
  int16_t tempRaw = 0;

  const auto accelResult = lsm6dsv80x_acceleration_raw_get(ctx, accel);
  const auto gyroResult = lsm6dsv80x_angular_rate_raw_get(ctx, gyro);
  const auto tempResult = lsm6dsv80x_temperature_raw_get(ctx, &tempRaw);

  constexpr float mgToMps2 = 9.80665f / 1000.0f;
  constexpr float mdpsToRadps = 0.01745329252f / 1000.0f;

  reading.lowG.x = lsm6dsv80x_from_fs2_to_mg(accel[0]) * mgToMps2;
  reading.lowG.y = lsm6dsv80x_from_fs2_to_mg(accel[1]) * mgToMps2;
  reading.lowG.z = lsm6dsv80x_from_fs2_to_mg(accel[2]) * mgToMps2;
  reading.lowG.fresh = accelResult == 0;

  reading.gyro.x = lsm6dsv80x_from_fs250_to_mdps(gyro[0]) * mdpsToRadps;
  reading.gyro.y = lsm6dsv80x_from_fs250_to_mdps(gyro[1]) * mdpsToRadps;
  reading.gyro.z = lsm6dsv80x_from_fs250_to_mdps(gyro[2]) * mdpsToRadps;
  reading.gyro.fresh = gyroResult == 0;

  reading.temperatureC = lsm6dsv80x_from_lsb_to_celsius(tempRaw);
  reading.temperatureFresh = tempResult == 0;

  const unsigned index=ctx==&dev_ctx1?0:ctx==&dev_ctx2?1:2;
  CalibrationApplyImu(index,reading);

  Serial.printf(
      "[%s] Temp: %5.1f C | Accel m/s^2: [%6.2f, %6.2f, %6.2f] "
      "| Gyro rad/s: [%6.3f, %6.3f, %6.3f]\n",
      label, reading.temperatureC,
      reading.lowG.x, reading.lowG.y, reading.lowG.z,
      reading.gyro.x, reading.gyro.y, reading.gyro.z);
}

void useIMU(LoggedTelemetrySample& sample) {
  read_imu(&dev_ctx1, "IMU1", sample.imus[0]);
  read_imu(&dev_ctx2, "IMU2", sample.imus[1]);
  read_imu(&dev_ctx3, "IMU3", sample.imus[2]);
  Serial.println();
  delay(2);
}
namespace {
stmdev_ctx_t* imuContext(unsigned index) {
  static stmdev_ctx_t* contexts[] = {&dev_ctx1, &dev_ctx2, &dev_ctx3};
  return index < 3 ? contexts[index] : nullptr;
}
}

bool PrintImuSettings(unsigned index) {
  auto* ctx = imuContext(index);
  if (!ctx) return false;
  uint8_t id=0, bdu=0, offset=0, hgOutput=0;
  lsm6dsv80x_data_rate_t xlRate{}, gyRate{};
  lsm6dsv80x_xl_full_scale_t xlScale{};
  lsm6dsv80x_gy_full_scale_t gyScale{};
  lsm6dsv80x_xl_mode_t xlMode{};
  lsm6dsv80x_gy_mode_t gyMode{};
  lsm6dsv80x_hg_xl_data_rate_t hgRate{};
  lsm6dsv80x_self_test_t xlTest{}, gyTest{};
  int32_t result = lsm6dsv80x_device_id_get(ctx, &id);
  result |= lsm6dsv80x_block_data_update_get(ctx, &bdu);
  result |= lsm6dsv80x_xl_data_rate_get(ctx, &xlRate);
  result |= lsm6dsv80x_gy_data_rate_get(ctx, &gyRate);
  result |= lsm6dsv80x_xl_full_scale_get(ctx, &xlScale);
  result |= lsm6dsv80x_gy_full_scale_get(ctx, &gyScale);
  result |= lsm6dsv80x_xl_mode_get(ctx, &xlMode);
  result |= lsm6dsv80x_gy_mode_get(ctx, &gyMode);
  result |= lsm6dsv80x_hg_xl_data_rate_get(ctx, &hgRate, &hgOutput);
  result |= lsm6dsv80x_xl_self_test_get(ctx, &xlTest);
  result |= lsm6dsv80x_gy_self_test_get(ctx, &gyTest);
  result |= lsm6dsv80x_xl_offset_on_out_get(ctx, &offset);
  const bool ok = result == 0 && id == LSM6DSV80X_ID && bdu == 1 &&
      xlRate == LSM6DSV80X_ODR_AT_120Hz && gyRate == LSM6DSV80X_ODR_AT_120Hz &&
      xlScale == LSM6DSV80X_2g && gyScale == LSM6DSV80X_250dps &&
      xlMode == LSM6DSV80X_XL_HIGH_PERFORMANCE_MD &&
      gyMode == LSM6DSV80X_GY_HIGH_PERFORMANCE_MD &&
      xlTest == LSM6DSV80X_ST_DISABLE && gyTest == LSM6DSV80X_ST_DISABLE &&
      offset == 0 && hgRate == LSM6DSV80X_HG_XL_ODR_OFF;
  Serial.printf("\nIMU%u settings: %s | ID 0x%02X (expected 0x%02X)\n",
                index+1, ok ? "PASS" : "FAIL", id, LSM6DSV80X_ID);
  Serial.printf("  BDU=%u (1), offset correction=%u (0)\n", bdu, offset);
  Serial.printf("  Accel: ODR code %u (%u), range code %u (%u), mode %u (%u)\n",
      unsigned(xlRate), unsigned(LSM6DSV80X_ODR_AT_120Hz), unsigned(xlScale),
      unsigned(LSM6DSV80X_2g), unsigned(xlMode), unsigned(LSM6DSV80X_XL_HIGH_PERFORMANCE_MD));
  Serial.printf("  Gyro : ODR code %u (%u), range code %u (%u), mode %u (%u)\n",
      unsigned(gyRate), unsigned(LSM6DSV80X_ODR_AT_120Hz), unsigned(gyScale),
      unsigned(LSM6DSV80X_250dps), unsigned(gyMode), unsigned(LSM6DSV80X_GY_HIGH_PERFORMANCE_MD));
  Serial.printf("  Self-test codes accel=%u gyro=%u (both 0)\n", unsigned(xlTest), unsigned(gyTest));
  Serial.printf("  High-g ODR code=%u (0=OFF), register output=%u\n", unsigned(hgRate), hgOutput);
  return ok;
}

bool ReadFreshImu(unsigned index, ImuReading& reading) {
  reading = ImuReading{};
  auto* ctx = imuContext(index);
  lsm6dsv80x_data_ready_t ready{};
  if (!ctx || lsm6dsv80x_flag_data_ready_get(ctx, &ready) != 0) return false;
  int16_t raw[3]{};
  if (ready.drdy_xl && lsm6dsv80x_acceleration_raw_get(ctx, raw) == 0) {
    reading.lowG = {millis(), lsm6dsv80x_from_fs2_to_mg(raw[0])*0.00980665f,
        lsm6dsv80x_from_fs2_to_mg(raw[1])*0.00980665f,
        lsm6dsv80x_from_fs2_to_mg(raw[2])*0.00980665f, true};
  }
  if (ready.drdy_gy && lsm6dsv80x_angular_rate_raw_get(ctx, raw) == 0) {
    constexpr float k = 0.00001745329252f;
    reading.gyro = {millis(), lsm6dsv80x_from_fs250_to_mdps(raw[0])*k,
        lsm6dsv80x_from_fs250_to_mdps(raw[1])*k,
        lsm6dsv80x_from_fs250_to_mdps(raw[2])*k, true};
  }
  int16_t temperatureRaw=0;
  if (ready.drdy_temp && lsm6dsv80x_temperature_raw_get(ctx, &temperatureRaw) == 0) {
    reading.temperatureC=lsm6dsv80x_from_lsb_to_celsius(temperatureRaw);
    reading.temperatureFresh=true;
  }
  return reading.lowG.fresh || reading.gyro.fresh || reading.temperatureFresh;
}
