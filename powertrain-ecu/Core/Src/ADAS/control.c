#include "control.h"
#include "POWERTRAIN_ECU_NODE.h"

/* ==========================================
   SECURITE ET SUPERVISION
   ========================================== */

void stop_lock(Control *c, uint8_t reason)
{
    c->state = LOCKED;
    c->duty = 0;
    c->reason = reason;
    c->measured = 0;
    c->integral = 0.0;
}

uint8_t fresh(const Control *c, uint32_t now)
{
    return c->seen_t &&
           c->seen_a &&
           now - c->tt < CAN_TIMEOUT_MS &&
           now - c->ta < CAN_TIMEOUT_MS;
}

static int zero_tail(const uint8_t *b, unsigned n)
{
    for (; n < 8; n++)
    {
        if (b[n])
            return 0;
    }

    return 1;
}

/* ==========================================
   RECEPTION CONSIGNE CAN 0x070
   ========================================== */

int target_frame(Control *c,
                 uint32_t now,
                 const uint8_t b[8])
{
    uint16_t raw =
        b[0] | ((uint16_t)b[1] << 8);

    /* Verification de la trame */

    if (raw > 2000u ||
        !zero_tail(b, 5) ||
        (b[4] != 0 && b[4] != 0xA5))
    {
        c->seen_t = 0;

        stop_lock(c, BAD_FRAME);

        return 0;
    }

    /* Sauvegarde de la trame */

    for (unsigned i = 0; i < 8; i++)
    {
        c->target_bytes[i] = b[i];
    }

    c->seen_t = 1;
    c->tt = now;

    c->target = raw;

    c->mode = b[2] == 1 && b[3] == 1;

    c->prime = b[4] == 0xA5;

    /* Consigne nulle : arret propulsion */

    if (!raw)
    {
        c->duty = 0;
        c->integral = 0.0;
        c->measured = 0;

        if (fresh(c, now) && c->aeb == 0)
        {
            c->state = READY;
            c->reason = NO_REASON;
        }
        else
        {
            stop_lock(c, AEB_STOP);
        }
    }

    /* Verification de la consigne */

    else if (!c->mode ||
             raw < TARGET_MIN_RAW ||
             raw > TARGET_MAX_RAW)
    {
        stop_lock(c, MODE_STOP);
    }

    return 1;
}

/* ==========================================
   RECEPTION AEB CAN 0x050
   ========================================== */

int aeb_frame(Control *c,
              uint32_t now,
              const uint8_t b[8])
{
    /* Verification de la trame AEB */

    if (b[0] > 2 || !zero_tail(b, 1))
    {
        c->seen_a = 0;
        c->aeb = 2;

        stop_lock(c, BAD_FRAME);

        return 0;
    }

    for (unsigned i = 0; i < 8; i++)
    {
        c->aeb_bytes[i] = b[i];
    }

    c->seen_a = 1;
    c->ta = now;

    c->aeb = b[0];

    /* AEB prioritaire sur toute commande */

    if (c->aeb)
    {
        stop_lock(c, AEB_STOP);
    }

    return 1;
}

/* ==========================================
   SURVEILLANCE PERIODIQUE
   ========================================== */

void control_tick(Control *c,
                  uint32_t now,
                  uint8_t valid)
{
    /* Surveillance CAN */

    if (!fresh(c, now))
    {
        stop_lock(c, TIMEOUT);
        return;
    }

    /* Surveillance AEB */

    if (c->aeb)
    {
        stop_lock(c, AEB_STOP);
        return;
    }

    if (c->state != RUNNING)
    {
        return;
    }

    /*
     * Limite temporelle optionnelle.
     *
     * MOTOR_LIMIT_MS = 0 :
     * fonctionnement continu.
     */

#if MOTOR_LIMIT_MS > 0

    if (now - c->start >= MOTOR_LIMIT_MS)
    {
        stop_lock(c, TIME_LIMIT);
        return;
    }

#endif

    /* Surveillance encodeur */

    if (!valid &&
        (c->measured ||
         now - c->start >= ENCODER_GRACE_MS))
    {
        stop_lock(c, NO_ENCODER);
        return;
    }

    /* Verification autorisation demarrage */

    if (!c->measured && !c->prime)
    {
        stop_lock(c, MODE_STOP);
        return;
    }
}

/* ==========================================
   TABLE DE CALIBRATION EXPERIMENTALE

   Vitesse : cm/s
   PWM     : %
   ========================================== */

