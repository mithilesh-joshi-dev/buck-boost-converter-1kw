/**
 * config.h  —  Design constants & board map
 * 1 kW bidirectional 4-switch buck-boost  |  STM32F103C8T6 "Blue Pill"
 *
 * Battery 48–58 V  <->  54 V DC bus  |  f_sw = 50 kHz  |  non-isolated
 *
 * ALL numbers here are starting points from the design doc. Confirm against
 * datasheets, scale your real sense network, and CALIBRATE on the bench.
 */
#ifndef CONFIG_H
#define CONFIG_H

/* ------------------------------------------------------------------ */
/*  Clock / timing                                                     */
/* ------------------------------------------------------------------ */
#define SYSCLK_HZ            72000000UL    /* HSE 8 MHz * PLL9         */
#define FSW_HZ              50000UL        /* switching frequency      */

/* TIM1 center-aligned: f_sw = SYSCLK / (2 * ARR)  -> ARR = 720        */
#define TIM1_ARR            (SYSCLK_HZ / (2UL * FSW_HZ))   /* = 720    */

/* Dead-time: DTG * tDTS, tDTS = 1/72 MHz = 13.9 ns. 8 -> ~111 ns.    */
#define TIM1_DEADTIME_DTG   8U

/* Control loop runs every Nth PWM period. 50 kHz / 2 = 25 kHz.       */
/* F103 has no FPU; 25 kHz gives the soft-float PI loop headroom.     */
#define CTRL_DECIMATION     2U
#define FCTRL_HZ            (FSW_HZ / CTRL_DECIMATION)     /* 25 kHz   */

/* ------------------------------------------------------------------ */
/*  Setpoints & limits                                                 */
/* ------------------------------------------------------------------ */
#define VBUS_SETPOINT_V     54.0f         /* discharge regulation target */
#define VBAT_MIN_V          48.0f
#define VBAT_MAX_V          58.0f

#define VBUS_OVP_V          62.0f         /* hard over-voltage trip   */
#define VBAT_OVP_V          60.0f
#define VBAT_UVP_V          44.0f         /* stop discharging below   */
#define OTP_TRIP_C          90.0f         /* heatsink over-temp       */

#define I_LIMIT_A           25.0f         /* software current clamp   */
#define I_TRIP_A            32.0f         /* software backstop trip   */
                                          /* (HW comparator -> BKIN is primary) */

/* Mode-manager hysteresis around unity (Vbat vs Vbus) */
#define MODE_HYST_V         2.0f          /* +/- band -> blend region */

/* CC-CV charging (bus -> battery). Set per cell chemistry/count!     */
#define CHG_CC_A            15.0f         /* constant-current phase   */
#define CHG_CV_V            58.0f         /* constant-voltage target  */
#define CHG_TERM_A          1.0f          /* terminate when I < this  */

/* ------------------------------------------------------------------ */
/*  ADC scaling  (counts -> engineering units)                         */
/*  12-bit, Vref = 3.3 V.  CALIBRATE these against a meter.            */
/* ------------------------------------------------------------------ */
#define ADC_FULLSCALE       4095.0f
#define ADC_VREF            3.3f

/* Voltage divider 18k/1k -> ratio 1/19. V = counts * VREF/4095 * 19  */
#define VDIV_RATIO          19.0f
#define VSCALE              ((ADC_VREF / ADC_FULLSCALE) * VDIV_RATIO)

/* Bidirectional current sensor (e.g. ACS758-50B, ~40 mV/A, mid-rail  */
/* zero). NOTE: the ACS758 output swings 0–5 V but the F103 ADC max   */
/* is 3.3 V — you MUST level-shift/divide the sensor output (e.g. a    */
/* 2/3 resistor divider) or use a 3.3 V-native sensor, or you will     */
/* clip and/or over-volt the ADC pin.                                  */
/* I = (counts - ICAL_ZERO) * ISCALE_A_PER_COUNT  (signed)            */
#define ICAL_ZERO_COUNTS    2048.0f       /* ADC reading at 0 A — CALIBRATE */
#define ISCALE_A_PER_COUNT  0.0244f       /* amps per LSB — CALIBRATE */

/* NTC thermistor (heatsink temperature) for OTP.                      */
/* Topology assumed: 3.3 V -- R_PULLUP -- ADC node -- NTC -- GND.      */
/* Set these to YOUR thermistor's datasheet values.                    */
#define NTC_R_PULLUP        10000.0f      /* pull-up resistor (ohms)  */
#define NTC_R0              10000.0f      /* NTC resistance at T0     */
#define NTC_T0_K            298.15f       /* 25 deg C in Kelvin       */
#define NTC_BETA            3950.0f       /* Beta constant (datasheet)*/

/* ------------------------------------------------------------------ */
/*  Control gains  (tune on hardware — these are first guesses)        */
/* ------------------------------------------------------------------ */
#define VLOOP_KP            0.20f
#define VLOOP_KI            120.0f        /* per second               */
#define ILOOP_KP            0.015f
#define ILOOP_KI            40.0f

#define DUTY_MIN            0.02f
#define DUTY_MAX            0.98f

/* ------------------------------------------------------------------ */
/*  Pin map (Blue Pill / STM32F103C8T6)                                */
/* ------------------------------------------------------------------ */
/*  TIM1_CH1   PA8   -> gate-drive Q1 (battery high-side)             */
/*  TIM1_CH1N  PB13  -> gate-drive Q2 (battery low-side)              */
/*  TIM1_CH3   PA10  -> gate-drive Q3 (bus high-side)                 */
/*  TIM1_CH3N  PB15  -> gate-drive Q4 (bus low-side)                  */
/*  TIM1_BKIN  PB12  -> overcurrent comparator output (active HIGH)   */
/*  ADC1_IN0   PA0   -> Vbat sense                                    */
/*  ADC1_IN1   PA1   -> Vbus sense                                    */
/*  ADC1_IN2   PA2   -> inductor / battery current (bidirectional)    */
/*  ADC1_IN3   PA3   -> NTC (heatsink temperature)                    */
/*  LED        PC13  -> heartbeat / fault indicator (onboard, active-LOW) */
/*  USART3     PB10/PB11 -> optional telemetry                        */

#define ADC_CH_VBAT         0U
#define ADC_CH_VBUS         1U
#define ADC_CH_IL           2U
#define ADC_CH_NTC          3U
#define ADC_N_CHANNELS      4U

#endif /* CONFIG_H */
