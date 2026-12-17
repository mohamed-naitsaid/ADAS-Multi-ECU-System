
#ifndef VIRTUALCAN_H
#define VIRTUALCAN_H

#include "ICanInterface.h"

#include <queue>
#include <cstddef>

class VirtualCan final : public ICanInterface
{
public:

    static constexpr std::size_t QueueCapacity = 256;

    // Open virtual CAN interface
    bool open() override
    {
        m_open = true;
        return true;
    }

    // Close interface and clear queues
    void close() override
    {
        m_open = false;

        m_rxQueue = {};
        m_txQueue = {};
    }

    bool isOpen() const override
    {
        return m_open;
    }

    // CVC transmits a CAN frame
    bool send(const CanFrame& frame) override
    {
        if (!m_open ||
            !frame.isValid() ||
            m_txQueue.size() >= QueueCapacity)
        {
            return false;
        }

        m_txQueue.push(frame);

        return true;
    }

    // CVC receives a CAN frame
    std::optional<CanFrame> receive() override
    {
        if (!m_open || m_rxQueue.empty())
        {
            return std::nullopt;
        }

        CanFrame frame = m_rxQueue.front();

        m_rxQueue.pop();

        return frame;
    }

    // Inject frame from a simulated ECU
    bool injectRx(const CanFrame& frame)
    {
        if (!m_open ||
            !frame.isValid() ||
            m_rxQueue.size() >= QueueCapacity)
        {
            return false;
        }

        m_rxQueue.push(frame);

        return true;
    }

    // Retrieve frame transmitted by CVC
    std::optional<CanFrame> takeTx()
    {
        if (!m_open || m_txQueue.empty())
        {
            return std::nullopt;
        }

        CanFrame frame = m_txQueue.front();

        m_txQueue.pop();

        return frame;
    }

    // Queue diagnostics
    std::size_t pendingRx() const
    {
        return m_rxQueue.size();
    }

    std::size_t pendingTx() const
    {
        return m_txQueue.size();
    }

private:

    bool m_open = false;

    std::queue<CanFrame> m_rxQueue;

    std::queue<CanFrame> m_txQueue;
};

#endif
