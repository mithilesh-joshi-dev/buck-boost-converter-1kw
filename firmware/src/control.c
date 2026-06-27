/**
 * control.c  —  Control law implementation
 *
 * Average-current-mode control:
 *   outer voltage PI  ->  current reference
 *   inner current PI  ->  duty for the active leg
 *
 * A small mode manager picks the buck or boost leg from Vbat vs Vbus
 * with hysteresis so the handover near 54 V doesn't chatter.
 *
 * Hardware-independent on purpose — unit-test it on a PC.
 */
#include "control.h"
#include "config.h"

/* ---- module state ---- */
static pi_t          s_vloop;   /* voltage loop  */
static pi_t          s_iloop;   /* current loop  */
static conv_state_t  s_state;
static conv_state_t  s_request;
static fault_t       s_fault;
static conv_leg_t    s_leg;     /* sticky leg, updated with hysteresis */

/* ------------------------------------------------------------------ */
/*  PI compensator                                                     */
/* ------------------------------------------------------------------ */
void pi_init(pi_t *p, float kp, float ki, float dt, float omin, float omax)
{
    p->kp = kp; p->ki = ki; p->dt = dt;
    p->integ = 0.0f;
    p->out_min = omin; p->out_max = omax;
}

void pi_reset(pi_t *p) { p->integ = 0.0f; }

float pi_step(pi_t *p, float error)
{
    /* Trapezoidal-free, conditional-integration anti-windup. */
    float integ = p->integ + p->ki * error * p->dt;
    float out   = p->kp * error + integ;

    if (out > p->out_max)      { out = p->out_max; }   /* clamp...      */
    else if (out < p->out_min) { out = p->out_min; }
    else                       { p->integ = integ; }   /* ...only commit integrator when not saturated */

    return out;
}

/* ------------------------------------------------------------------ */
/*  Lifecycle                                                          */
/* ------------------------------------------------------------------ */
void control_init(void)
{
    const float dt = 1.0f / (float)FCTRL_HZ;
    pi_init(&s_vloop, VLOOP_KP, VLOOP_KI, dt, -I_LIMIT_A, I_LIMIT_A);
    pi_init(&s_iloop, ILOOP_KP, ILOOP_KI, dt, DUTY_MIN,  DUTY_MAX);
    s_state   = ST_IDLE;
    s_request = ST_IDLE;
    s_fault   = FAULT_NONE;
    s_leg     = LEG_BUCK;
}

void control_request(conv_state_t want) { s_request = want; }

void control_clear_fault(void)
{
    if (s_state == ST_FAULT) {
        s_fault = FAULT_NONE;
        s_state = ST_IDLE;
        pi_reset(&s_vloop);
        pi_reset(&s_iloop);
    }
}

/* ------------------------------------------------------------------ */
/*  Helpers                                                            */
/* ------------------------------------------------------------------ */

/* Trip checks shared by all running states. Returns true if faulted. */
static bool check_faults(const meas_t *m)
{
    fault_t f = FAULT_NONE;
    if      (m->vbus > VBUS_OVP_V)            f = FAULT_OVP_BUS;
    else if (m->vbat > VBAT_OVP_V)            f = FAULT_OVP_BAT;
    else if (m->vbat < VBAT_UVP_V)            f = FAULT_UVP_BAT;
    else if (m->temp_c > OTP_TRIP_C)          f = FAULT_OTP;
    else if (m->iL >  I_TRIP_A || m->iL < -I_TRIP_A) f = FAULT_OCP;

    if (f != FAULT_NONE) {
        s_fault = f;
        s_state = ST_FAULT;
        return true;
    }
    return false;
}

/* Pick buck vs boost leg from Vbat relative to Vbus, with hysteresis. */
static void update_leg(const meas_t *m)
{
    if (m->vbat > m->vbus + MODE_HYST_V)      s_leg = LEG_BUCK;
    else if (m->vbat < m->vbus - MODE_HYST_V) s_leg = LEG_BOOST;
    /* else: inside the blend band -> keep the previous (sticky) leg. */
}

/* Map a battery<->bus duty into the duty for the currently active leg.
 * Both legs use the same control variable; the leg choice handles the
 * inversion. Inner-loop output IS the active-leg duty directly. */

/* ------------------------------------------------------------------ */
/*  Main tick                                                          */
/* ------------------------------------------------------------------ */
ctrl_out_t control_step(const meas_t *m)
{
    ctrl_out_t out = { .leg = s_leg, .duty = DUTY_MIN,
                       .pwm_enable = false, .state = s_state,
                       .fault = s_fault };

    /* FAULT is latched until explicitly cleared. */
    if (s_state == ST_FAULT) { out.state = ST_FAULT; out.fault = s_fault; return out; }

    /* Honor an enable/disable request. */
    if (s_request == ST_IDLE)      s_state = ST_IDLE;
    else if (s_state == ST_IDLE)   s_state = s_request;  /* arm */

    if (s_state == ST_IDLE) {
        pi_reset(&s_vloop); pi_reset(&s_iloop);
        out.state = ST_IDLE; out.pwm_enable = false;
        return out;
    }

    /* Any running state checks protection first. */
    if (check_faults(m)) { out.state = ST_FAULT; out.fault = s_fault; return out; }

    update_leg(m);

    float i_ref;
    switch (s_state) {
    case ST_DISCHARGE:
        /* Outer loop regulates Vbus -> current reference (battery->bus, +). */
        i_ref = pi_step(&s_vloop, VBUS_SETPOINT_V - m->vbus);
        break;

    case ST_CHARGE_CC:
        /* Constant current INTO battery (negative iL by our sign convention). */
        i_ref = -CHG_CC_A;
        if (m->vbat >= CHG_CV_V) { s_state = ST_CHARGE_CV; pi_reset(&s_vloop); }
        break;

    case ST_CHARGE_CV:
        /* Hold battery at CV target; current tapers. Terminate when low. */
        i_ref = pi_step(&s_vloop, CHG_CV_V - m->vbat); /* note: sign of plant */
        if (i_ref > -CHG_TERM_A) { s_state = ST_IDLE; out.pwm_enable = false;
                                   out.state = ST_IDLE; return out; }
        break;

    default:
        i_ref = 0.0f;
        break;
    }

    /* Inner current loop -> active-leg duty. */
    float duty = pi_step(&s_iloop, i_ref - m->iL);

    out.leg        = s_leg;
    out.duty       = duty;
    out.pwm_enable = true;
    out.state      = s_state;
    out.fault      = FAULT_NONE;
    return out;
}
