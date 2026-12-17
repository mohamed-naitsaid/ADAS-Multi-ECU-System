#ifndef CANFRAME_H
#define CANFRAME_H

#include <cstdint>
#include <array>

struct CanFrame
{
    static constexpr std::uint32_t MaxStandardId = 0x7FF;
    static constexpr std::uint8_t MaxDlc = 8;

    std::uint32_t id = 0;

    std::uint8_t dlc = 8;

    std::array<std::uint8_t, 8> data{};

    bool isValid() const noexcept
    {
        return id <= MaxStandardId &&
               dlc <= MaxDlc;
    }
};

#endif