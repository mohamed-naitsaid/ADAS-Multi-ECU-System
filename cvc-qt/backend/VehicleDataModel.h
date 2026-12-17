
#pragma once

#include <QObject>
#include <QTimer>
#include <QString>
#include <QVariantList>
#include <QVariantMap>
#include <QtGlobal>
#include <optional>
#include <chrono>
#include <cstdint>

#include "VehicleDynamics.h"
#include "PhysicalController.h"
#include "can/CanFrame.h"
#include "can/CanProtocol.h"
#include "can/VirtualCan.h"
#include "can/CanDiagnostics.h"
#include "can/CanSafetySupervisor.h"
#include "can/SocketCan.h"

class VehicleDataModel : public QObject
{
    Q_OBJECT

    // ADAS properties
    Q_PROPERTY(bool accActive READ accActive NOTIFY stateChanged)
    Q_PROPERTY(bool fcwActive READ fcwActive NOTIFY stateChanged)
    Q_PROPERTY(bool aebActive READ aebActive NOTIFY stateChanged)
    Q_PROPERTY(double ttc READ ttc NOTIFY stateChanged)
    Q_PROPERTY(double commandSpeedKmh READ commandSpeedKmh NOTIFY stateChanged)
    Q_PROPERTY(bool sensorValid READ sensorValid NOTIFY stateChanged)

    // Simulation properties
    Q_PROPERTY(bool automaticMode READ automaticMode WRITE setAutomaticMode NOTIFY stateChanged)
    Q_PROPERTY(double actualSpeedKmh READ actualSpeedKmh NOTIFY stateChanged)

    // CAN diagnostics
    Q_PROPERTY(qulonglong canRxCount READ canRxCount NOTIFY canDiagnosticsChanged)
    Q_PROPERTY(qulonglong canTxCount READ canTxCount NOTIFY canDiagnosticsChanged)
    Q_PROPERTY(qulonglong canErrorCount READ canErrorCount NOTIFY canDiagnosticsChanged)
    Q_PROPERTY(qulonglong canTimeoutEvents READ canTimeoutEvents NOTIFY canDiagnosticsChanged)
    Q_PROPERTY(QVariantList canFrames READ canFrames NOTIFY canDiagnosticsChanged)

    Q_PROPERTY(bool frontEcuOnline READ frontEcuOnline NOTIFY canDiagnosticsChanged)
    Q_PROPERTY(bool powertrainEcuOnline READ powertrainEcuOnline NOTIFY canDiagnosticsChanged)
    Q_PROPERTY(bool canBusOpen READ canBusOpen NOTIFY canDiagnosticsChanged)

    // CAN safety
    Q_PROPERTY(QString canSafetyState READ canSafetyState NOTIFY stateChanged)

    Q_PROPERTY(bool frontCanEnabled READ frontCanEnabled WRITE setFrontCanEnabled NOTIFY canFaultConfigChanged)
    Q_PROPERTY(bool speedCanEnabled READ speedCanEnabled WRITE setSpeedCanEnabled NOTIFY canFaultConfigChanged)

    Q_PROPERTY(bool benchMode READ benchMode CONSTANT)
    Q_PROPERTY(bool demo515 READ demo515 CONSTANT)
    Q_PROPERTY(bool benchActive READ benchActive NOTIFY stateChanged)
    Q_PROPERTY(bool benchReady READ benchReady NOTIFY stateChanged)
    Q_PROPERTY(QString benchStartHint READ benchStartHint NOTIFY stateChanged)
    Q_PROPERTY(int benchDurationMs READ benchDurationMs CONSTANT)
    Q_PROPERTY(int benchStartDistanceCm READ benchStartDistanceCm CONSTANT)
    Q_PROPERTY(bool aebResetReady READ aebResetReady NOTIFY stateChanged)
    Q_PROPERTY(int pwmPercent READ pwmPercent NOTIFY stateChanged)
    Q_PROPERTY(QString physicalStatus READ physicalStatus NOTIFY stateChanged)
    Q_PROPERTY(bool modelPreview READ modelPreview NOTIFY stateChanged)
    Q_PROPERTY(double modelTargetCmps READ modelTargetCmps NOTIFY stateChanged)
    Q_PROPERTY(int aebCommand READ aebCommand NOTIFY stateChanged)
    // Physical CAN properties
    Q_PROPERTY(bool physicalCan READ physicalCan CONSTANT)
    Q_PROPERTY(bool speedMeasurementValid READ speedMeasurementValid NOTIFY stateChanged)
    Q_PROPERTY(double measuredDistanceCm READ measuredDistanceCm NOTIFY stateChanged)

public:
    explicit VehicleDataModel(QObject *parent = nullptr);
    ~VehicleDataModel() override;

    // ADAS getters
    bool accActive() const;
    bool fcwActive() const;
    bool aebActive() const;
    double ttc() const;
    double commandSpeedKmh() const;
    bool sensorValid() const;

    // Simulation getters
    bool automaticMode() const;
    double actualSpeedKmh() const;

    Q_INVOKABLE void setAutomaticMode(bool enabled);

    Q_INVOKABLE void setSimulationInputs(
        double targetSpeedKmh,
        double actualSpeedKmh,
        double distanceCm,
        bool accRequested,
        bool sensorValid
    );

    Q_INVOKABLE void requestAebReset();
    Q_INVOKABLE void requestBenchAebReset();

