#pragma once

#include "ICanInterface.h"
#include <algorithm>
#include <cerrno>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>

#ifdef __linux__
#include <linux/can.h>
#include <linux/can/raw.h>
#include <linux/can/error.h>
#include <net/if.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

// Transport CAN classique pour le CVC. Utilisation dans un seul thread.
// open() ne configure ni le debit ni le transceiver : can0 doit etre configure
// dans Linux. send() confirme seulement la mise en file, jamais un ACK physique.
// Aucun mouvement n'est autorise par cette couche de transport.
class SocketCan final : public ICanInterface {
public:
    explicit SocketCan(std::string interfaceName = "can0")
        : name_(std::move(interfaceName)) {}
    ~SocketCan() override { close(); }
    SocketCan(const SocketCan&) = delete;
    SocketCan& operator=(const SocketCan&) = delete;

    bool open() override {
#ifdef __linux__
        if (isOpen()) return true;
        errno = 0;
        const unsigned index = ::if_nametoindex(name_.c_str());
        if (index == 0) { lastError_ = errno ? errno : ENODEV; return false; }
        fd_ = ::socket(PF_CAN, SOCK_RAW | SOCK_NONBLOCK | SOCK_CLOEXEC, CAN_RAW);
        if (fd_ < 0) { lastError_ = errno; return false; }
        // Standard data frames: CVC inputs plus Powertrain status and diagnostics.
        const can_filter filters[] = {
            {0x100U, CAN_SFF_MASK | CAN_EFF_FLAG | CAN_RTR_FLAG},
            {0x080U, CAN_SFF_MASK | CAN_EFF_FLAG | CAN_RTR_FLAG},
            {0x081U, CAN_SFF_MASK | CAN_EFF_FLAG | CAN_RTR_FLAG},
            {0x082U, CAN_SFF_MASK | CAN_EFF_FLAG | CAN_RTR_FLAG}
        };
        const int off = 0;
        const can_err_mask_t errors = CAN_ERR_BUSOFF | CAN_ERR_TX_TIMEOUT | CAN_ERR_CRTL;
        if (::setsockopt(fd_, SOL_CAN_RAW, CAN_RAW_FILTER, filters, sizeof(filters)) < 0 ||
            ::setsockopt(fd_, SOL_CAN_RAW, CAN_RAW_RECV_OWN_MSGS, &off, sizeof(off)) < 0 ||
            ::setsockopt(fd_, SOL_CAN_RAW, CAN_RAW_ERR_FILTER, &errors, sizeof(errors)) < 0) {
            return failOpen(errno);
        }
        sockaddr_can address{};
        address.can_family = AF_CAN;
        address.can_ifindex = static_cast<int>(index);
        if (::bind(fd_, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) < 0)
            return failOpen(errno);
        lastError_ = 0;
        return true;
#else
        return false;
#endif
    }
    void close() override {
#ifdef __linux__
        if (fd_ >= 0) { ::close(fd_); fd_ = -1; }
#endif
    }
    bool isOpen() const override { return fd_ >= 0; }
    int lastError() const { return lastError_; }
    std::uint64_t errorCount() const { return errorCount_; }
    const std::string& interfaceName() const { return name_; }

    bool send(const CanFrame& frame) override {
#ifdef __linux__
        if (!isOpen()) { record(ENOTCONN); return false; }
        if (frame.id > CAN_SFF_MASK || frame.dlc != 8 ||
            (frame.id != 0x050U && frame.id != 0x070U)) {
            record(EINVAL); return false;
        }
        can_frame native{};
        native.can_id = frame.id;
        native.len = frame.dlc;
        std::copy_n(frame.data.begin(), frame.dlc, native.data);
        const auto n = ::write(fd_, &native, sizeof(native));
        if (n != static_cast<ssize_t>(sizeof(native))) {
            const int e = n < 0 ? errno : EIO;
            record(e);
            if (e == ENETDOWN || e == ENODEV || e == EBADF) close();
            return false;
        }
        return true;
#else
        (void)frame;
        return false;
#endif
    }
    std::optional<CanFrame> receive() override {
#ifdef __linux__
        if (!isOpen()) return std::nullopt;
        // Bound the number of discarded malformed frames per call.
        for (unsigned i = 0; i < 32; ++i) {
            can_frame native{};
            const auto n = ::read(fd_, &native, sizeof(native));
            if (n < 0) {
                const int e = errno;
                if (e == EAGAIN || e == EWOULDBLOCK) return std::nullopt;
                if (e == EINTR) continue;
                record(e); close(); return std::nullopt;
            }
            if (n != static_cast<ssize_t>(sizeof(native))) {
                record(EIO); return std::nullopt;
            }
            if (native.can_id & CAN_ERR_FLAG) {
                record(EIO);
                if (native.can_id & CAN_ERR_BUSOFF) { close(); return std::nullopt; }
                continue;
            }
            auto frame = decodeNative(native);
            if (frame) return frame;
            record(EINVAL);
        }
#endif
        return std::nullopt;
    }
#ifdef __linux__
    static std::optional<CanFrame> decodeNative(const can_frame& native) {
        if (native.can_id > CAN_SFF_MASK || native.len != 8 ||
            (native.can_id != 0x100U && native.can_id != 0x080U &&
             native.can_id != 0x081U && native.can_id != 0x082U)) return std::nullopt;
        CanFrame frame{};
        frame.id = native.can_id;
        frame.dlc = native.len;
        std::copy_n(native.data, frame.dlc, frame.data.begin());
        return frame;
    }
#endif
private:
    std::string name_;
    int fd_ = -1;
    int lastError_ = 0;
    std::uint64_t errorCount_ = 0;
    void record(int e) { lastError_ = e; ++errorCount_; }
    bool failOpen(int e) { record(e); close(); return false; }
};
