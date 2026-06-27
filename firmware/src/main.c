/**
 * main.c  —  1 kW bidirectional 4-switch buck-boost firmware
 *            STM32F103C8T6 "Blue Pill", bare-metal CMSIS
 *
 *   TIM1 : 50 kHz center-aligned complementary PWM (2 legs) + dead-time + break
 *   ADC1 : Vbat / Vbus / IL / NTC, TIM1-triggered, DMA into a buffer
 *   Loop : average-current-mode PI (see control.c) at 25 kHz
 *
 * ============================ READ THIS ============================
 * This is a STARTING-POINT scaffold. Before connecting any battery or
 * bus voltage:
 *   - verify every register field against RM0008 (F103 reference manual)
 *   - scope all four gate signals at ZERO duty first
 *   - confirm the HARDWARE overcurrent comparator -> TIM1_BKIN trips
 *   - bring up at low voltage behind a current-limited supply
 * Power electronics is unforgiving. Follow Phase 09 of the design doc.
 * ===================================================================
 */
#include "stm32f1xx.h"   /* CMSIS device header (from STM32 CMSIS pack) */
#include <math.h>        /* logf() for the NTC conversion */
#include "config.h"
#include "control.h"

/* ------------------------------------------------------------------ */
/*  Globals shared with the control ISR                                */
/* ------------------------------------------------------------------ */
static volatile uint16_t adc_buf[ADC_N_CHANNELS];   /* DMA target      */
static volatile uint32_t g_tick_ms;                  /* SysTick counter */
static volatile ctrl_out_t g_last;                   /* for telemetry   */

/* ------------------------------------------------------------------ */
/*  Tiny helpers                                                       */
/* ------------------------------------------------------------------ */
static inline void led_on(void)  { GPIOC->BSRR = (1u << (13 + 16)); } /* PC13 active-low */
static inline void led_off(void) { GPIOC->BSRR = (1u << 13); }
static inline void led_toggle(void){ GPIOC->ODR ^= (1u << 13); }

/* Counts -> volts / amps using the calibrated scales from config.h */
static inline float v_from_counts(uint16_t c) { return (float)c * VSCALE; }
static inline float i_from_counts(uint16_t c) {
    return ((float)c - ICAL_ZERO_COUNTS) * ISCALE_A_PER_COUNT;
}

/* NTC counts -> degrees C via the Beta equation.
 * Divider: 3.3 V -- R_PULLUP -- node(ADC) -- NTC -- GND, so
 *   R_ntc = R_PULLUP * counts / (FULLSCALE - counts).
 * On a sensor fault (open/short -> rail) we return a HIGH temperature
 * so OTP fails safe (trips) rather than reading a benign value. */
static float temp_from_counts(uint16_t c)
{
    if (c == 0 || c >= (uint16_t)ADC_FULLSCALE) return 999.0f; /* fail-safe hot */
    float r_ntc = NTC_R_PULLUP * (float)c / (ADC_FULLSCALE - (float)c);
    float inv_t = (1.0f / NTC_T0_K) + (1.0f / NTC_BETA) * logf(r_ntc / NTC_R0);
    return (1.0f / inv_t) - 273.15f;      /* Kelvin -> Celsius */
}

