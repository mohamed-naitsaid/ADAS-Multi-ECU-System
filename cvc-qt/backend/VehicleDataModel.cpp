#include "VehicleDataModel.h"

#include <cmath>
#include <algorithm>
#include <QDebug>
#include <QByteArray>
#include <optional>
#include <QtGlobal>
#include <chrono>
#include <cstring>

extern "C" {
#include "CVC_NODE.h"
}
#ifdef __linux__
static_assert(sizeof(long)==8 && sizeof(void*)==8 && sizeof(real_T)==8,"CVC requires 64-bit Linux ABI");
#endif

// Constructor
VehicleDataModel::VehicleDataModel(QObject *parent)
    : QObject(parent)
{
    CVC_NODE_initialize();
    // Explicit opt-in: no fallback to simulated inputs in physical mode.
    m_physicalCan = qgetenv("ADAS_CAN_MODE") == "physical";
    m_benchMode = m_physicalCan && qgetenv("ADAS_BENCH_ENABLE") == "1";
    m_lab80 = m_benchMode && qEnvironmentVariableIntValue("ADAS_BENCH_LAB80")==1;
    m_integrationProfile = m_benchMode &&
        qEnvironmentVariableIntValue("ADAS_BENCH_INTEGRATION")==1;
    m_demo515 = m_benchMode && m_integrationProfile && m_lab80 &&
        qEnvironmentVariableIntValue("ADAS_BENCH_DEMO515")==1;
    m_gate = Physical::Gate(m_benchMode);
    if (m_physicalCan)
    {
        if (m_socketCan.open())
            qInfo() << "PHYSICAL CAN can0; bounded bench enabled:" << m_benchMode;
        else
            qWarning() << "PHYSICAL CAN OPEN FAILED:" << m_socketCan.lastError();
    }
    else
    {
        m_can.open();
        qInfo() << "VIRTUAL CAN INITIALIZED";
    }
    connect(&m_timer,
            &QTimer::timeout,
            this,
            &VehicleDataModel::step);

    m_timer.setTimerType(Qt::PreciseTimer);
    m_timer.setInterval(10);

    step();

    m_timer.start();

    qInfo() << "CVC BACKEND INITIALIZED";
}

// Destructor
VehicleDataModel::~VehicleDataModel()
{
    m_timer.stop();
    if (m_physicalCan) physicalStop();
    m_can.close();
    m_socketCan.close();

    CVC_NODE_terminate();
}

// Getters
bool VehicleDataModel::accActive() const
{
    return m_accActive;
}

bool VehicleDataModel::fcwActive() const
{
    return m_fcwActive;
}

bool VehicleDataModel::aebActive() const
{
    return m_aebActive;
}

double VehicleDataModel::ttc() const
{
    return m_ttc;
}

double VehicleDataModel::commandSpeedKmh() const
{
    return m_commandSpeedKmh;
}

bool VehicleDataModel::sensorValid() const
{
    return m_canDataValid;
}

// NEW: Simulation mode getter
bool VehicleDataModel::automaticMode() const
{
    return m_physicalCan || m_automaticMode;
}

// NEW: Actual vehicle speed getter
double VehicleDataModel::actualSpeedKmh() const
{
    return m_actualSpeedKmh;
}

// NEW: Change simulation mode
void VehicleDataModel::setAutomaticMode(bool enabled)
{
    if (m_physicalCan || m_automaticMode == enabled)
    {
        return;
    }

    m_automaticMode = enabled;

    qInfo() << "SIMULATION MODE:"
            << (enabled ? "AUTO" : "MANUAL");

    emit stateChanged();
}

