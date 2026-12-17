# CAN interface

This document records the interface observed during the physical bench integration. It is not a certified network specification or a substitute for the final firmware.

- Classical CAN, 500 kbit/s.
- Front ECU: STM32F103C8T6, ultrasonic distance acquisition.
- Central Vehicle Controller (CVC): Raspberry Pi 5, SocketCAN.
- Powertrain ECU: STM32L4, closed-loop motor control.

| Identifier (hex) | Producer | Purpose |
|---|---|---|
| 100 | Front | Obstacle distance and sensor status |
| 050 | CVC | AEB / safety state command |
| 070 | CVC | Speed target and authorization |
| 080 | Powertrain | Encoder-derived speed |
| 081 | Powertrain | Status feedback |
| 082 | Powertrain | Diagnostic fault |

## Observed payload conventions

All commands listed here use eight data bytes. Multi-byte speed values are little-endian, with a resolution of 0.1 cm/s.

- **0x050:** byte 0 reports the requested state (0 normal, 1 braking request, 2 hold). Remaining bytes are zero in the observed interface.
- **0x070:** bytes 0–1 encode the target speed. Additional bytes carry mode and authorization information. A zero target requests propulsion inhibition.
- **0x080:** the measured speed value is repeated in bytes 0–1, 2–3 and 4–5; bytes 6–7 are zero. Validity must be checked against status feedback.
- **0x081:** byte 0 is the observed protocol marker B1; byte 1 command validity; byte 2 PWM percent; byte 3 AEB state; byte 4 speed validity; byte 5 fault; byte 6 motor enable; byte 7 reserved.
- Detailed Front ECU and diagnostic payloads will be documented from the final source files.

## Supervision

The Powertrain monitors the freshness of the target and AEB frames with a 100 ms timeout. Encoder faults and AEB requests inhibit propulsion. The cockpit displays live CAN data and controller status. A missing measurement is not proof of standstill.

## Passive monitoring

On the Raspberry Pi, with can0 configured:

```bash
ip -details -statistics link show can0
tc -s qdisc show dev can0
candump -ta -x 'can0,100:7FF,050:7FF,070:7FF,080:7FF,081:7FF,082:7FF'
```

Do not inject commands while the live controller is operating. This project is a supervised educational bench demonstrator, not a road-vehicle controller.
