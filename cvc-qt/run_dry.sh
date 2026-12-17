#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
echo 'Batterie des moteurs DEBRANCHEE; firmware MOTOR_ENABLE=0; aucun autre CVC/script CAN.'
read -r -p 'Taper DRY pour confirmer: ' confirm
[ "$confirm" = DRY ] || exit 1
export ADAS_CAN_MODE=physical ADAS_BENCH_ENABLE=0
exec ./build-rpi/appADAS_Digital_Cockpit