// Receive simulation inputs from QML
void VehicleDataModel::setSimulationInputs(
    double targetSpeedKmh,
    double actualSpeedKmh,
    double distanceCm,
    bool accRequested,
    bool sensorValid)
{
    // Physical mode never accepts slider values as sensor measurements.
    if (m_physicalCan)
    {
        // All physical inputs must use setPhysicalInputs(), never sliders.
        return;
    }
    if (!std::isfinite(targetSpeedKmh) ||
        !std::isfinite(actualSpeedKmh) ||
        !std::isfinite(distanceCm))
    {
        m_targetSpeedKmh = 0.0;
        m_sensorValid = false;
        return;
    }

    m_targetSpeedKmh =
        std::clamp(targetSpeedKmh, 0.0, 8.0);

    // MANUAL mode:
    // Actual speed comes from the QML slider
    if (!m_automaticMode)
    {
        m_actualSpeedKmh =
            std::clamp(actualSpeedKmh, 0.0, 8.0);
    }

    m_distanceCm =
        std::clamp(distanceCm, 0.0, 400.0);

    m_accRequested = accRequested;

    m_sensorValid =
        sensorValid &&
        distanceCm >= 2.0 &&
        distanceCm <= 400.0;

    emit stateChanged();
}

void VehicleDataModel::requestBenchAebReset()
{
    if (manualResetReady())
        m_manualResetRequested = true;
}

// AEB reset request
void VehicleDataModel::requestAebReset()
{
    m_resetRequested = true;

    qInfo() << "AEB RESET REQUEST RECEIVED";
}

