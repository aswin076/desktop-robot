#include "MpuDriver.h"

#include "../diagnostics/DiagnosticsManager.h"

namespace {
// Register map shared by the whole MPU6xxx/9xxx family.
constexpr uint8_t REG_SMPLRT_DIV    = 0x19;
constexpr uint8_t REG_CONFIG        = 0x1A;
constexpr uint8_t REG_GYRO_CONFIG   = 0x1B;
constexpr uint8_t REG_ACCEL_CONFIG  = 0x1C;
constexpr uint8_t REG_ACCEL_CONFIG2 = 0x1D;  // MPU6500 family only
constexpr uint8_t REG_ACCEL_XOUT_H  = 0x3B;
constexpr uint8_t REG_PWR_MGMT_1    = 0x6B;
constexpr uint8_t REG_WHO_AM_I      = 0x75;

// +/-8 g keeps impacts from clipping; a clipped spike reads smaller than it was
// and would be missed by the fall detector.
constexpr uint8_t ACCEL_FS_8G    = 0x10;
constexpr float   ACCEL_LSB_8G   = 4096.0f;
constexpr uint8_t GYRO_FS_500DPS = 0x08;
} // namespace

MpuDriver::MpuDriver()
    : wire(nullptr), addr(0x68), chipId(0xFF), chipVariant(Variant::UNKNOWN),
      initialised(false), accelScale(ACCEL_LSB_8G) {}

MpuDriver::Variant MpuDriver::classify(uint8_t id) {
    switch (id) {
        case 0x68: return Variant::MPU6050;
        case 0x70:                                  // MPU6500 / MPU6880
        case 0x74:
        case 0x75: return Variant::MPU6500;
        case 0x71:
        case 0x73: return (id == 0x71) ? Variant::MPU9250 : Variant::MPU9255;
        default:   return Variant::UNKNOWN;
    }
}

const char* MpuDriver::variantName() const {
    switch (chipVariant) {
        case Variant::MPU6050: return "MPU6050";
        case Variant::MPU6500: return "MPU6500/6880";
        case Variant::MPU9250: return "MPU9250";
        case Variant::MPU9255: return "MPU9255";
        default:               return "unknown";
    }
}

uint8_t MpuDriver::readRegister(uint8_t reg, bool& okOut) {
    okOut = false;
    if (!wire) return 0;
    wire->beginTransmission(addr);
    wire->write(reg);
    if (wire->endTransmission(false) != 0) return 0;
    if (wire->requestFrom((int)addr, 1) != 1) return 0;
    okOut = true;
    return (uint8_t)wire->read();
}

bool MpuDriver::writeRegister(uint8_t reg, uint8_t value) {
    if (!wire) return false;
    wire->beginTransmission(addr);
    wire->write(reg);
    wire->write(value);
    return wire->endTransmission() == 0;
}

bool MpuDriver::configure() {
    // Full reset, then wait: the part ignores configuration until it settles.
    if (!writeRegister(REG_PWR_MGMT_1, 0x80)) return false;
    delay(100);

    // Wake, and clock from the gyro PLL, which is more stable than the internal
    // oscillator.
    if (!writeRegister(REG_PWR_MGMT_1, 0x01)) return false;
    delay(10);

    writeRegister(REG_SMPLRT_DIV, 0x00);        // 1 kHz internal
    writeRegister(REG_CONFIG, 0x03);            // DLPF ~44 Hz
    writeRegister(REG_GYRO_CONFIG, GYRO_FS_500DPS);
    writeRegister(REG_ACCEL_CONFIG, ACCEL_FS_8G);

    // The accelerometer DLPF lives in a register the MPU6050 does not have, so
    // only touch it on parts that do.
    if (chipVariant != Variant::MPU6050) {
        writeRegister(REG_ACCEL_CONFIG2, 0x03);  // ~41 Hz
    }

    accelScale = ACCEL_LSB_8G;

    // Prove configuration stuck rather than assuming the writes landed.
    bool ok = false;
    uint8_t back = readRegister(REG_ACCEL_CONFIG, ok);
    return ok && (back == ACCEL_FS_8G);
}

bool MpuDriver::begin(TwoWire* w, uint8_t address) {
    wire = w;
    initialised = false;

    const uint8_t candidates[2] = { address, (uint8_t)(address == 0x68 ? 0x69 : 0x68) };

    for (uint8_t i = 0; i < 2; i++) {
        addr = candidates[i];
        bool ok = false;
        uint8_t id = readRegister(REG_WHO_AM_I, ok);
        if (!ok) continue;

        chipId = id;
        chipVariant = classify(id);
        if (chipVariant == Variant::UNKNOWN) {
            LOG_WARN("IMU", String("0x") + String(addr, HEX) +
                            " answered with unrecognised WHO_AM_I 0x" + String(id, HEX));
            continue;
        }

        if (!configure()) {
            LOG_WARN("IMU", "device found but configuration did not verify");
            continue;
        }

        initialised = true;
        LOG_INFO("IMU", String(variantName()) + " at 0x" + String(addr, HEX) +
                        " (WHO_AM_I 0x" + String(chipId, HEX) + ")");
        return true;
    }

    return false;
}

bool MpuDriver::readAccel(float& ax, float& ay, float& az) {
    if (!initialised || !wire) return false;

    wire->beginTransmission(addr);
    wire->write(REG_ACCEL_XOUT_H);
    if (wire->endTransmission(false) != 0) return false;
    if (wire->requestFrom((int)addr, 6) != 6) return false;

    int16_t rx = (int16_t)((wire->read() << 8) | wire->read());
    int16_t ry = (int16_t)((wire->read() << 8) | wire->read());
    int16_t rz = (int16_t)((wire->read() << 8) | wire->read());

    ax = rx / accelScale;
    ay = ry / accelScale;
    az = rz / accelScale;
    return true;
}
