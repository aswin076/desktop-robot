#ifndef MPU_DRIVER_H
#define MPU_DRIVER_H

#include <Arduino.h>
#include <Wire.h>

// Minimal accelerometer driver for the MPU6050 family and its very common
// clones.
//
// Why this exists instead of Adafruit_MPU6050: that driver hard-rejects any
// part whose WHO_AM_I is not exactly 0x68, and most cheap "MPU6050" modules are
// MPU6500/MPU6880/MPU9250 dies reporting 0x70/0x71/0x73. They are
// register-compatible for configuration and accelerometer output, so rejecting
// them is a false negative. Adafruit_MPU6050 is declared `final`, so the check
// cannot be bypassed by subclassing.
//
// Only what the robot actually uses is implemented: accelerometer in g.
class MpuDriver {
public:
    enum class Variant : uint8_t { UNKNOWN, MPU6050, MPU6500, MPU9250, MPU9255 };

    MpuDriver();

    // Probes addr, then the alternate address, and configures whatever answers
    // with a recognised WHO_AM_I.
    bool begin(TwoWire* wire, uint8_t addr = 0x68);

    // Fills ax/ay/az in g. False if the transfer failed.
    bool readAccel(float& ax, float& ay, float& az);

    uint8_t readRegister(uint8_t reg, bool& ok);
    bool    writeRegister(uint8_t reg, uint8_t value);

    bool     ok() const { return initialised; }
    uint8_t  address() const { return addr; }
    uint8_t  whoAmI() const { return chipId; }
    Variant  variant() const { return chipVariant; }
    const char* variantName() const;

private:
    TwoWire* wire;
    uint8_t  addr;
    uint8_t  chipId;
    Variant  chipVariant;
    bool     initialised;
    float    accelScale;    // LSB per g

    bool configure();
    static Variant classify(uint8_t id);
};

#endif // MPU_DRIVER_H
