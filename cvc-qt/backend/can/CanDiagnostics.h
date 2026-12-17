
#ifndef CANDIAGNOSTICS_H
#define CANDIAGNOSTICS_H

#include "CanProtocol.h"

#include <array>
#include <chrono>
#include <optional>
#include <cstdint>

class CanDiagnostics
{
public:

    using Clock = std::chrono::steady_clock;
    using TimePoint = Clock::time_point;

    static constexpr auto Timeout =
        std::chrono::milliseconds(100);

    enum class Direction
    {
        Rx,
        Tx
    };

    struct FrameStats
    {
        std::uint32_t id;
        Direction direction;

        std::uint64_t count = 0;

        std::optional<CanFrame> lastFrame;

        TimePoint lastSeen{};

        bool timeoutActive = false;

        std::uint64_t timeoutCount = 0;
    };

    bool recordRx(
        const CanFrame& frame,
        TimePoint now = Clock::now())
    {
        return record(frame, Direction::Rx, now);
    }

    bool recordTx(
        const CanFrame& frame,
        TimePoint now = Clock::now())
    {
        return record(frame, Direction::Tx, now);
    }

    void recordError()
    {
        ++m_errors;
    }

    std::uint64_t rxCount() const
    {
        return m_rxCount;
    }

    std::uint64_t txCount() const
    {
        return m_txCount;
    }

    std::uint64_t errorCount() const
    {
        return m_errors;
    }

    std::uint64_t timeoutEvents() const
    {
        return m_timeoutEvents;
    }

    const FrameStats* stats(
        std::uint32_t id) const
    {
        for (const auto& entry : m_frames)
        {
            if (entry.id == id)
            {
                return &entry;
            }
        }

        return nullptr;
    }

    bool isFresh(
        std::uint32_t id,
        TimePoint now = Clock::now()) const
    {
        const auto* entry = stats(id);

        if (!entry ||
            !entry->lastFrame.has_value())
        {
            return false;
        }

        return now >= entry->lastSeen &&
               now - entry->lastSeen < Timeout;
    }

    std::optional<std::int64_t> ageMs(
        std::uint32_t id,
        TimePoint now = Clock::now()) const
    {
        const auto* entry = stats(id);

        if (!entry ||
            !entry->lastFrame.has_value() ||
            now < entry->lastSeen)
        {
            return std::nullopt;
        }

        return std::chrono::duration_cast<
            std::chrono::milliseconds>(
                now - entry->lastSeen
            ).count();
    }

    // =====================================
    // TIMEOUT EVENT MONITORING
    // =====================================

    void pollTimeouts(
        TimePoint now = Clock::now())
    {
        for (auto& entry : m_frames)
        {
            if (entry.direction != Direction::Rx || entry.id == CanProtocol::ID_DIAG)
            {
                continue;
            }

            if (!entry.lastFrame.has_value())
            {
                continue;
            }

            const bool timedOut =
                now >= entry.lastSeen &&
                now - entry.lastSeen >= Timeout;

            if (timedOut && !entry.timeoutActive)
            {
                ++entry.timeoutCount;
                ++m_timeoutEvents;
            }

            entry.timeoutActive = timedOut;
        }
    }

private:

    bool record(
        const CanFrame& frame,
        Direction direction,
        TimePoint now)
    {
        for (auto& entry : m_frames)
        {
            if (entry.id != frame.id)
            {
                continue;
            }

            if (entry.direction != direction ||
                !CanProtocol::matches(
                    frame, entry.id))
            {
                recordError();
                return false;
            }

            ++entry.count;

            entry.lastFrame = frame;
            entry.lastSeen = now;

            // Communication recovered
            entry.timeoutActive = false;

            if (direction == Direction::Rx)
            {
                ++m_rxCount;
            }
            else
            {
                ++m_txCount;
            }

            return true;
        }

        recordError();

        return false;
    }

    std::uint64_t m_rxCount = 0;
    std::uint64_t m_txCount = 0;
    std::uint64_t m_errors = 0;
    std::uint64_t m_timeoutEvents = 0;

    std::array<FrameStats, 6> m_frames{{
        {
            CanProtocol::ID_FRONT,
            Direction::Rx,
            0, std::nullopt, {}, false, 0
        },
        {
            CanProtocol::ID_SPEED,
            Direction::Rx,
            0, std::nullopt, {}, false, 0
        },
        {
            CanProtocol::ID_STATUS, Direction::Rx,
            0, std::nullopt, {}, false, 0
        },
        {
            CanProtocol::ID_DIAG, Direction::Rx,
            0, std::nullopt, {}, false, 0
        },
        {
            CanProtocol::ID_AEB,
            Direction::Tx,
            0, std::nullopt, {}, false, 0
        },
        {
            CanProtocol::ID_TARGET,
            Direction::Tx,
            0, std::nullopt, {}, false, 0
        }
    }};
};

#endif
