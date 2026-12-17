
#ifndef CANSAFETYSUPERVISOR_H
#define CANSAFETYSUPERVISOR_H

#include <cstdint>

class CanSafetySupervisor
{
public:

    enum class State : std::uint8_t
    {
        Startup,
        Normal,
        Degraded,
        AwaitingReset
    };

    void update(
        bool communicationHealthy,
        bool safeToRearm,
        bool resetRequested)
    {
        // Communication failure has highest priority
        if (!communicationHealthy)
        {
            m_state = State::Degraded;
            return;
        }

        switch (m_state)
        {
            case State::Startup:

                m_state = State::Normal;
                break;

            case State::Normal:

                break;

            case State::Degraded:

                // Communication restored,
                // but driving remains inhibited
                m_state = State::AwaitingReset;
                break;

            case State::AwaitingReset:

                if (resetRequested && safeToRearm)
                {
                    m_state = State::Normal;
                }

                break;
        }
    }

    State state() const noexcept
    {
        return m_state;
    }

    bool drivingAllowed() const noexcept
    {
        return m_state == State::Normal;
    }

    const char* stateName() const noexcept
    {
        switch (m_state)
        {
            case State::Startup:
                return "STARTUP";

            case State::Normal:
                return "NORMAL";

            case State::Degraded:
                return "DEGRADED";

            case State::AwaitingReset:
                return "AWAITING RESET";
        }

        return "UNKNOWN";
    }

private:

    State m_state = State::Startup;
};

#endif