static double pwm_feedforward(double speed)
{
    static const double v[] =
    {
         4.52,
         7.99,
        12.25,
        13.52,
        14.68,
        17.94,
        22.41,
        37.13
    };

    static const double p[] =
    {
        18.0,
        20.0,
        23.0,
        24.0,
        25.0,
        27.0,
        30.0,
        40.0
    };

    if (speed <= 0.0)
    {
        return 0.0;
    }

    if (speed <= v[0])
    {
        return p[0] / 100.0;
    }

    /* Interpolation lineaire */

    for (unsigned i = 1; i < 8; i++)
    {
        if (speed <= v[i])
        {
            double ratio =
                (speed - v[i - 1]) /
                (v[i] - v[i - 1]);

            return
                (p[i - 1] +
                 ratio * (p[i] - p[i - 1]))
                / 100.0;
        }
    }

    /*
     * Au-dela de la calibration :
     * Feedforward = 40 %.
     *
     * Le PI peut augmenter la commande
     * jusqu'a PWM_MAX_BENCH = 100 %.
     */

    return 0.40;
}

/* ==========================================
   REGULATEUR PI + FEEDFORWARD

   Periode : 10 ms
   ========================================== */

void control_step(Control *c,
                  uint32_t now,
                  uint8_t valid,
                  uint32_t speed,
                  uint8_t enabled)
{
    /* Surveillance generale */

    control_tick(c, now, valid);

    /* ======================================
       AUTORISATION DE DEMARRAGE
       ====================================== */

    if (c->state == READY &&
        c->target &&
        enabled)
    {
        if (!c->prime || !c->mode)
        {
            stop_lock(c, MODE_STOP);
        }
        else
        {
            c->state = RUNNING;
            c->start = now;
            c->measured = 0;
            c->integral = 0.0;
        }
    }

    uint8_t run =
        enabled &&
        c->state == RUNNING;

    /* ======================================
       INTERFACE MODELE SIMULINK
       ====================================== */

    POWERTRAIN_ECU_NODE_U.VehicleSpeed_cmps =
        valid ? (double)speed / 10.0 : 0.0;

    for (unsigned i = 0; i < 8; i++)
    {
        POWERTRAIN_ECU_NODE_U
            .RX_TARGET_Frame_0x070[i] =
                run ? c->target_bytes[i] : 0;

        POWERTRAIN_ECU_NODE_U
            .RX_AEB_Frame_0x050[i] =
                fresh(c, now) ?
                c->aeb_bytes[i] :
                (i == 0 ? 2 : 0);
    }

    /*
     * Modele Simulink conserve pour
     * le traitement des trames CAN.
     */

    POWERTRAIN_ECU_NODE_DW.Integrator_DSTATE =
        0.0;

    POWERTRAIN_ECU_NODE_step();

    POWERTRAIN_ECU_NODE_DW.Integrator_DSTATE =
        0.0;

    /* ======================================
       PRIORITE ABSOLUE A LA SECURITE
       ====================================== */

    if (!run ||
        !c->target ||
        c->aeb ||
        !fresh(c, now))
    {
        c->duty = 0;
        c->integral = 0.0;

        return;
    }

    /* ======================================
       DEMARRAGE PROGRESSIF
       ====================================== */

    if (!valid)
    {
        if (c->measured)
        {
            stop_lock(c, NO_ENCODER);
            return;
        }

        unsigned next =
            (unsigned)c->duty + PWM_RAMP_STEP;

        if (next > PWM_START_CMD)
        {
            next = PWM_START_CMD;
        }

        c->duty = (uint8_t)next;
        c->integral = 0.0;

        return;
    }

    c->measured = 1;

    /* ======================================
       CONSIGNE ET MESURE DE VITESSE
       ====================================== */

    double target =
        (double)c->target / 10.0;

    double measured =
        (double)speed / 10.0;

    double error =
        target - measured;

    /* ======================================
       FEEDFORWARD EXPERIMENTAL
       ====================================== */

    double ff = pwm_feedforward(target);

    /* ======================================
       GAIN SCHEDULING
       ====================================== */

    double kp = SPEED_KP;
    double ki = SPEED_KI;

    /* Adaptation a basse vitesse */

    if (target <= 8.0)
    {
        kp = 0.0003;
        ki = 0.0005;
    }

    /* ======================================
       CORRECTEUR PI
       ====================================== */

    double p = kp * error;

    double candidate =
        c->integral +
        ki * error * SPEED_DT;

    /*
     * PWM_MAX_BENCH = 100
     * max_u = 1.0
     */

    double max_u =
        PWM_MAX_BENCH / 100.0;

    double test_u =
        ff + p + candidate;

    /* ======================================
       ANTI-WINDUP
       ====================================== */

    if ((test_u >= 0.0 && test_u <= max_u) ||

        (test_u > max_u && error < 0.0) ||

        (test_u < 0.0 && error > 0.0))
    {
        c->integral = candidate;
    }

    /* ======================================
       COMMANDE FINALE
       ====================================== */

    double u =
        ff + p + c->integral;

    /* Saturation inferieure : 0 % */

    if (u < 0.0)
    {
        u = 0.0;
    }

    /* Saturation superieure : 100 % */

    if (u > max_u)
    {
        u = max_u;
    }

    /* Conversion en pourcentage PWM */

    c->duty =
        (uint8_t)(100.0 * u + 0.5);
}
