#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
echo 'BANC UNIQUEMENT, roues soulevees et fixees, coupure physique accessible, zone libre, alimentation adaptee. Seulement apres validation DRY et firmware BENCH. Pas de deplacement libre.'
read -r -p 'Taper BANC pour confirmer: ' confirm
[ "$confirm" = BANC ] || exit 1
export ADAS_CAN_MODE=physical ADAS_BENCH_ENABLE=1
exec ./build-rpi/appADAS_Digital_Cockpit