    // CAN diagnostics getters
    qulonglong canRxCount() const;
    qulonglong canTxCount() const;
    qulonglong canErrorCount() const;
    qulonglong canTimeoutEvents() const;

    QVariantList canFrames() const;

    bool frontEcuOnline() const;
    bool powertrainEcuOnline() const;
    bool canBusOpen() const;

    // CAN safety
    QString canSafetyState() const;

    bool frontCanEnabled() const;
    bool speedCanEnabled() const;

    Q_INVOKABLE void setFrontCanEnabled(bool enabled);
    Q_INVOKABLE void setSpeedCanEnabled(bool enabled);
    Q_INVOKABLE void requestCanReset();

    bool benchMode() const { return m_benchMode; }
    bool demo515() const { return m_demo515; }
    bool benchActive() const { return m_gate.phase()!=Physical::Gate::Idle; }
    bool benchReady() const { return m_gate.canStart(m_inputs); }
    QString benchStartHint() const {
        const char* reason=m_gate.startBlock(m_inputs);
        return reason ? QString::fromLatin1(reason) : QStringLiteral("PRET - confirmation requise");
    }
    int benchDurationMs() const { return int(Physical::benchRunLimit(m_integrationProfile)); }
    int benchStartDistanceCm() const { return int(Physical::benchMinDistance(m_lab80)); }
    bool manualResetReady() const {
        return m_physicalCan && m_benchMode &&
            m_integrationProfile && m_inputs.healthy &&
            m_inputs.ack && !benchActive() &&
            m_inputs.pwmZero && m_status &&
            m_status->aeb == 2 &&
            !m_status->speedValid &&
            !m_inputs.speedValid &&
            (m_demo515 ? m_inputs.distance > 50.0 : m_inputs.distance >= benchStartDistanceCm());
    }

    bool aebResetReady() const {
        if (manualResetReady()) return true;
        return !m_physicalCan || (m_inputs.healthy && !benchActive() && m_inputs.pwmZero &&
            (m_demo515 ? m_inputs.distance > 50.0 : m_inputs.distance >= (m_benchMode ? benchStartDistanceCm() : 40)) &&
            (!m_benchMode || (m_inputs.speedValid && m_inputs.speed<=2)));
    }
    int pwmPercent() const { return m_pwm; }
    QString physicalStatus() const { return m_physicalStatus; }
    bool modelPreview() const { return m_physicalCan && !m_physicalSpeedValid; }
    double modelTargetCmps() const { return m_modelTarget; }
    int aebCommand() const { return m_aebCommand; }
    Q_INVOKABLE void setPhysicalInputs(double targetCmps, bool accRequested);
    Q_INVOKABLE void startBench();
    Q_INVOKABLE void stopBench();
    // Physical CAN getters
    bool physicalCan() const
    {
        return m_physicalCan;
    }

    bool speedMeasurementValid() const
    {
        return !m_physicalCan || m_physicalSpeedValid;
    }

    double measuredDistanceCm() const
    {
        return m_physicalCan
            ? m_measuredDistanceCm
            : m_distanceCm;
    }

signals:
    void stateChanged();
    void canDiagnosticsChanged();
    void canFaultConfigChanged();

private:

    // Main cyclic execution
    void step();
    void stepPhysicalCan();
    void publishCanState();
    void physicalStop();
    uint64_t clockMs() const;

    QTimer m_timer;

    // Simulation inputs
    double m_targetSpeedKmh = 0.0;
    double m_actualSpeedKmh = 0.0;
    double m_distanceCm = 100.0;

    bool m_accRequested = false;
    bool m_sensorValid = true;
    bool m_resetRequested = false;
    bool m_manualResetRequested = false;
    bool m_automaticMode = false;

    // ADAS outputs
    bool m_accActive = false;
    bool m_fcwActive = false;
    bool m_aebActive = false;

    double m_ttc = -1.0;
    double m_commandSpeedKmh = 0.0;

    // Virtual CAN
    VirtualCan m_can;

    // CAN diagnostics and safety
    CanDiagnostics m_canDiagnostics;
    CanSafetySupervisor m_canSafety;

    std::optional<CanFrame> m_lastAebTx;
    std::optional<CanFrame> m_lastTargetTx;

    unsigned m_diagLogTicks = 0;
    unsigned m_canUiTicks = 0;

    bool m_frontCanEnabled = true;
    bool m_speedCanEnabled = true;
    bool m_canRxMissing = false;
    bool m_canDataValid = false;
    bool m_canResetRequested = false;

    // Physical CAN
    bool m_physicalCan = false;
    bool m_benchMode = false;
    bool m_lab80 = false;
    bool m_integrationProfile = false;
    bool m_demo515 = false;
    Physical::Gate m_gate;
    Physical::Inputs m_inputs;
    std::optional<Physical::Status> m_status;
    bool m_diagFault = false;
    int m_pwm = -1, m_aebCommand = 2;
    double m_modelTarget = 0.0, m_driverTargetCmps = 0.0;
    unsigned m_modelCycles = 0;
    QString m_physicalStatus = QStringLiteral("WAITING");

    SocketCan m_socketCan{"can0"};

    // Latest received physical CAN frames
    std::optional<CanFrame> m_physicalFront;
    std::optional<CanFrame> m_physicalSpeed;

    std::optional<CanDiagnostics::Clock::time_point>
        m_lastPhysicalStep;

    bool m_physicalSpeedValid = false;
    double m_measuredDistanceCm = -1.0;
};