// Execute Simulink controller
void VehicleDataModel::step()
{
    if (m_physicalCan)
    {
        stepPhysicalCan();
        return;
    }
    const double speedCmps = m_actualSpeedKmh / 0.036;
    const double targetCmps = m_targetSpeedKmh / 0.036;

    CVC_NODE_U.DriverTargetSpeed_cmps = targetCmps;
    CVC_NODE_U.ACC_Enable = m_accRequested;

    // 1. Simulated ECU transmission (RX from the CVC perspective)
    const CanFrame frontFrame =
        CanProtocol::encodeFront(m_distanceCm, m_sensorValid);
    const auto speedFrame = CanProtocol::encodeSpeed(speedCmps);

    if (m_frontCanEnabled && !m_can.injectRx(frontFrame))
    {
        m_canDiagnostics.recordError();
    }

    if (m_speedCanEnabled)
    {
        if (!speedFrame.has_value() || !m_can.injectRx(*speedFrame))
        {
            m_canDiagnostics.recordError();
        }
    }

    // 2. CVC reception: only received frames supply Simulink inputs.
    bool frontReceived = false;
    bool speedReceived = false;
    std::optional<CanProtocol::FrontData> receivedFrontData;
    std::optional<double> receivedSpeedData;

    while (auto frame = m_can.receive())
    {
        if (!m_canDiagnostics.recordRx(*frame))
        {
            continue;
        }

        if (CanProtocol::matches(*frame, CanProtocol::ID_FRONT))
        {
            std::copy(frame->data.begin(), frame->data.end(),
                      CVC_NODE_U.RX_FRONT_Frame_0x100);
            receivedFrontData = CanProtocol::decodeFront(*frame);
            frontReceived = true;
        }
        else if (CanProtocol::matches(*frame, CanProtocol::ID_SPEED))
        {
            std::copy(frame->data.begin(), frame->data.end(),
                      CVC_NODE_U.RX_SPEED_Frame_0x080);
            receivedSpeedData = CanProtocol::decodeSpeed(*frame);
            speedReceived = true;
        }
    }

    const bool rxMissing = !frontReceived || !speedReceived;
    if (rxMissing != m_canRxMissing)
    {
        m_canRxMissing = rxMissing;
        if (rxMissing)
        {
            qWarning() << "CAN RX COMMUNICATION LOST";
        }
        else
        {
            qInfo() << "CAN RX COMMUNICATION RESTORED";
        }
    }

    // 3. Safety supervisor: validate received data, not slider values.
    m_canDataValid =
        m_can.isOpen() &&
        !rxMissing &&
        receivedFrontData.has_value() &&
        receivedFrontData->sensorValid &&
        receivedSpeedData.has_value();

    // Mark the model input invalid when CAN data cannot be trusted.
    if (!m_canDataValid)
    {
        std::fill_n(CVC_NODE_U.RX_FRONT_Frame_0x100, 8, 0);
        CVC_NODE_U.RX_FRONT_Frame_0x100[2] = 1U;
    }
    if (!speedReceived || !receivedSpeedData.has_value())
    {
        std::fill_n(CVC_NODE_U.RX_SPEED_Frame_0x080, 8, 0);
    }

    const bool safeToRearm =
        m_canDataValid &&
        std::abs(*receivedSpeedData) <= 2.0 &&
        std::abs(m_actualSpeedKmh) <= 0.072 &&
        std::abs(m_targetSpeedKmh) <= 0.001;

    const auto previousSafetyState = m_canSafety.state();
    const bool canResetRequested = m_canResetRequested;
    m_canSafety.update(m_canDataValid, safeToRearm, canResetRequested);
    m_canResetRequested = false;

    if (previousSafetyState != m_canSafety.state())
    {
        qInfo() << "CAN SAFETY STATE:" << m_canSafety.stateName();
    }
    if (canResetRequested)
    {
        const bool accepted =
            previousSafetyState == CanSafetySupervisor::State::AwaitingReset &&
            m_canSafety.drivingAllowed();
        qInfo() << (accepted ? "CAN RESET ACCEPTED" : "CAN RESET NOT ACCEPTED");
    }

    // 4. Execute the unchanged generated Simulink controller.
    CVC_NODE_U.AEB_Reset =
        m_resetRequested && m_canDataValid && m_canSafety.drivingAllowed();

    CVC_NODE_step();
    m_resetRequested = false;
    CVC_NODE_U.AEB_Reset = false;

    m_accActive = CVC_NODE_Y.ACC_Active;
    m_fcwActive = CVC_NODE_Y.FCW_Active;
    m_aebActive = CVC_NODE_Y.AEB_Active;
    m_commandSpeedKmh = std::clamp(CVC_NODE_Y.TargetSpeedCmd_cmps,0.0,200.0) * 0.036;

    // TTC is available only from valid CAN data received in this cycle.
    m_ttc = -1.0;
    if (m_canDataValid)
    {
        m_ttc = receivedFrontData->distanceCm /
                std::max(*receivedSpeedData, 5.0);
    }

    // 5. Copy the CAN TX frames generated by Simulink.
    CanFrame aebFrame{};
    aebFrame.id = CanProtocol::ID_AEB;
    aebFrame.dlc = 8;
    std::copy_n(CVC_NODE_Y.TX_AEB_Frame_0x050, 8, aebFrame.data.begin());

    CanFrame targetFrame{};
    targetFrame.id = CanProtocol::ID_TARGET;
    targetFrame.dlc = 8;
    std::copy_n(CVC_NODE_Y.TX_TARGET_Frame_0x070, 8, targetFrame.data.begin());

    // Inhibit driving until the CAN supervisor authorizes it.
    if (!m_canSafety.drivingAllowed())
    {
        targetFrame.data[0] = 0x00;
        targetFrame.data[1] = 0x00;
        m_commandSpeedKmh = 0.0;
    }

    const bool aebSent = m_can.send(aebFrame);
    const bool targetSent = m_can.send(targetFrame);

    if (aebSent)
    {
        m_canDiagnostics.recordTx(aebFrame);
    }
    else
    {
        m_canDiagnostics.recordError();
    }
    if (targetSent)
    {
        m_canDiagnostics.recordTx(targetFrame);
    }
    else
    {
        m_canDiagnostics.recordError();
    }
    if (!aebSent || !targetSent)
    {
        qWarning() << "CAN TX FAILURE";
    }

    // 6. Simulated Powertrain reception and decoding.
    std::optional<CanProtocol::AebCommand> receivedAeb;
    std::optional<CanProtocol::TargetData> receivedTarget;

    while (auto frame = m_can.takeTx())
    {
        if (frame->id == CanProtocol::ID_AEB)
        {
            receivedAeb = CanProtocol::decodeAeb(*frame);
        }
        else if (frame->id == CanProtocol::ID_TARGET)
        {
            receivedTarget = CanProtocol::decodeTarget(*frame);
        }
        else
        {
            continue;
        }

        auto& previous = frame->id == CanProtocol::ID_AEB
                         ? m_lastAebTx : m_lastTargetTx;
        if (!previous.has_value() || previous->data != frame->data)
        {
            const QByteArray payload(
                reinterpret_cast<const char*>(frame->data.data()), frame->dlc);
            qInfo().noquote()
                << (frame->id == CanProtocol::ID_AEB ? "CAN TX 0x050" : "CAN TX 0x070")
                << payload.toHex(' ').toUpper();
            previous = *frame;
        }
    }

    // 7. Automatic vehicle dynamics: commands come from CAN TX.
    if (m_automaticMode)
    {
        double canTargetSpeedKmh = 0.0;
        bool canEmergencyBrake = true;

        if (aebSent && targetSent && receivedAeb.has_value() && receivedTarget.has_value())
        {
            canEmergencyBrake = *receivedAeb != CanProtocol::AebCommand::Normal;
            if (!canEmergencyBrake)
            {
                canTargetSpeedKmh = std::clamp(receivedTarget->speedCmps * 0.036, 0.0, 7.2);
            }
        }

        m_actualSpeedKmh = VehicleDynamics::update(
            m_actualSpeedKmh, canTargetSpeedKmh, canEmergencyBrake);
    }

    publishCanState();
}

