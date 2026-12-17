#ifndef ICANINTERFACE_H
#define ICANINTERFACE_H

#include "CanFrame.h"

#include <optional>

class ICanInterface
{
public:

    virtual ~ICanInterface() = default;

    virtual bool open() = 0;

    virtual void close() = 0;

    virtual bool isOpen() const = 0;

    virtual bool send(
        const CanFrame& frame) = 0;

    virtual std::optional<CanFrame>
        receive() = 0;
};

#endif