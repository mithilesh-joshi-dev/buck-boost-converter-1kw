/**
 * control.h  —  Control law: PI compensators, mode manager, state machine
 *
 * Pure logic, no hardware dependencies, so it can be unit-tested on a PC.
 * main.c feeds it measurements and applies the duty it returns.
 */
#ifndef CONTROL_H
#define CONTROL_H

#include <stdint.h>
#include <stdbool.h>

/* Which half-bridge leg should be modulated this cycle. */
typedef enum {
    LEG_BUCK,    /* Vbat > Vbus : bus leg static (Q3 on), modulate battery leg */
    LEG_BOOST,   /* Vbat < Vbus : battery leg static (Q1 on), modulate bus leg */
} conv_leg_t;

/* Top-level operating state. */
typedef enum {
    ST_IDLE,        /* PWM disabled, waiting for enable             */
    ST_DISCHARGE,   /* battery -> bus, regulate Vbus to setpoint    */
    ST_CHARGE_CC,   /* bus -> battery, constant current             */
    ST_CHARGE_CV,   /* bus -> battery, constant voltage taper       */
    ST_FAULT,       /* latched fault, PWM forced off                */
} conv_state_t;

typedef enum {
    FAULT_NONE = 0,
    FAULT_OCP,      /* overcurrent (HW break or SW backstop)        */
    FAULT_OVP_BUS,
    FAULT_OVP_BAT,
    FAULT_UVP_BAT,
    FAULT_OTP,      /* over-temperature                             */
} fault_t;

/* Live measurements handed to the controller each tick. */
typedef struct {
    float vbat;     /* V */
    float vbus;     /* V */
    float iL;       /* A, signed: + = battery->bus (discharge)      */
    float temp_c;   /* deg C */
} meas_t;

/* Result the controller produces each tick. */
typedef struct {
    conv_leg_t  leg;        /* which leg to modulate                */
    float       duty;       /* 0..1 for the modulated leg           */
    bool        pwm_enable; /* false => force outputs off           */
    conv_state_t state;
    fault_t      fault;
} ctrl_out_t;

/* A single PI compensator with anti-windup clamp. */
typedef struct {
    float kp, ki;           /* gains                                */
    float dt;               /* sample period (s)                    */
    float integ;            /* integrator accumulator               */
    float out_min, out_max; /* output clamp                         */
} pi_t;

void  pi_init(pi_t *p, float kp, float ki, float dt, float omin, float omax);
float pi_step(pi_t *p, float error);
void  pi_reset(pi_t *p);

/* Controller lifecycle. */
void control_init(void);
void control_request(conv_state_t want);   /* IDLE / DISCHARGE / CHARGE_CC */
void control_clear_fault(void);

/* Run one control tick at FCTRL_HZ. Returns what to drive. */
ctrl_out_t control_step(const meas_t *m);

#endif /* CONTROL_H */