// Common diagnostics for both transports.
void VehicleDataModel::publishCanState()
{
    m_canDiagnostics.pollTimeouts();

    if (++m_diagLogTicks >= 100)
    {
        m_diagLogTicks = 0;
        qInfo() << "CAN DIAG"
                << "| RX:" << m_canDiagnostics.rxCount()
                << "| TX:" << m_canDiagnostics.txCount()
                << "| ERR:" << m_canDiagnostics.errorCount()
                << "| TIMEOUTS:" << m_canDiagnostics.timeoutEvents()
                << "| FRONT:"
                << (m_canDiagnostics.isFresh(CanProtocol::ID_FRONT) ? "ONLINE" : "TIMEOUT")
                << "| POWERTRAIN:"
                << (m_canDiagnostics.isFresh(m_physicalCan ? CanProtocol::ID_STATUS : CanProtocol::ID_SPEED) ? "ONLINE" : "TIMEOUT");
    }
    if (++m_canUiTicks >= 10)
    {
        m_canUiTicks = 0;
        emit canDiagnosticsChanged();
    }
    emit stateChanged();
}

qulonglong VehicleDataModel::canRxCount() const
{
    return m_canDiagnostics.rxCount();
}

qulonglong VehicleDataModel::canTxCount() const
{
    return m_canDiagnostics.txCount();
}

qulonglong VehicleDataModel::canErrorCount() const
{
    return m_canDiagnostics.errorCount();
}

bool VehicleDataModel::frontEcuOnline() const
{
    return canBusOpen() && m_canDiagnostics.isFresh(
        CanProtocol::ID_FRONT);
}

bool VehicleDataModel::powertrainEcuOnline() const
{
    return canBusOpen() && m_canDiagnostics.isFresh(
        m_physicalCan ? CanProtocol::ID_STATUS : CanProtocol::ID_SPEED);
}

bool VehicleDataModel::canBusOpen() const
{
    return m_physicalCan ? m_socketCan.isOpen() : m_can.isOpen();
}

