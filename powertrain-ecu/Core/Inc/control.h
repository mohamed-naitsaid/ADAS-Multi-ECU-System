#ifndef CONTROL_H
#define CONTROL_H

#include <stdint.h>

/* ==========================================
   CONFIGURATION DU POWERTRAIN
   ========================================== */

#define BENCH_FIXED_PWM_TEST  0

/* 0 = fonctionnement continu */
#define MOTOR_LIMIT_MS        0u

/* Surveillance de la communication */
#define CAN_TIMEOUT_MS        100u

/* Delai maximal de demarrage encodeur */
#define ENCODER_GRACE_MS      800u

/* Consignes en 0.1 cm/s */
#define TARGET_MIN_RAW        50u
#define TARGET_MAX_RAW        1000u

/* Configuration PWM */
#define PWM_START_MIN         24u
#define PWM_START_CMD         27u
#define PWM_RUN_MIN           18u
#define PWM_MAX_BENCH         100u
#define PWM_RAMP_STEP         5u

/* Parametres du regulateur PI */
#define SPEED_KP              0.003
#define SPEED_KI              0.005
#define SPEED_DT              0.01

/* Identifiant CAN */
#define CMD_ID                0x070u

/* ==========================================
   ETATS DU POWERTRAIN
   ========================================== */

enum
{
    WAIT_STOP,
    READY,
    RUNNING,
    LOCKED
};

/* ==========================================
   MOTIFS D'ARRET
   ========================================== */

enum
{
    NO_REASON,
    TIMEOUT,
    TIME_LIMIT,
    NO_ENCODER,
    BAD_FRAME,
    CAN_FAULT,
    AEB_STOP,
    MODE_STOP
};

/* ==========================================
   STRUCTURE DE CONTROLE
   ========================================== */

typedef struct
{
    uint8_t state;
    uint8_t duty;
    uint8_t reason;
    uint8_t measured;

    uint8_t seen_t;
    uint8_t seen_a;

    uint8_t aeb;
    uint8_t mode;
    uint8_t prime;

    uint16_t target;

    uint32_t tt;
    uint32_t ta;
    uint32_t start;

    double integral;

    uint8_t target_bytes[8];
    uint8_t aeb_bytes[8];

} Control;

/* ==========================================
   PROTOTYPES
   ========================================== */

void stop_lock(Control *c, uint8_t reason);

uint8_t fresh(const Control *c, uint32_t now);

int target_frame(Control *c,
                 uint32_t now,
                 const uint8_t b[8]);

int aeb_frame(Control *c,
              uint32_t now,
              const uint8_t b[8]);

void control_tick(Control *c,
                  uint32_t now,
                  uint8_t valid);

void control_step(Control *c,
                  uint32_t now,
                  uint8_t valid,
                  uint32_t speed,
                  uint8_t enabled);

#endif