/* ------------------------------------------------------------------ */
/*  Clock: HSE 8 MHz -> PLL x9 -> 72 MHz SYSCLK                         */
/* ------------------------------------------------------------------ */
static void clock_init(void)
{
    RCC->CR |= RCC_CR_HSEON;
    while (!(RCC->CR & RCC_CR_HSERDY)) { }

    FLASH->ACR |= FLASH_ACR_PRFTBE | FLASH_ACR_LATENCY_2;   /* 2 wait states @72 MHz */

    RCC->CFGR &= ~(RCC_CFGR_PLLMULL | RCC_CFGR_PLLSRC | RCC_CFGR_PPRE1 | RCC_CFGR_PPRE2);
    RCC->CFGR |= RCC_CFGR_PLLSRC;            /* PLL source = HSE        */
    RCC->CFGR |= RCC_CFGR_PLLMULL9;          /* 8 * 9 = 72 MHz          */
    RCC->CFGR |= RCC_CFGR_PPRE1_DIV2;        /* APB1 = 36 MHz (max)     */

    RCC->CR |= RCC_CR_PLLON;
    while (!(RCC->CR & RCC_CR_PLLRDY)) { }

    RCC->CFGR |= RCC_CFGR_SW_PLL;
    while ((RCC->CFGR & RCC_CFGR_SWS) != RCC_CFGR_SWS_PLL) { }

    SystemCoreClock = SYSCLK_HZ;
}

/* ------------------------------------------------------------------ */
/*  GPIO                                                               */
/* ------------------------------------------------------------------ */
static void gpio_init(void)
{
    RCC->APB2ENR |= RCC_APB2ENR_IOPAEN | RCC_APB2ENR_IOPBEN |
                    RCC_APB2ENR_IOPCEN | RCC_APB2ENR_AFIOEN;

    /* PA0..PA3 -> analog input (ADC). CNF=00, MODE=00. */
    GPIOA->CRL &= ~(0xFFFFu);                /* clear PA0..PA3 (4 nibbles) */

    /* PA8 (TIM1_CH1), PA10 (TIM1_CH3) -> AF push-pull 50 MHz: CNF=10,MODE=11 -> 0xB */
    GPIOA->CRH &= ~((0xFu << 0) | (0xFu << 8));   /* PA8, PA10 */
    GPIOA->CRH |=  ((0xBu << 0) | (0xBu << 8));

    /* PB13 (CH1N), PB15 (CH3N) -> AF push-pull. PB12 (BKIN) -> input float (0x4) */
    GPIOB->CRH &= ~((0xFu << 16) | (0xFu << 20) | (0xFu << 28));  /* PB12,PB13,PB15 */
    GPIOB->CRH |=  ((0x4u << 16) | (0xBu << 20) | (0xBu << 28));

    /* PC13 LED -> output push-pull 2 MHz (CNF=00,MODE=10 -> 0x2) */
    GPIOC->CRH &= ~(0xFu << 20);
    GPIOC->CRH |=  (0x2u << 20);
    led_off();
}

/* ------------------------------------------------------------------ */
/*  TIM1: 50 kHz center-aligned complementary PWM, dead-time, break     */
/* ------------------------------------------------------------------ */
static void tim1_init(void)
{
    RCC->APB2ENR |= RCC_APB2ENR_TIM1EN;

    TIM1->PSC = 0;                         /* full 72 MHz timer clock   */
    TIM1->ARR = TIM1_ARR - 1;              /* center-aligned -> 50 kHz   */
    TIM1->CR1 = TIM_CR1_CMS_0;             /* center-aligned mode 1      */

    /* CH1 & CH3 = PWM mode 1, preload enabled. */
    TIM1->CCMR1 = (6u << TIM_CCMR1_OC1M_Pos) | TIM_CCMR1_OC1PE;     /* CH1 */
    TIM1->CCMR2 = (6u << TIM_CCMR2_OC3M_Pos) | TIM_CCMR2_OC3PE;     /* CH3 */

    /* Enable CH1/CH1N and CH3/CH3N outputs, active-high. */
    TIM1->CCER = TIM_CCER_CC1E | TIM_CCER_CC1NE |
                 TIM_CCER_CC3E | TIM_CCER_CC3NE;

    TIM1->CCR1 = 0;                        /* start at 0% duty           */
    TIM1->CCR3 = 0;

    /* Dead-time + break (BKIN active HIGH from OCP comparator). */
    TIM1->BDTR = (TIM1_DEADTIME_DTG << TIM_BDTR_DTG_Pos)
               | TIM_BDTR_BKE                 /* break enabled           */
               | TIM_BDTR_BKP                 /* break polarity = HIGH   */
               | TIM_BDTR_OSSR | TIM_BDTR_OSSI;
    /* MOE stays OFF until we explicitly enable PWM (safe boot).        */

    /* TRGO on UPDATE -> triggers ADC conversions in sync with PWM.    */
    TIM1->CR2 = TIM_CR2_MMS_1;             /* MMS = 010 : update = TRGO  */

    TIM1->EGR = TIM_EGR_UG;                /* load preloaded registers   */
    TIM1->CR1 |= TIM_CR1_CEN;              /* start counter (outputs off)*/
}