QVariantList VehicleDataModel::canFrames() const
{
    QVariantList frames;

    const auto now =
        CanDiagnostics::Clock::now();

    const std::uint32_t ids[] = {
        CanProtocol::ID_FRONT,
        CanProtocol::ID_SPEED,
        CanProtocol::ID_STATUS,
        CanProtocol::ID_DIAG,
        CanProtocol::ID_AEB,
        CanProtocol::ID_TARGET
    };

    for (const auto id : ids)
    {
        if (!m_physicalCan && (id==CanProtocol::ID_STATUS || id==CanProtocol::ID_DIAG)) continue;
        const auto* stats =
            m_canDiagnostics.stats(id);

        if (!stats)
        {
            continue;
        }

        QVariantMap entry;

        entry["id"] =
            QStringLiteral("0x") +
            QString::number(id, 16)
                .rightJustified(3, '0')
                .toUpper();

        entry["direction"] =
            stats->direction ==
            CanDiagnostics::Direction::Rx
            ? QStringLiteral("RX")
            : QStringLiteral("TX");

        entry["count"] =
            QVariant::fromValue<qulonglong>(
                stats->count);

        entry["fresh"] =
            m_canDiagnostics.isFresh(id, now);

        const auto age =
            m_canDiagnostics.ageMs(id, now);

        entry["age"] =
            QVariant::fromValue<qlonglong>(
                age.value_or(-1));

        if (stats->lastFrame.has_value())
        {
            const auto& frame =
                *stats->lastFrame;

            QByteArray payload(
                reinterpret_cast<const char*>(
                    frame.data.data()),
                frame.dlc
            );

            entry["dlc"] =
                static_cast<int>(frame.dlc);

            entry["payload"] =
                QString::fromLatin1(
                    payload.toHex(' ').toUpper());

            entry["status"] =
                m_canDiagnostics.isFresh(id, now)
                ? QStringLiteral("FRESH")
                : QStringLiteral("TIMEOUT");
        }
        else
        {
            entry["dlc"] = 0;

            entry["payload"] =
                QStringLiteral("-- -- -- -- -- -- -- --");

            entry["status"] = id==CanProtocol::ID_DIAG ? QStringLiteral("EVENT ONLY") : QStringLiteral("WAITING");
        }

        frames.append(entry);
    }

    return frames;
}

bool VehicleDataModel::frontCanEnabled() const
{
    return m_frontCanEnabled;
}

bool VehicleDataModel::speedCanEnabled() const
{
    return m_speedCanEnabled;
}

void VehicleDataModel::setFrontCanEnabled(bool enabled)
{
    if (m_physicalCan || m_frontCanEnabled == enabled)
        return;

    m_frontCanEnabled = enabled;

    qInfo() << "FRONT ECU:"
            << (enabled ? "CONNECTED" : "DISCONNECTED");

    emit canFaultConfigChanged();
}

void VehicleDataModel::setSpeedCanEnabled(bool enabled)
{
    if (m_physicalCan || m_speedCanEnabled == enabled)
        return;

    m_speedCanEnabled = enabled;

    qInfo() << "POWERTRAIN ECU:"
            << (enabled ? "CONNECTED" : "DISCONNECTED");

    emit canFaultConfigChanged();
}

QString VehicleDataModel::canSafetyState() const
{
    if (m_physicalCan) return m_physicalStatus;
    return QString::fromLatin1(
        m_canSafety.stateName());
}

void VehicleDataModel::requestCanReset()
{
    if (m_physicalCan)
    {
        qInfo() << "CAN RESET INHIBITED: PHYSICAL BENCH";
        return;
    }
    m_canResetRequested = true;

    qInfo() << "CAN RESET REQUEST RECEIVED";
}
qulonglong VehicleDataModel::canTimeoutEvents() const
{
    return m_canDiagnostics.timeoutEvents();
}

