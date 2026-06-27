# 05 · Control Design

How the firmware regulates the converter, the plant it controls, and how to pick
and tune the compensator gains. Implementation: [`control.c`](../firmware/src/control.c),
[`control.h`](../firmware/inc/control.h); constants in
[`config.h`](../firmware/inc/config.h).

## 1. Structure — average current-mode control

Two nested loops:

```
Vref ─►(Σ)─► Voltage PI ─► Iref ─►(Σ)─► Current PI ─► duty ─► PWM ─► plant
        ▲                          ▲                            │
        └──── Vbus (ADC) ──────────┴──── IL (ADC) ──────────────┘
```

- **Inner current loop** is fast; it makes the inductor behave like a controlled
  current source and gives inherent over-current limiting.
- **Outer voltage loop** is slower; it commands the current needed to hold the
  bus (discharge) or to follow the charge profile.

Both loops run in the control ISR at **`FCTRL_HZ = 25 kHz`** (every 2nd PWM
period, decimated from 50 kHz to give the soft-float math headroom on the FPU-less
F103).

## 2. Operating states

```
        request DISCHARGE                request CHARGE_CC
IDLE ───────────────────► DISCHARGE      IDLE ──────────────► CHARGE_CC
  ▲                          │                                  │  Vbat ≥ CV target
  │ request IDLE / CV done   │ fault                            ▼
  └──────────────────────────┴──────────► FAULT          CHARGE_CV ──► IDLE (taper done)
                       (latched, PWM off)
```

- **DISCHARGE** — battery → bus, outer loop regulates `Vbus` to `VBUS_SETPOINT_V`.
- **CHARGE_CC** — bus → battery at constant current `CHG_CC_A`; transitions to CV
  when `Vbat` reaches `CHG_CV_V`.
- **CHARGE_CV** — hold `Vbat` at the CV target; current tapers; terminate to IDLE
  below `CHG_TERM_A` (the CC-CV profile from the MPS reference).
- **FAULT** — latched on any protection trip; PWM forced off until cleared.

## 3. Mode manager (buck vs boost)

The active leg is chosen from `Vbat` vs `Vbus` with hysteresis so the handover at
54 V doesn't chatter:

```
Vbat > Vbus + 2 V  → BUCK   (modulate battery leg; bus leg static high)
Vbat < Vbus − 2 V  → BOOST  (modulate bus leg; battery leg static high)
within the band     → keep previous (sticky) leg
```

## 4. Plant models

**Inner current loop.** The inductor with the applied volt-seconds:

```
diL/dt = (V_applied − Vbus) / L           buck:  V_applied = Vbat · D
                                          boost: V_applied = Vbat / (1 − D)
```

Plant from duty to current is essentially `1/(sL)` scaled by the input voltage —
a single pole at the origin. A PI gives zero steady-state current error.

**Outer voltage loop.** With the inner loop acting as an ideal current source into
the bus capacitor and load:

```
Vbus / Iref = R_load / (1 + s · R_load · C)     (resistive load)
            ≈ 1 / (s · C)                        (constant-current load)
```

> ⚠️ A **constant-current load has no damping** — a PI driving `1/(sC)` will ring
> and can overshoot into OVP. This is exactly what the host-test plant
> demonstrates; real buses have resistive/regulated loads that add damping. Design
> for your real load and verify on the bench.

## 5. Picking compensator gains

Rule-of-thumb loop bandwidths for a 50 kHz converter:

```
Inner current loop crossover:  f_ci ≈ fsw / 10 … fsw / 20   →  ~2.5–5 kHz
Outer voltage loop crossover:  f_cv ≈ f_ci / 5 … f_ci / 10  →  ~250–500 Hz
```

**Current PI** to place crossover at `f_ci` for plant `Vin/(sL)`:

```
Kp_i = 2π · f_ci · L / Vin
Ki_i = Kp_i · (2π · f_ci / 10)      (zero a decade below crossover)
```

**Voltage PI** for plant `1/(sC)` at `f_cv`:

```
Kp_v = 2π · f_cv · C
Ki_v = Kp_v · (2π · f_cv / 10)
```

The values in [`config.h`](../firmware/inc/config.h)
(`VLOOP_KP/KI`, `ILOOP_KP/KI`) are **first guesses in the right ballpark**, not
final. They MUST be tuned against the real plant in Phase 10:

1. Tune the **inner** loop first (outer open / fixed Iref). Step Iref, watch IL —
   aim for fast, well-damped response, no sustained ringing.
2. Then close and tune the **outer** loop. Step the load, watch Vbus — bounded
   overshoot, quick settle, no oscillation.
3. Re-check the **buck↔boost handover** while sweeping Vbat across 54 V.

## 6. Anti-windup & limits

- Each PI uses **conditional integration**: the integrator only accumulates when
  the output is not saturated, preventing windup at the duty/current clamps.
- `Iref` is clamped to ±`I_LIMIT_A`; `duty` to `[DUTY_MIN, DUTY_MAX]`.
- Protection (`I_TRIP_A`, OVP, UVP, OTP) is checked every tick and latches FAULT.

## 7. Validation

The hardware-independent control law is unit-tested on a PC against a toy plant:

```sh
cd firmware/test && make        # 9 passed, 0 failed
```

Tests cover: discharge regulation converging to 54 V, buck/boost leg selection,
and OCP / bus-OVP / OTP trips forcing PWM off. See
[firmware/test/test_control.c](../firmware/test/test_control.c).
