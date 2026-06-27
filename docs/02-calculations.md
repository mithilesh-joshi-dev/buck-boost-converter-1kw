# 02 · Calculations

Every component rating in this design traces back to the math here. Symbols:
`Vbat` battery voltage, `Vbus` bus voltage, `P` power, `D` duty cycle,
`fsw` switching frequency, `L` inductance, `C` capacitance, `η` efficiency.

Design inputs: `Vbat = 48–58 V`, `Vbus = 54 V`, `P = 1000 W`, `fsw = 50 kHz`.

---

## 1. Currents

Power is roughly constant on both ports (ignoring loss), so current is highest
where voltage is lowest.

```
I_bat(max) = P / Vbat(min) = 1000 / 48 = 20.83 A   ← worst-case conduction
I_bat(min) = P / Vbat(max) = 1000 / 58 = 17.24 A
I_bus      = P / Vbus      = 1000 / 54 = 18.52 A
```

**Design the power path for ~25 A continuous and ~32 A peak** (adds inductor
ripple + transient margin).

---

## 2. Duty cycles

For the 4-switch buck-boost, only one leg modulates at a time:

```
Boost (Vbat < Vbus):  D = 1 − Vbat / Vbus
   worst case @ 48 V:  D = 1 − 48/54 = 0.111

Buck  (Vbat > Vbus):  D = Vbus / Vbat
   worst case @ 58 V:  D = 54/58   = 0.931

At Vbat = 54 V: unity → blend/handover region (±2 V hysteresis band).
```

The narrow ratio (boost duty ≤ 0.11, buck duty ≥ 0.93) keeps both legs out of
extreme duty, which is why efficiency stays high.

---

## 3. Inductor

Choose ripple `ΔIL ≈ 30 %` of the average inductor current (~20 A) → target
`ΔIL ≈ 6 A`. Solve for L in the worst (boost) case:

```
Boost ripple:  ΔIL = (Vbat · D) / (L · fsw)

      L = (Vbat · D) / (ΔIL · fsw)
        = (48 · 0.111) / (6 · 50_000)
        = 5.33 / 300_000
        = 17.8 µH
```

Check the buck case (Vbat = 58 V, D = 0.931):

```
Buck ripple:   ΔIL = (Vbat − Vbus) · D / (L · fsw)
             = (58 − 54) · 0.931 / (17.8e-6 · 50_000)
             = 3.72 / 0.89 = 4.2 A   ✓ (below 6 A)
```

**Choose L = 22 µH** (round up for margin), **I_sat ≥ 35 A**, **DCR ≤ 5 mΩ**.

Peak inductor current (for saturation rating):

```
IL_peak = I_bat(max) + ΔIL/2 ≈ 20.8 + 3 = 23.8 A   → 35 A sat gives healthy margin
```

---

## 4. MOSFET selection & loss

**Voltage rating.** Max steady node voltage = max(58, 54) = 58 V. Add switching
ringing (often +30–50 %) → pick **100 V** parts (using 80 V leaves too little
margin).

**Conduction loss** (per FET, example R_DS(on) = 1.9 mΩ, worst-case 20.8 A). The
high-side conducts a duty-weighted fraction; the synchronous low-side conducts
the rest, so the two FETs of a leg share the RMS:

```
P_cond(leg) ≈ I² · R_DS(on)        (sum over both FETs ≈ full I² · R)
            = 20.8² · 0.0019
            = 0.82 W per leg (conduction)
```

Only one leg modulates at a time, but the static (always-on) FET in the other
leg also conducts the full current:

```
Static FET conduction = 20.8² · 0.0019 = 0.82 W
```

**Switching loss** (modulating leg, rough): at 50 kHz with low-Q_g 100 V FETs,
`P_sw` is on the order of 1–2 W per modulating FET. Total power-stage FET loss
lands around **6–10 W**.

**Inductor DCR loss:**

```
P_L = I² · DCR = 20.8² · 0.005 = 2.16 W
```

**Total loss & efficiency** (FETs + inductor + caps + gate drive + sense):