/* Force PWM outputs off (MOE=0) — safe state. */
static inline void pwm_disable(void) { TIM1->BDTR &= ~TIM_BDTR_MOE; }
/* Enable PWM outputs (MOE=1). Only after sensing is sane. */
static inline void pwm_enable(void)  { TIM1->BDTR |=  TIM_BDTR_MOE; }

/* Apply the controller decision to the two legs.
 *   BUCK : bus leg static high (Q3 on), modulate battery leg (CCR1)
 *   BOOST: battery leg static high (Q1 on), modulate bus leg (CCR3) */
static void pwm_apply(const ctrl_out_t *o)
{
    uint32_t ccr = (uint32_t)(o->duty * (float)TIM1->ARR);
    if (o->leg == LEG_BUCK) {
        TIM1->CCR3 = TIM1->ARR;            /* bus high-side fully on     */
        TIM1->CCR1 = ccr;                  /* modulate battery leg       */
    } else { /* LEG_BOOST */
        TIM1->CCR1 = TIM1->ARR;            /* battery high-side fully on  */
        TIM1->CCR3 = ccr;                  /* modulate bus leg           */
    }
}

/* ------------------------------------------------------------------ */
/*  ADC1 + DMA1_CH1: scan 4 channels on every TIM1 update              */
/* ------------------------------------------------------------------ */
static void adc_dma_init(void)
{
    RCC->APB2ENR |= RCC_APB2ENR_ADC1EN;
    RCC->AHBENR  |= RCC_AHBENR_DMA1EN;
    RCC->CFGR    |= RCC_CFGR_ADCPRE_DIV6;  /* ADC clock 72/6 = 12 MHz    */

    /* DMA1 channel 1 <- ADC1->DR, circular into adc_buf[]. */
    DMA1_Channel1->CPAR  = (uint32_t)&ADC1->DR;
    DMA1_Channel1->CMAR  = (uint32_t)adc_buf;
    DMA1_Channel1->CNDTR = ADC_N_CHANNELS;
    DMA1_Channel1->CCR   = DMA_CCR_MINC | DMA_CCR_CIRC
                         | DMA_CCR_PSIZE_0 | DMA_CCR_MSIZE_0 /* 16-bit    */
                         | DMA_CCR_TCIE;                      /* IRQ on done */
    DMA1_Channel1->CCR  |= DMA_CCR_EN;
    NVIC_SetPriority(DMA1_Channel1_IRQn, 1);
    NVIC_EnableIRQ(DMA1_Channel1_IRQn);

    /* Regular scan sequence: IN0,IN1,IN2,IN3 (4 conversions). */
    ADC1->SQR1 = ((ADC_N_CHANNELS - 1) << ADC_SQR1_L_Pos);
    ADC1->SQR3 = (ADC_CH_VBAT << 0) | (ADC_CH_VBUS << 5)
               | (ADC_CH_IL   << 10) | (ADC_CH_NTC << 15);

    /* Sample time 13.5 cycles on all channels (SMPRx = 010). */
    ADC1->SMPR2 = (2u<<0)|(2u<<3)|(2u<<6)|(2u<<9);

    /* Scan mode, DMA, external trigger = TIM1 TRGO, trigger enabled. */
    ADC1->CR1 = ADC_CR1_SCAN;
    ADC1->CR2 = ADC_CR2_DMA | ADC_CR2_EXTTRIG
              | (0u << ADC_CR2_EXTSEL_Pos)   /* 000 = TIM1_CC1 / TRGO route per RM */
              | ADC_CR2_ADON;

    /* Power-up settle, then calibrate. */
    for (volatile int i = 0; i < 10000; ++i) { __NOP(); }
    ADC1->CR2 |= ADC_CR2_RSTCAL; while (ADC1->CR2 & ADC_CR2_RSTCAL) {}
    ADC1->CR2 |= ADC_CR2_CAL;    while (ADC1->CR2 & ADC_CR2_CAL)    {}
    ADC1->CR2 |= ADC_CR2_ADON;   /* enable conversions (waits for trigger) */
}

