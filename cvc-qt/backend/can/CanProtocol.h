
#ifndef CANPROTOCOL_H
#define CANPROTOCOL_H

#include "CanFrame.h"

#include <algorithm>
#include <cmath>
#include <optional>

namespace CanProtocol
{

// ==========================================
// CAN IDENTIFIERS
// ==========================================

constexpr std::uint32_t ID_AEB    = 0x050;
constexpr std::uint32_t ID_TARGET = 0x070;
constexpr std::uint32_t ID_SPEED  = 0x080;
constexpr std::uint32_t ID_STATUS = 0x081;
constexpr std::uint32_t ID_DIAG = 0x082;
constexpr std::uint32_t ID_FRONT  = 0x100;

constexpr double Resolution = 0.1;

constexpr double MinDistanceCm = 2.0;
constexpr double MaxDistanceCm = 400.0;
constexpr double MaxTargetCmps = 200.0;

// ==========================================
// SIGNAL TYPES
// ==========================================

enum class AebCommand : std::uint8_t
{
    Normal  = 0,
    Braking = 1,
    Hold    = 2
};

struct FrontData
{
    double distanceCm;
    bool sensorValid;
};

struct TargetData
{
    double speedCmps;
    std::uint8_t commandFlags;
    std::uint8_t modeFlags;
};

// ==========================================
// LITTLE ENDIAN UTILITIES
// ==========================================

inline void writeU16(
    CanFrame& frame,
    std::uint16_t value)
{
    frame.data[0] = static_cast<std::uint8_t>(
        value & 0xFF);

    frame.data[1] = static_cast<std::uint8_t>(
        (value >> 8) & 0xFF);
}

inline std::uint16_t readU16(
    const CanFrame& frame)
{
    return static_cast<std::uint16_t>(
        static_cast<std::uint16_t>(
            frame.data[0]) |
        (static_cast<std::uint16_t>(
            frame.data[1]) << 8));
}

inline std::int32_t readI16(
    const CanFrame& frame)
{
    const std::int32_t raw = readU16(frame);

    return raw >= 32768
           ? raw - 65536
           : raw;
}

inline bool matches(
    const CanFrame& frame,
    std::uint32_t expectedId)
{
    return frame.isValid() &&
           frame.id == expectedId &&
           frame.dlc == 8;
}

// ==========================================
// FRONT ECU - 0x100
// ==========================================

inline CanFrame encodeFront(
    double distanceCm,
    bool sensorValid)
{
    CanFrame frame{};

    frame.id = ID_FRONT;
    frame.dlc = 8;

    const bool valid =
        sensorValid &&
        std::isfinite(distanceCm) &&
        distanceCm >= MinDistanceCm &&
        distanceCm <= MaxDistanceCm;

    double safeDistance = 0.0;

    if (std::isfinite(distanceCm))
    {
        safeDistance = std::clamp(
            distanceCm, 0.0, MaxDistanceCm);
    }

    const auto raw =
        static_cast<std::uint16_t>(
            std::lround(safeDistance * 10.0));

    writeU16(frame, raw);

    frame.data[2] = valid ? 0U : 1U;

    return frame;
}

inline std::optional<FrontData> decodeFront(
    const CanFrame& frame)
{
    if (!matches(frame, ID_FRONT))
    {
        return std::nullopt;
    }

    const double distance =
        readU16(frame) * Resolution;

    const bool valid =
        (frame.data[2] & 0x01U) == 0 &&
        distance >= MinDistanceCm &&
        distance <= MaxDistanceCm;

    return FrontData{
        distance,
        valid
    };
}

// ==========================================
// POWERTRAIN ECU - 0x080
// ==========================================

inline std::optional<CanFrame> encodeSpeed(
    double speedCmps)
{
    if (!std::isfinite(speedCmps) ||
        speedCmps < -3276.8 ||
        speedCmps > 3276.7)
    {
        return std::nullopt;
    }

    CanFrame frame{};

    frame.id = ID_SPEED;
    frame.dlc = 8;

    const auto raw =
        static_cast<std::int32_t>(
            std::lround(speedCmps * 10.0));

    writeU16(
        frame,
        static_cast<std::uint16_t>(raw));

    return frame;
}

inline std::optional<double> decodeSpeed(
    const CanFrame& frame)
{
    if (!matches(frame, ID_SPEED))
    {
        return std::nullopt;
    }

    return readI16(frame) * Resolution;
}

// ==========================================
// CVC TARGET COMMAND - 0x070
// ==========================================

inline std::optional<TargetData> decodeTarget(
    const CanFrame& frame)
{
    if (!matches(frame, ID_TARGET))
    {
        return std::nullopt;
    }

    const auto raw = readI16(frame);

    if (raw < -2000 || raw > 2000)
    {
        return std::nullopt;
    }

    return TargetData{
        raw * Resolution,
        frame.data[2],
        frame.data[3]
    };
}

// ==========================================
// CVC AEB COMMAND - 0x050
// ==========================================

inline std::optional<AebCommand> decodeAeb(
    const CanFrame& frame)
{
    if (!matches(frame, ID_AEB) ||
        frame.data[0] > 2U)
    {
        return std::nullopt;
    }

    return static_cast<AebCommand>(
        frame.data[0]);
}

}

#endif
