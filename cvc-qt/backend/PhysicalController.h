#pragma once
#include "can/CanProtocol.h"
#include <optional>
#include <cmath>
#include <algorithm>
#include <cstdint>
#include <cstdio>

// Contract of the native Simulink STM32 Powertrain, marker B1 (not legacy D2).
namespace Physical {
struct Status { bool commands, speedValid, motorEnabled; unsigned pwm, aeb, fault; };
inline std::optional<Status> decodeStatus(const CanFrame& f) {
    const auto& b=f.data;
    if (!CanProtocol::matches(f,CanProtocol::ID_STATUS) || b[0]!=0xb1 ||
        b[1]>1 || b[2]>100 || b[3]>2 || b[4]>1 || b[6]>1 || b[7]!=0) return {};
    return Status{bool(b[1]),bool(b[4]),bool(b[6]),b[2],b[3],b[5]};
}
inline std::optional<double> decodeSpeed(const CanFrame& f) {
    const auto& b=f.data;
    if (!CanProtocol::matches(f,CanProtocol::ID_SPEED) || b[0]!=b[2] || b[0]!=b[4] ||
        b[1]!=b[3] || b[1]!=b[5] || b[6] || b[7] || CanProtocol::readU16(f)>2000) return {};
    return CanProtocol::readU16(f)/10.0;
}
inline CanFrame aeb(unsigned mode) { CanFrame f; f.id=CanProtocol::ID_AEB; f.data[0]=static_cast<uint8_t>(mode); return f; }
inline CanFrame target(double cmps, bool prime=false, unsigned brake=0) {
    CanFrame f; f.id=CanProtocol::ID_TARGET;
    const unsigned raw=std::isfinite(cmps)&&cmps>=5.0&&cmps<=100.0&&!brake ? unsigned(std::lround(cmps*10)) : 0;
    CanProtocol::writeU16(f,static_cast<uint16_t>(raw));
    f.data[2]=brake?3:1; f.data[3]=brake==2?6:brake?2:1; f.data[4]=raw&&prime?0xa5:0;
    return f;
}
inline constexpr double benchMinDistance(bool lab80) {
    return lab80 ? 70.0 : 100.0;
}

inline constexpr uint64_t benchRunLimit(bool integration) {
    return integration ? 0u : 1500u;
}

struct Inputs {
    bool labDistanceProfile=false;
    bool integrationProfile=false;
    bool demo515=false;
    bool healthy=false, ack=false, pwmZero=false, speedValid=false, modelReady=false;
    bool aebNormal=false; double distance=-1, speed=0, driver=0, modelTarget=0; unsigned modelAeb=2; bool dryDistanceProfile=false;
};
struct Output { CanFrame aebFrame, targetFrame; };
class Gate {
public:
    enum Phase { Idle, Prepare, Run };
    explicit Gate(bool motor=false): motor_(motor) {}
    const char* startBlock(const Inputs& i) const {
        if (!motor_) return "Mode DRY : propulsion inhibee";
        if (phase_!=Idle) return "Essai en cours";
        if (!i.healthy) return "Attente Front / Powertrain CAN";
        if (!i.ack) return "Attente commandes CAN fraiches";
        if (!i.pwmZero) return "Attente PWM nul";
        if (!std::isfinite(i.distance) || i.distance<benchMinDistance(i.labDistanceProfile))
            return "Distance de depart insuffisante";
        if (i.speedValid && (!std::isfinite(i.speed) || i.speed<0 || i.speed>2))
            return "Attente immobilisation";
        if (!i.modelReady) return "Attente modele CVC";
        if (i.modelAeb) return "AEB actif : reset requis";
        if (!std::isfinite(i.driver) || i.driver<12 || i.driver>100)
            return "Consigne hors plage 12-100 cm/s";
        if (!std::isfinite(i.modelTarget) || i.modelTarget<12 || i.modelTarget>100)
            return "Consigne initiale CVC hors plage 12-100 cm/s";
        return nullptr;
    }
    bool canStart(const Inputs& i) const { return startBlock(i)==nullptr; }
    bool start(const Inputs& i,uint64_t now) {
        if (!canStart(i)) return false;
        phase_=Prepare; since_=now; seenSpeed_=false;
        runLimit_=benchRunLimit(i.integrationProfile); return true;
    }
    void stop() { phase_=Idle; seenSpeed_=false; }
    Phase phase() const { return phase_; }
    Output step(const Inputs& i,uint64_t now) {
        auto traceStop = [&](const char* reason) {
            if (phase_ != Idle) {
                std::fprintf(stderr,
                    "ADAS_STOP_REASON=%s D=%.1f V=%.1f TARGET=%.1f SPEED_VALID=%d\n",
                    reason, i.distance, i.speed,
                    i.modelTarget, int(i.speedValid));
            }
        };

        const bool risk=i.distance<=(i.demo515 ? 5.0 : (i.dryDistanceProfile ? 10.0 : 25.0)) || (i.speedValid && i.distance/std::max(i.speed,5.0)<=0.8);
        unsigned brake= i.modelReady && i.modelAeb<=2 ? i.modelAeb : 2;
        if (risk && i.healthy) brake=i.speedValid&&i.speed>2?1:2;
        if (!i.healthy || !i.modelReady) { traceStop("CAN_OR_MODEL"); stop(); return safe(2); }
        if (brake) { traceStop("AEB_RISK"); stop(); return safe(brake); }
        if (!motor_) return i.ack ? Output{aeb(0),target(i.modelTarget)} : safe(0);
        if (phase_==Idle) return safe(2);
        if (!i.ack || !std::isfinite(i.driver) || !std::isfinite(i.modelTarget) || i.driver<12 || i.driver>100 ||
             i.modelTarget<5 || i.modelTarget>100 || now<since_) { 
            std::fprintf(stderr,
                "CVC_DETAIL ACK=%d DRIVER=%.3f MODEL=%.3f CLOCK_OK=%d\n",
                int(i.ack),
                i.driver,
                i.modelTarget,
                int(now >= since_));

            traceStop(
                !i.ack ? "ACK_LOST" :
                !std::isfinite(i.driver) ? "DRIVER_INVALID" :
                !std::isfinite(i.modelTarget) ? "MODEL_INVALID" :
                i.driver < 12 || i.driver > 100 ? "DRIVER_RANGE" :
                i.modelTarget < 5 || i.modelTarget > 100 ? "MODEL_RANGE" :
                "CLOCK_ERROR");
 stop(); return safe(2); }
        if (phase_==Prepare) {
            if (!i.pwmZero || i.distance<benchMinDistance(i.labDistanceProfile) || (i.speedValid&&i.speed>2)) { stop(); return safe(2); }
            if (now-since_<400) return safe(0);
            if (!i.aebNormal) { stop(); return safe(2); }
            phase_=Run; since_=now;
        }
        if ((runLimit_ != 0 && now-since_>=runLimit_) || (!i.speedValid && (seenSpeed_ || i.distance<benchMinDistance(i.labDistanceProfile) || now-since_>=650))) {
            traceStop((runLimit_ != 0 && now-since_>=runLimit_) ? "TIME_LIMIT" : "ENCODER");
            stop(); return safe(2);
        }
        seenSpeed_|=i.speedValid;
        return {aeb(0),target(i.modelTarget,true)};
    }
    static Output safe(unsigned brake=2) { return {aeb(brake),target(0,false,brake)}; }
private:
    bool motor_, seenSpeed_=false; Phase phase_=Idle; uint64_t since_=0, runLimit_=1500;
};
}