/* ------------------------------------------------------------------ */
/*  DMA transfer-complete ISR == one full ADC sample set ready.        */
/*  This is the control tick. Runs at f_sw; decimated to FCTRL_HZ.     */
/* ------------------------------------------------------------------ */
void DMA1_Channel1_IRQHandler(void)
{
    static uint32_t dec = 0;
    DMA1->IFCR = DMA_IFCR_CTCIF1;          /* clear transfer-complete flag */

    if (++dec < CTRL_DECIMATION) return;
    dec = 0;

    meas_t m = {
        .vbat   = v_from_counts(adc_buf[ADC_CH_VBAT]),
        .vbus   = v_from_counts(adc_buf[ADC_CH_VBUS]),
        .iL     = i_from_counts(adc_buf[ADC_CH_IL]),
        .temp_c = temp_from_counts(adc_buf[ADC_CH_NTC]),
    };

    ctrl_out_t o = control_step(&m);

    if (o.pwm_enable && o.state != ST_FAULT) {
        pwm_apply(&o);
        pwm_enable();
    } else {
        pwm_disable();      /* IDLE or FAULT -> outputs off, safe state */
    }

    g_last = o;
}

/* ------------------------------------------------------------------ */
/*  SysTick: 1 ms tick for housekeeping / LED                          */
/* ------------------------------------------------------------------ */
void SysTick_Handler(void) { g_tick_ms++; }

static void systick_init(void) { SysTick_Config(SYSCLK_HZ / 1000U); }

/* ------------------------------------------------------------------ */
/*  Power-on self-check: sensing must read sane BEFORE enabling power.  */
/* ------------------------------------------------------------------ */
static bool sensing_sane(void)
{
    float vbat = v_from_counts(adc_buf[ADC_CH_VBAT]);
    float vbus = v_from_counts(adc_buf[ADC_CH_VBUS]);
    return (vbat > 10.0f && vbat < 70.0f) && (vbus >= 0.0f && vbus < 70.0f);
}

/* ------------------------------------------------------------------ */
int main(void)
{
    clock_init();
    gpio_init();
    systick_init();

    pwm_disable();          /* outputs OFF before anything else        */
    control_init();
    tim1_init();
    adc_dma_init();

    /* Let a few ADC frames land, then validate sensing. */
    uint32_t t0 = g_tick_ms;
    while ((g_tick_ms - t0) < 50U) { }

    if (!sensing_sane()) {
        /* Refuse to run: fast LED blink = sensing fault. */
        for (;;) { led_toggle(); for (volatile int i=0;i<200000;++i) __NOP(); }
    }

    /* Arm discharge regulation (battery -> 54 V bus).
     * For charging, call control_request(ST_CHARGE_CC) instead. */
    control_request(ST_DISCHARGE);

    for (;;) {
        /* 1 Hz heartbeat; the control loop runs entirely in the ISR. */
        static uint32_t last;
        if (g_tick_ms - last >= 500U) {
            last = g_tick_ms;
            if (g_last.state == ST_FAULT) led_on();   /* solid = fault   */
            else                          led_toggle();/* blink = running */
        }
        /* TODO: telemetry over USART3, fault recovery policy, etc. */
    }
}