// Real sensor path: no virtual frames or VehicleDynamics in physical mode.
uint64_t VehicleDataModel::clockMs() const {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        CanDiagnostics::Clock::now().time_since_epoch()).count();
}
void VehicleDataModel::setPhysicalInputs(double cmps,bool acc) {
    if (!m_physicalCan) return;
    m_driverTargetCmps=std::isfinite(cmps)?std::clamp(cmps,0.0,100.0):0.0;
    m_targetSpeedKmh=m_driverTargetCmps*0.036;
    m_accRequested=acc;
    if (cmps<12 || !std::isfinite(cmps)) stopBench();
}
void VehicleDataModel::startBench() {
    qInfo() << "START_DIAG"
            << "physical=" << m_physicalCan
            << "bench=" << m_benchMode
            << "lab80=" << m_inputs.labDistanceProfile
            << "healthy=" << m_inputs.healthy
            << "ack=" << m_inputs.ack
            << "pwmZero=" << m_inputs.pwmZero
            << "distance=" << m_inputs.distance
            << "speedValid=" << m_inputs.speedValid
            << "speed=" << m_inputs.speed
            << "modelReady=" << m_inputs.modelReady
            << "modelAeb=" << m_inputs.modelAeb
            << "driver=" << m_inputs.driver
            << "modelTarget=" << m_inputs.modelTarget
            << "phase=" << int(m_gate.phase())
            << "canStart=" << m_gate.canStart(m_inputs);

    if (m_physicalCan && m_gate.start(m_inputs,clockMs())) emit stateChanged();
}
void VehicleDataModel::physicalStop() {
    auto stop=Physical::Gate::safe();
    m_socketCan.send(stop.aebFrame); m_socketCan.send(stop.targetFrame);
    m_commandSpeedKmh=0; m_aebCommand=2;
}
void VehicleDataModel::stopBench() {
    m_gate.stop();
    m_commandSpeedKmh = 0.0;
    m_aebCommand = 2;

    // Periodic CAN scheduler handles safe commands.
    // Emergency AEB retains transmission priority.
    emit stateChanged();
}
extern "C" void CVC_NODE_setPrototypeDryProfile(int enabled);

