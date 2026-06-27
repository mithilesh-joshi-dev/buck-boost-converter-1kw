# Firmware — 1 kW Bidirectional Buck-Boost (STM32F103C8T6)

Control firmware for the non-isolated 4-switch synchronous buck-boost described in
the [design docs](../docs/01-design-process.md): a 48–58 V battery ↔ 54 V DC bus, 1 kW,
bidirectional, switching at 50 kHz, with all four MOSFETs and both control loops
driven by a "Blue Pill" STM32F103C8T6.

> ⚠️ **This is a starting-point scaffold, not flight-ready firmware.**
> Every register field must be checked against **RM0008** (the F103 reference
> manual), every sense scale must be **calibrated**, and the control gains are
> **first guesses to be tuned on the bench**. Follow the staged bring-up
> (Phase 09) before applying any real power.

## Layout

```
firmware/
├── inc/
│   ├── config.h     all design constants, scaling, gains, pin map  (edit me)
│   └── control.h    control-law API (PI, mode manager, state machine)
├── src/
│   ├── control.c    hardware-INDEPENDENT control law — unit-testable
│   └── main.c       CMSIS register init: clock, GPIO, TIM1, ADC+DMA, ISR
└── test/
    ├── test_control.c   host-side tests of the control law vs a toy plant
    └── Makefile
```

The control law (`control.c`) has **no hardware dependencies**, so the loop logic,
mode selection, and all protection trips are validated on your PC before any
board exists.

## Run the host tests (no STM32 toolchain needed)

```sh
cd firmware/test
make
```

Expected:

```
9 passed, 0 failed
```

Covers: discharge voltage regulation converges to 54 V, buck/boost leg selection
by Vbat-vs-Vbus, and OCP / bus-OVP / OTP trips forcing PWM off.

## How it works

**Control structure** — average-current-mode:

```
Vref ─►(Σ)─► Voltage PI ─► Iref ─►(Σ)─► Current PI ─► duty ─► TIM1 ─► gates
        ▲                          ▲                            │
        └──── Vbus (ADC) ──────────┴──── IL (ADC) ──────────────┘
```

- **Discharge** (`ST_DISCHARGE`): outer loop regulates the bus to 54 V.
- **Charge** (`ST_CHARGE_CC` → `ST_CHARGE_CV`): CC-CV profile into the battery,
  terminating at low taper current.
- **Mode manager**: picks the buck or boost leg from Vbat vs Vbus with ±2 V
  hysteresis so the handover near 54 V doesn't chatter.

**Peripheral mapping** (see `config.h` for the full pin table):

| Peripheral | Role |
|---|---|
| TIM1 CH1/CH1N (PA8/PB13) | battery-leg half-bridge (Q1/Q2) |
| TIM1 CH3/CH3N (PA10/PB15) | bus-leg half-bridge (Q3/Q4) |
| TIM1 dead-time + BKIN (PB12) | shoot-through guard + hardware OCP cutoff |
| ADC1 IN0–IN3 (PA0–PA3) | Vbat, Vbus, IL, NTC — TIM1-triggered via DMA |
| Control ISR | DMA transfer-complete → 25 kHz PI tick |
| PC13 | heartbeat (blink) / fault (solid) LED |

**Safety by construction**

- PWM outputs (`MOE`) boot **disabled** and are only enabled after sensing reads
  sane values.
- Overcurrent trips in **hardware** (comparator → TIM1 break input) — faster than
  the software loop can react. The software OCP is only a backstop.
- Any fault latches `ST_FAULT` and forces outputs off until explicitly cleared.

## Building for the target

This scaffold uses bare CMSIS (`stm32f1xx.h`), so build it with either:

- **STM32CubeIDE** — new project for STM32F103C8Tx, add `inc/` + `src/`, drop the
  HAL clock/GPIO config in favor of these register routines (or adapt to HAL), or
- **arm-none-eabi-gcc + Makefile** — add the CMSIS device headers, an F103 startup
  file and linker script (64 KB flash / 20 KB RAM), then flash via ST-Link
  (`st-flash` / OpenOCD).

## TODO before hardware

- [ ] Confirm battery chemistry & cell count → set `CHG_CV_V`, OVP/UVP thresholds.
- [ ] Calibrate `VSCALE`, `ICAL_ZERO_COUNTS`, `ISCALE_A_PER_COUNT` against a meter.
- [ ] Implement the NTC counts → °C conversion (currently stubbed at 25 °C).
- [ ] Verify `ADC_CR2_EXTSEL` TIM1 trigger routing for your exact part in RM0008.
- [ ] Add a startup file, linker script, and USART3 telemetry.
- [ ] Tune `VLOOP_*` / `ILOOP_*` gains on the bench (Phase 10).
