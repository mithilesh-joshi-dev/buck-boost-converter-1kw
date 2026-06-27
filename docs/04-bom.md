# 04 · Bill of Materials (first pass)

Starting-point parts list for the 1 kW bidirectional buck-boost. Example parts
are illustrative — confirm availability, ratings, and footprint, and verify every
value against the [calculations](02-calculations.md) and datasheets before
ordering.

## Power stage

| Ref | Qty | Description | Key ratings | Example part |
|---|---:|---|---|---|
| Q1–Q4 | 4 | N-channel MOSFET | **100 V**, R_DS(on) ≤ 5 mΩ, low Q_g, ≥ 60 A | Infineon IPB019N10N5 (100 V, 1.9 mΩ) |
| L1 | 1 | Power inductor | **22 µH**, I_sat ≥ 35 A, DCR ≤ 5 mΩ | ferrite / powdered-iron, 1 kW-class |
| Cbat | 2 | Bulk electrolytic (battery side) | 470 µF, **100 V**, low-ESR, high ripple | e.g. 105 °C radial, ≥ 2 A RMS each |
| Cbat-hf | 4 | Ceramic (battery side) | 10 µF, 100 V, X7R/X7S | 1210 / 1812 |
| Cbus | 2 | Bulk electrolytic (bus side) | 470 µF, **100 V**, low-ESR, high ripple | as above |
| Cbus-hf | 4 | Ceramic (bus side) | 10 µF, 100 V, X7R/X7S | 1210 / 1812 |

## Gate drive

| Ref | Qty | Description | Key ratings | Example part |
|---|---:|---|---|---|
| U1, U2 | 2 | Half-bridge gate driver | ≥ 80 V (use 120 V), bootstrap, fast | UCC27211 / LM5109B / IR2110S |
| Dboot | 2 | Bootstrap diode | fast, ≥ 100 V | e.g. ES1J or driver-integrated |
| Cboot | 2 | Bootstrap capacitor | 1 µF ceramic, 25 V | — |
| Rg | 4–8 | Gate resistor(s) | few Ω, optional split on/off | — |
| Gate supply | 1 | 12 V rail for drivers | from bus, ~1 W | small buck / module |

## Sensing

| Ref | Qty | Description | Notes |
|---|---:|---|---|
| Current sensor | 1 | **Bidirectional** Hall or shunt+amp | ACS758-50B (±50 A) or shunt + INA-type amp; scale to 0–3.3 V |
| Vbat divider | 1 set | 18 kΩ / 1 kΩ + RC | → ADC1_IN0 (PA0) |
| Vbus divider | 1 set | 18 kΩ / 1 kΩ + RC | → ADC1_IN1 (PA1) |
| NTC | 1 | Thermistor + pull-up | on heatsink → ADC1_IN3 (PA3) |

## Protection

| Ref | Qty | Description | Notes |
|---|---:|---|---|
| Comparator | 1 | Fast comparator for OCP | output → TIM1_BKIN (PB12), active high |
| OCP reference | 1 set | Resistor divider / Vref | sets I_TRIP threshold |
| TVS (optional) | 1–2 | Transient suppression | bus / battery input |

## Controller & housekeeping

| Ref | Qty | Description | Notes |
|---|---:|---|---|
| MCU | 1 | STM32F103C8T6 "Blue Pill" | TIM1, ADC1, SWD |
| LDO | 1 | 5 V → 3.3 V | if from 5 V rail |
| LED | 1 | Status | PC13 onboard (active-low) |
| Connectors | — | Battery, bus, SWD, fan, telemetry | high-current terminals for power |

## Thermal / mechanical

| Item | Notes |
|---|---|
| Heatsink | sized for ~30 W at max ambient; FETs + inductor |
| Fan (optional) | if forced air is allowed |
| Thermal interface | pads / paste between FETs and heatsink |

---

> Cross-check this BOM against the worst-case ratings in
> [02 · Calculations](02-calculations.md), especially **MOSFET V_DS (100 V)**,
> **inductor saturation (≥ 35 A)**, and **capacitor RMS ripple (~4.7 A → use
> parallel parts)**.
