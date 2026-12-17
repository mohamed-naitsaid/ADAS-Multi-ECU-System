# Bench validation notes

## Test environment

Three physical ECUs connected by CAN at 500 kbit/s. The Powertrain uses an L298N motor driver and an optical encoder. Tests were performed on an educational prototype; results do not establish road safety or regulatory compliance.

## Representative cockpit observations

| Test | Driver target (cm/s) | Controller target (cm/s) | Measured speed (cm/s) | PWM |
|---|---:|---:|---:|---:|
| Speed tracking | 50.0 | 50.0 | 49.2 | 47% |
| Adaptive speed control, obstacle at 57.4 cm | 42.0 | 11.6 | 11.7 | 22% |

Absolute instantaneous tracking errors: 0.8 cm/s and 0.1 cm/s, respectively. These are individual observations, not statistical accuracy specifications.

## ACC behavior

In the observed demonstration profile, the CVC calculates a speed target using a 40 cm distance offset and a 1.5 s headway. The target is constrained by the driver request. Values below the characterized minimum of 5 cm/s become zero. This can produce a preventive stop before the FCW or AEB distance thresholds.

The demonstration distance thresholds are 15 cm for FCW and 5 cm for AEB. TTC-based intervention can occur earlier. The interface should distinguish proximity, actual AEB command state, preventive ACC stop, operator stop and faults.

## Safety and diagnostics

The bench implementation includes CAN command freshness monitoring, encoder supervision, priority AEB propulsion inhibition and operator STOP. AEB cutoff does not establish stopping distance or active mechanical braking performance.

Intermittent CAN TX queue saturation (ENOBUFS / errno 105) has been observed. Reinitializing the CAN interface restored communication in reported trials; root cause remains unresolved. GUI timing delays and ACK loss have also been observed.

## Validation limitations

- The provided snapshots demonstrate functionality at specific operating points, not repeatability over all operating conditions.
- Continuous operation at maximum PWM, loaded performance and actual 100 cm/s operation are not established.
- A complete set of raw logs, test cases and exact source revisions is still pending publication.
- Bench operation requires secured raised wheels, an independent physical power cutoff and appropriately rated current-limited power.

No road deployment or functional safety certification is claimed.
