# ADAS Multi-ECU System

**CAN-based automotive ADAS demonstrator | STM32 · Raspberry Pi 5 · Qt · MATLAB/Simulink**

An academic three-ECU prototype combining obstacle detection, adaptive speed control, collision warning, emergency stop logic and a digital cockpit.

## Physical demonstrator

### ADAS digital cockpit

![Physical prototype with live ADAS digital cockpit](media/42072539-3f81-43e6-88e3-62eab346783c.jpg)

Physical multi-ECU prototype with live distance, wheel speed, adaptive cruise control and target-speed supervision.

### CAN network monitor

![Physical prototype with live CAN network monitor](media/bcfb111f-309d-497b-9eea-79df73d5fc6c.jpg)

Live CAN supervision showing ECU connectivity, received and transmitted frames, frame freshness and diagnostic counters. The monitor snapshot includes recorded software errors and timeout events.

## Features

- **ACC — Adaptive Cruise Control:** distance-based speed adaptation and preventive stopping.
- **FCW — Forward Collision Warning:** proximity and collision-risk indication.
- **AEB — Automatic Emergency Braking logic:** priority stop command and propulsion inhibition.
- **Closed-loop speed control:** PI controller, experimental feedforward, low-speed gain scheduling and anti-windup.
- **Digital cockpit:** live speed, distance, target speed, PWM, TTC, ADAS states and CAN diagnostics.

## System architecture

```mermaid
flowchart LR
    S[HC-SR04] --> F[Front ECU - STM32F103]
    F -->|CAN 0x100| C[CVC - Raspberry Pi 5]
    C --- Q[Qt Digital Cockpit]
    C -->|CAN 0x050 / 0x070| P[Powertrain ECU - STM32L4]
    P -->|PWM| M[L298N + DC motors]
    M --> E[Optical encoder]
    E --> P
    P -->|CAN 0x080 / 0x081| C
```

| ECU | Platform | Responsibility |
|---|---|---|
| Front | STM32F103C8T6, HC-SR04 | Obstacle distance acquisition |
| CVC | Raspberry Pi 5, SocketCAN, Qt 6, QML, C++ | Simulink-generated ADAS decision logic and supervision |
| Powertrain | NUCLEO-L4R5ZI-P, L298N, optical encoder | Embedded C closed-loop speed control |

The physical CAN network operates at **500 kbit/s**. The Powertrain actuation algorithm is implemented in C; generated model code is retained for CAN processing.

## CAN communication

| CAN ID | Signal |
|---|---|
| 0x100 | Obstacle distance |
| 0x050 | AEB command |
| 0x070 | Target speed |
| 0x080 | Measured speed |
| 0x081 | Powertrain status |
| 0x082 | Diagnostic fault |

## Experimental observations

Individual snapshots from the physical demonstrator:

| Scenario | Target | Measured speed | PWM |
|---|---:|---:|---:|
| Speed tracking | 50.0 cm/s | 49.2 cm/s | 47% |
| ACC at 57.4 cm obstacle distance | 11.6 cm/s | 11.7 cm/s | 22% |

In the ACC scenario, the driver target was 42 cm/s. These snapshots illustrate tracking and adaptation; they are not a complete validation campaign.

## Engineering approach

System modeling, model-based ADAS design, embedded software integration, CAN communication, closed-loop calibration, bench testing and digital supervision.

## Source code and technical documentation

| Component | Published files |
|---|---|
| Front ECU | [Application source](front-ecu/Core/Src/ADAS/front_ecu.c), [hardware header](front-ecu/Core/Inc/hw.h) |
| Powertrain ECU | [Motor, encoder and CAN integration](powertrain-ecu/Core/Src/ADAS/powertrain_ecu.c), [PI/feedforward controller](powertrain-ecu/Core/Src/ADAS/control.c), [controller interface](powertrain-ecu/Core/Inc/control.h), [hardware header](powertrain-ecu/Core/Inc/hw.h), [bench configuration](powertrain-ecu/Core/Inc/adas_config.h) |
| MIL | [Plant calibration parameters](models/vehicle_params.m) |
| Documentation | [CAN protocol](docs/CAN_PROTOCOL.md), [bench validation](docs/VALIDATION.md) |

The firmware files above are the supplied application sources, not complete independently buildable projects. Generated model code, device libraries and other build dependencies must be supplied with their applicable redistribution permissions. The final Qt project and binary Simulink model are still pending.

## Planned repository structure

```text
front-ecu/       # STM32 Front ECU firmware
powertrain-ecu/  # STM32 Powertrain firmware
cvc-qt/          # Raspberry Pi Qt/C++/QML application
models/          # Simulink and system models
docs/            # Architecture, wiring and validation notes
media/           # Authorized demonstration media
```

**Publication status:** Documentation and selected firmware sources are available. The complete buildable STM32 projects, final Qt application and binary Simulink model are still pending publication. The demonstration gallery includes photographs of the physical prototype.

## Scope and limitations

Academic supervised bench demonstrator, not a road-ready or safety-certified ADAS system. Use appropriately rated, current-limited power, secured raised wheels and an independent physical power cutoff. AEB demonstrates propulsion inhibition, not verified mechanical braking performance. Continuous high-duty operation, loaded performance and physical operation at 100 cm/s are not established by the observations above. Intermittent CAN TX queue saturation has been observed; interface reset is a recovery procedure, not a root-cause fix.

## Contributors

Academic team project — ENSA Berrechid, Automotive and Digital Solutions.

No repository license has been selected. Source and media redistribution rights must be verified before further publication.
