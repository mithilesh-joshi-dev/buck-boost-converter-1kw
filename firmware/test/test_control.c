/**
 * test_control.c  —  Host-side sanity tests for the control law.
 *
 * The controller in control.c is hardware-independent, so we can run it
 * against a crude plant model on a PC and confirm the loop converges and
 * the protection trips — long before any board exists.
 *
 *   cc -I../inc test_control.c ../src/control.c -o test_control && ./test_control
 */
#include <stdio.h>
#include <math.h>
#include "control.h"
#include "config.h"

/* Toy plant for a LOGIC/CONVERGENCE check — deliberately gentle and
 * monotonic (duty -> inductor current), NOT a switching-accurate model.
 * It exists to confirm the loop has the right sign and converges; real
 * gain tuning happens on the bench (config.h gains are first guesses). */
typedef struct { float vbus, vbat, iL; } plant_t;

static void plant_step(plant_t *p, const ctrl_out_t *o, float r_load)
{
    const float dt   = 1.0f / (float)FCTRL_HZ;
    const float Cbus = 1000e-6f;

    /* Inductor current relaxes (first-order) toward a value the duty
     * commands. ~22 A at full duty spans the operating range. */
    float iL_cmd = o->pwm_enable ? (22.0f * o->duty) : 0.0f;
    p->iL += (iL_cmd - p->iL) * 0.3f;

    /* Bus cap charged by iL, drained through a RESISTIVE load. The
     * Vbus/R term gives the bus its natural damping (a constant-current
     * load has none and makes any PI ring). */
    float i_bus = p->iL - p->vbus / r_load;
    p->vbus += (i_bus / Cbus) * dt;
    if (p->vbus < 0) p->vbus = 0;
}

static int g_pass = 0, g_fail = 0;
static void check(const char *name, int cond)
{
    printf("  [%s] %s\n", cond ? "PASS" : "FAIL", name);
    if (cond) g_pass++; else g_fail++;
}

int main(void)
{
    printf("control law tests (fctrl = %lu Hz)\n", (unsigned long)FCTRL_HZ);

    /* ---- Test 1: discharge regulates Vbus toward setpoint ---- */
    control_init();
    control_request(ST_DISCHARGE);
    plant_t p = { .vbus = 50.0f, .vbat = 56.0f, .iL = 0.0f };  /* buck-region start */
    ctrl_out_t o = {0};
    for (int k = 0; k < 40000; ++k) {
        meas_t m = { .vbat=p.vbat, .vbus=p.vbus, .iL=p.iL, .temp_c=30.0f };
        o = control_step(&m);
        plant_step(&p, &o, 5.4f /* ohm load ~= 10 A at 54 V */);
    }
    printf("  -> Vbus settled at %.2f V (target %.1f)\n", p.vbus, VBUS_SETPOINT_V);
    check("Vbus within +/-2 V of setpoint", fabsf(p.vbus - VBUS_SETPOINT_V) < 2.0f);
    check("not faulted while regulating", o.state == ST_DISCHARGE);

    /* ---- Test 2: leg selection follows Vbat vs Vbus ---- */
    control_init(); control_request(ST_DISCHARGE);
    meas_t hi = { .vbat=58.0f, .vbus=54.0f, .iL=0, .temp_c=30 };  /* buck */
    o = control_step(&hi);
    check("Vbat>Vbus selects BUCK leg", o.leg == LEG_BUCK);
    meas_t lo = { .vbat=48.0f, .vbus=54.0f, .iL=0, .temp_c=30 };  /* boost */
    o = control_step(&lo);
    check("Vbat<Vbus selects BOOST leg", o.leg == LEG_BOOST);

    /* ---- Test 3: overcurrent latches a fault and kills PWM ---- */
    control_init(); control_request(ST_DISCHARGE);
    meas_t oc = { .vbat=52.0f, .vbus=54.0f, .iL=I_TRIP_A + 5.0f, .temp_c=30 };
    o = control_step(&oc);
    check("overcurrent -> FAULT", o.state == ST_FAULT && o.fault == FAULT_OCP);
    check("fault forces PWM off", o.pwm_enable == false);

    /* ---- Test 4: over-voltage and over-temperature trip ---- */
    control_init(); control_request(ST_DISCHARGE);
    meas_t ov = { .vbat=52.0f, .vbus=VBUS_OVP_V + 1.0f, .iL=0, .temp_c=30 };
    check("bus OVP trips", control_step(&ov).fault == FAULT_OVP_BUS);
    control_init(); control_request(ST_DISCHARGE);
    meas_t ot = { .vbat=52.0f, .vbus=54.0f, .iL=0, .temp_c=OTP_TRIP_C + 5.0f };
    check("OTP trips", control_step(&ot).fault == FAULT_OTP);

    /* ---- Test 5: duty stays inside clamp ---- */
    check("duty within [MIN,MAX]", o.duty >= DUTY_MIN - 1e-6f && o.duty <= DUTY_MAX + 1e-6f);

    printf("\n%d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