void VehicleDataModel::stepPhysicalCan() {
    CVC_NODE_setPrototypeDryProfile(m_demo515 ? 2 : !m_benchMode);
    using Clock=CanDiagnostics::Clock;
    const auto now=Clock::now();
    const bool pause=m_lastPhysicalStep && now-*m_lastPhysicalStep>=std::chrono::milliseconds(50);
    const auto gapMs = m_lastPhysicalStep
        ? std::chrono::duration_cast<std::chrono::milliseconds>(
            now-*m_lastPhysicalStep).count() : 0;
    m_lastPhysicalStep=now;
    const auto oldErrors=m_socketCan.errorCount();
    unsigned count=0;
    bool bad=false;
    for (;count<64;++count) {
        auto f=m_socketCan.receive(); if (!f) break;
        if (!m_canDiagnostics.recordRx(*f)) { bad=true; continue; }
        switch (f->id) {
        case CanProtocol::ID_FRONT: m_physicalFront=*f; break;
        case CanProtocol::ID_SPEED:
            if (Physical::decodeSpeed(*f)) m_physicalSpeed=*f;
            else { m_physicalSpeed.reset(); bad=true; }
            break;
        case CanProtocol::ID_STATUS:
            m_status=Physical::decodeStatus(*f);
            if (!m_status) bad=true;
            else if (!m_status->speedValid) m_physicalSpeed.reset();
            break;
        case CanProtocol::ID_DIAG: m_diagFault=true; break;
        }
    }
    static auto lastReport = now - std::chrono::seconds(1);

    if (pause || count==64 || bad ||
        oldErrors!=m_socketCan.errorCount() ||
        now-lastReport>=std::chrono::seconds(1)) {
        lastReport=now;
        qInfo() << "CVC_DIAG"
                << "gap_ms=" << gapMs
                << "RX=" << count
                << "pause=" << pause
                << "bad=" << bad
                << "socket_error=" << m_socketCan.lastError()
                << "bench=" << m_benchMode
                << "timer=" << m_timer.interval();
    }

    if (pause || count==64 || oldErrors!=m_socketCan.errorCount() || bad) {
        if (m_gate.phase() != Physical::Gate::Idle) {
            qWarning() << "BACKEND_STOP_REASON=CAN_OR_TIMING"
                       << "gap_ms=" << gapMs
                       << "pause=" << pause
                       << "RX=" << count
                       << "bad=" << bad
                       << "socket_error=" << m_socketCan.lastError();
        }
        m_physicalFront.reset();m_physicalSpeed.reset();m_status.reset();m_gate.stop();
        m_canDiagnostics.recordError();
    }
    if (!m_canDiagnostics.isFresh(CanProtocol::ID_FRONT)) m_physicalFront.reset();
    if (!m_canDiagnostics.isFresh(CanProtocol::ID_SPEED)) m_physicalSpeed.reset();
    if (!m_canDiagnostics.isFresh(CanProtocol::ID_STATUS)) m_status.reset();
    const auto front=m_physicalFront?CanProtocol::decodeFront(*m_physicalFront):std::nullopt;
    const auto speed=m_physicalSpeed?Physical::decodeSpeed(*m_physicalSpeed):std::nullopt;
    const bool frontOk=front && front->sensorValid;
    const bool statusOk=m_status && !m_status->fault && !m_diagFault &&
        m_status->motorEnabled==m_benchMode && (m_benchMode || !m_status->pwm);
    m_physicalSpeedValid=statusOk && m_status->speedValid && speed.has_value();
    m_measuredDistanceCm=frontOk?front->distanceCm:-1.0;
    m_actualSpeedKmh=m_physicalSpeedValid?*speed*0.036:0.0;
    m_pwm=m_status?int(m_status->pwm):-1;
    m_canDataValid=m_socketCan.isOpen() && frontOk && statusOk;
    // Missing speed at standstill: use zero for a clearly labelled model preview,
    // never report it as measured. Gate allows only a bounded, explicit startup.
    const bool active=benchActive();
    const bool lab80 = m_lab80;
    const bool resetAllowed=m_canDataValid && !active && m_status->pwm==0 &&
        (m_demo515 ? front->distanceCm > 50.0 : front->distanceCm >= (m_benchMode ? Physical::benchMinDistance(lab80) : 40.0)) && (!m_benchMode || (m_physicalSpeedValid && *speed<=2));
    CVC_NODE_U.DriverTargetSpeed_cmps=m_driverTargetCmps;
    CVC_NODE_U.ACC_Enable=m_accRequested;
    const bool manualAllowed =
        m_benchMode && m_integrationProfile &&
        m_canDataValid && !active &&
        m_status->commands && m_status->aeb == 2 &&
        m_status->pwm == 0 &&
        !m_status->speedValid && !m_physicalSpeedValid &&
        (m_demo515 ? front->distanceCm > 50.0 : front->distanceCm >= Physical::benchMinDistance(lab80));

    CVC_NODE_U.AEB_Reset =
        (m_resetRequested && resetAllowed) ||
        (m_manualResetRequested && manualAllowed);

    m_manualResetRequested = false;
    m_resetRequested=false;
    if (frontOk) {
        std::copy_n(m_physicalFront->data.begin(),8,CVC_NODE_U.RX_FRONT_Frame_0x100);
        if (m_physicalSpeedValid) std::copy_n(m_physicalSpeed->data.begin(),8,CVC_NODE_U.RX_SPEED_Frame_0x080);
        else std::fill_n(CVC_NODE_U.RX_SPEED_Frame_0x080,8,0);
        CVC_NODE_step();
        m_modelCycles=std::min(m_modelCycles+1,2u);
        m_accActive=CVC_NODE_Y.ACC_Active;
        m_fcwActive=CVC_NODE_Y.FCW_Active;
        m_aebActive=CVC_NODE_Y.AEB_Active;
        m_modelTarget=std::isfinite(CVC_NODE_Y.TargetSpeedCmd_cmps)?CVC_NODE_Y.TargetSpeedCmd_cmps:0;
    } else {
        m_modelCycles=0; m_accActive=false;m_fcwActive=false;m_modelTarget=0;
    }
    CVC_NODE_U.AEB_Reset=false;
    m_ttc=frontOk&&m_physicalSpeedValid?front->distanceCm/std::max(*speed,5.0):-1.0;
    m_inputs={};
    m_inputs.healthy=m_canDataValid; m_inputs.ack=statusOk&&m_status->commands;
    m_inputs.aebNormal=statusOk&&m_status->aeb==0;
    m_inputs.pwmZero=statusOk&&!m_status->pwm; m_inputs.speedValid=m_physicalSpeedValid;
    m_inputs.modelReady=m_modelCycles>=2; m_inputs.distance=m_measuredDistanceCm;
    m_inputs.speed=m_physicalSpeedValid?*speed:0; m_inputs.driver=m_driverTargetCmps;
    m_inputs.modelTarget=m_modelTarget;m_inputs.modelAeb=m_aebActive?CVC_NODE_Y.TX_AEB_Frame_0x050[0]:0;
    m_inputs.dryDistanceProfile = !m_benchMode;
    m_inputs.labDistanceProfile = lab80;
    m_inputs.integrationProfile = m_integrationProfile;
    m_inputs.demo515 = m_demo515;
    auto output=m_gate.step(m_inputs,clockMs());
    m_aebCommand=output.aebFrame.data[0];
    bool a = true;
    bool t = true;
    bool targetAttempted = false;

    if (!m_benchMode) {
        // DRY: alternate CAN frames without blocking the CVC.
        static auto lastDryTx =
            now - std::chrono::milliseconds(20);
        static bool sendAebNext = true;

        if (now - lastDryTx >= std::chrono::milliseconds(20)) {
            lastDryTx = now;

            if (sendAebNext) {
                a = m_socketCan.send(output.aebFrame);
                if (a)
                    m_canDiagnostics.recordTx(output.aebFrame);
                else
                    m_canDiagnostics.recordError();

                sendAebNext = !a;
            } else {
                targetAttempted = true;
                t = m_socketCan.send(output.targetFrame);

                if (t)
                    m_canDiagnostics.recordTx(output.targetFrame);
                else
                    m_canDiagnostics.recordError();

                sendAebNext = true;
            }
        }
    } else {
        // BENCH: paced CAN with emergency AEB priority.
        static auto lastBenchTx =
            now - std::chrono::milliseconds(20);

        static bool benchAebNext = true;
        static unsigned lastBenchAeb = 3;

        const unsigned requestedAeb =
            output.aebFrame.data[0];

        const bool urgentAeb =
            requestedAeb != 0 && lastBenchAeb == 0;

        const bool due =
            now - lastBenchTx >= std::chrono::milliseconds(20);

        if (due || urgentAeb) {
            lastBenchTx = now;

            if (urgentAeb || benchAebNext ||
                lastBenchAeb != requestedAeb) {

                a = m_socketCan.send(output.aebFrame);

                if (a) {
                    m_canDiagnostics.recordTx(output.aebFrame);
                    lastBenchAeb = requestedAeb;
                    benchAebNext = false;
                } else {
                    m_canDiagnostics.recordError();
                    lastBenchAeb = 3;
                    benchAebNext = true;
                }

            } else {
                targetAttempted = true;

                t = m_socketCan.send(output.targetFrame);

                if (t)
                    m_canDiagnostics.recordTx(output.targetFrame);
                else {
                    m_canDiagnostics.recordError();
                    lastBenchAeb = 3;
                }

                benchAebNext = true;
            }
        }
    }

    if (!a || !t)
        m_commandSpeedKmh = 0.0;
    else if (targetAttempted)
        m_commandSpeedKmh =
            CanProtocol::readU16(output.targetFrame)*0.1*0.036;

    if (!a||!t) {
        if (m_gate.phase() != Physical::Gate::Idle)
            qWarning() << "BACKEND_STOP_REASON=TX_ERROR"
                       << m_socketCan.lastError();
        m_gate.stop();m_inputs.healthy=false;m_canDataValid=false;m_physicalSpeedValid=false;
        m_physicalStatus="TX ERROR";
        m_commandSpeedKmh = 0.0;
        m_aebCommand = 2;
        // Safe frames sent by the periodic scheduler.
        // No immediate retransmission on a full TX queue.
    } else if (!m_canDataValid) {
        m_physicalStatus=m_diagFault?"ECU FAULT":m_status&&m_status->motorEnabled!=m_benchMode?"MODE MISMATCH":"WAIT / FAULT";
    } else if (!m_benchMode) m_physicalStatus="DRY";
    else if (m_gate.phase()==Physical::Gate::Prepare) m_physicalStatus="ARMING";
    else if (m_gate.phase()==Physical::Gate::Run) m_physicalStatus="BENCH RUN";
    else m_physicalStatus="BENCH STOP";
    publishCanState();
}
