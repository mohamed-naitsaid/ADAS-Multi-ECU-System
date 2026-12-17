#ifndef VEHICLEDYNAMICS_H
#define VEHICLEDYNAMICS_H

#include <algorithm>
#include <cmath>

class VehicleDynamics
{
public:

    static constexpr double Acceleration = 1.2;
    static constexpr double Deceleration = 1.8;
    static constexpr double AebDeceleration = 7.2;

    static constexpr double MaxSpeed = 8.0;
    static constexpr double SampleTime = 0.01;

    static double update(
        double actualSpeed,
        double commandSpeed,
        bool aebActive)
    {
        if (!std::isfinite(actualSpeed) ||
            !std::isfinite(commandSpeed))
        {
            return 0.0;
        }

        actualSpeed = std::clamp(
            actualSpeed, 0.0, MaxSpeed);

        commandSpeed = std::clamp(
            commandSpeed, 0.0, MaxSpeed);

        // Emergency braking
        if (aebActive)
        {
            return std::max(
                0.0,
                actualSpeed -
                AebDeceleration * SampleTime);
        }

        // Normal acceleration
        if (actualSpeed < commandSpeed)
        {
            return std::min(
                commandSpeed,
                actualSpeed +
                Acceleration * SampleTime);
        }

        // Normal deceleration
        if (actualSpeed > commandSpeed)
        {
            return std::max(
                commandSpeed,
                actualSpeed -
                Deceleration * SampleTime);
        }

        // Constant speed
        return actualSpeed;
    }
};

#endif