```
P_loss ≈ 25–35 W
η = P_out / (P_out + P_loss) = 1000 / 1030 ≈ 97 %   ✓ meets ≥ 96 %
```

Plan a **heatsink** sized to dissipate ~30 W at your max ambient (Phase 07).

---

## 5. Capacitors

**Bus / battery bulk capacitance.** Sized for ripple voltage and to hold the bus
during transients. A practical starting point is ~1000 µF per side. Ripple
voltage from inductor ripple into the output cap (buck side):

```
ΔVbus ≈ ΔIL / (8 · fsw · C)
      = 6 / (8 · 50_000 · 1000e-6)
      = 15 mV   ✓ small
```

**Capacitor RMS ripple current** (this, not capacitance, usually sets part
choice). Input-side cap of a buck sees the worst RMS:

```
I_Crms ≈ I · √(D · (1 − D))
       = 18.5 · √(0.931 · 0.069)      (buck @ 58 V)
       = 18.5 · 0.254 = 4.7 A RMS
```

A single electrolytic can't take 4.7 A RMS → use **2 × 470 µF low-ESR
electrolytics in parallel + 4 × 10 µF ceramics** per side, all rated 100 V. The
ceramics carry the high-frequency component and sit closest to the FETs.

---

## 6. Gate drive

Gate charge moved per switch per cycle = Q_g; drive power per FET:

```
P_gate = Q_g · V_drive · fsw
       = 60e-9 · 12 · 50_000   (example Q_g = 60 nC)
       = 0.036 W per FET → negligible thermally
```

Bootstrap capacitor for each high-side:

```
C_boot ≥ Q_g / ΔV_boot
       = 60e-9 / 0.1        (allow 0.1 V droop)
       = 0.6 µF → use 1 µF ceramic + small series resistor
```

---

## 7. Sensing scale

**Voltage divider** (0–60 V → ADC 0–3.3 V). With 18 kΩ (top) / 1 kΩ (bottom):

```
ratio   = 1 / (18 + 1) = 1/19 = 0.0526
V_adc   = 60 · 0.0526 = 3.16 V   ✓ under 3.3 V
V(meas) = counts · (3.3 / 4095) · 19
```

**Current sensor** (bidirectional). Example ACS758-50B: ~40 mV/A, output centered
at mid-rail at 0 A. Its 0–5 V output must be scaled into the 0–3.3 V ADC window
(divider or a 3.3 V-friendly sensor). Calibrate the zero offset and slope on the
bench — these become `ICAL_ZERO_COUNTS` and `ISCALE_A_PER_COUNT` in
[`config.h`](../firmware/inc/config.h).

---

## 8. PWM timer setup (TIM1 @ 72 MHz)

Center-aligned PWM (preferred for current-mode — sample at the center of the
on-time):

```
fsw = f_timer / (2 · ARR)
ARR = f_timer / (2 · fsw) = 72e6 / (2 · 50_000) = 720
```

Duty resolution = 720 steps ≈ 10.5 bits — ample.

**Dead-time.** With t_DTS = 1/72 MHz = 13.9 ns and `DTG` field (DTG[7:5]=0):

```
t_dead = DTG · t_DTS
DTG = 8 → 8 · 13.9 ns = 111 ns   (target ~100 ns)
```

---

## 9. Summary of derived values

| Quantity | Symbol | Value |
|---|---|---|
| Max battery current | I_bat(max) | 20.8 A |
| Bus current | I_bus | 18.5 A |
| Boost duty (worst) | D_boost | 0.111 |
| Buck duty (worst) | D_buck | 0.931 |
| Inductor | L | 22 µH, ≥ 35 A sat, ≤ 5 mΩ |
| Inductor ripple | ΔIL | ~4–6 A |
| Peak inductor current | IL_peak | ~24 A |
| MOSFET rating | V_DS | 100 V, ≤ 5 mΩ |
| Estimated loss | P_loss | ~25–35 W |
| Efficiency | η | ~97 % |
| Bus/battery cap RMS | I_Crms | ~4.7 A → parallel caps |
| TIM1 ARR | ARR | 720 |
| Dead-time | t_dead | ~111 ns (DTG = 8) |
