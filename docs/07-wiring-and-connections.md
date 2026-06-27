# 07 · Wiring & Connections (transcribe into KiCad)

This is the schematic expressed as **net lists and per-component pin tables** — the
full information of a schematic, in a form you can transcribe directly into KiCad
or Altium. Gate-driver pins use **functional names** (HI, LI, HO, LO, VB, VS,
VDD, COM); map them to your specific driver's pin numbers from its datasheet.

> Reminder ([doc 00](00-start-here.md)): drawing and laying this out safely needs
> real skill. Everything here is a first-pass design to verify against datasheets.

---

## Power & ground nets

| Net | Meaning |
|---|---|
| `VBAT+` / `VBAT-` | Battery terminals (48–58 V). `VBAT-` = power ground. |
| `VBUS+` / `VBUS-` | DC bus terminals (54 V). `VBUS-` = power ground. |
| `PGND` | Power ground — `VBAT-`, `VBUS-`, MOSFET sources Q2/Q4 all tie here. |
| `AGND` | Analog/signal ground (MCU, sensing). Joined to `PGND` at **one** star point. |
| `SW_A` | Battery-leg switch node (Q1 source / Q2 drain / inductor end A). |
| `SW_B` | Bus-leg switch node (Q3 source / Q4 drain / inductor end B). |
| `+12V` | Gate-drive supply (derived from bus). |
| `+3V3` | MCU supply (Blue Pill onboard regulator or external). |

---

## Power stage

### MOSFETs (4 × 100 V N-channel, e.g. IPB019N10N5)

| FET | Drain | Source | Gate | Role |
|---|---|---|---|---|
| **Q1** | `VBAT+` | `SW_A` | `G_Q1` | battery-leg high-side |
| **Q2** | `SW_A` | `PGND` | `G_Q2` | battery-leg low-side |
| **Q3** | `VBUS+` | `SW_B` | `G_Q3` | bus-leg high-side |
| **Q4** | `SW_B` | `PGND` | `G_Q4` | bus-leg low-side |

### Inductor & current sensor

| Component | Pin A | Pin B | Note |
|---|---|---|---|
| **L1** (22 µH) | `SW_A` | `ISENSE_IN` | main inductor |
| **Current sensor** (ACS758-50B) | `ISENSE_IN` (IP+) | `SW_B` (IP−) | bidirectional, in series with L; analog out → `ISENSE` |

*(Alternatively put the sensor in the `VBAT+` line — either measures the current
the control loop needs; keep its conductor short and Kelvin-sensed.)*

### Bulk + HF capacitors

| Bank | Across | Parts |
|---|---|---|
| `Cbat` | `VBAT+` ↔ `PGND` | 2 × 470 µF/100 V electrolytic ∥ 4 × 10 µF/100 V ceramic |
| `Cbus` | `VBUS+` ↔ `PGND` | 2 × 470 µF/100 V electrolytic ∥ 4 × 10 µF/100 V ceramic |

> The 10 µF ceramics must sit **physically closest to the FETs** of their leg —
> they close the high-current switching loop (see PCB rules, doc 01 ph.07).

---

## Gate drivers (2 × half-bridge, e.g. UCC27211 — 3.3 V-logic friendly)

Pick a driver whose **input logic-high threshold works with 3.3 V** (UCC27211
VIH ≈ 2.1 V is fine; the IR2110 can be marginal at 3.3 V — add a level shifter or
use a 5 V buffer if you choose it).

### Driver U1 — battery leg (drives Q1/Q2)

| Driver pin | Connects to | Note |
|---|---|---|
| `VDD` | `+12V` | + local 1 µF + 100 nF decoupling to `COM` |
| `COM`/`GND` | `PGND` | |
| `HI` (high-side in) | `PWM_AH` = MCU **PA8** (TIM1_CH1) | |
| `LI` (low-side in) | `PWM_AL` = MCU **PB13** (TIM1_CH1N) | |
| `VB` (bootstrap +) | `Cboot1` to `SW_A`; `Dboot1` from `+12V` | 1 µF boot cap, fast diode |
| `VS` (high-side ref) | `SW_A` | |
| `HO` (high-side gate) | → `Rg1` → `G_Q1` | few-Ω gate resistor |
| `LO` (low-side gate) | → `Rg2` → `G_Q2` | |

### Driver U2 — bus leg (drives Q3/Q4)

| Driver pin | Connects to | Note |
|---|---|---|
| `VDD` | `+12V` | decouple as above |
| `COM`/`GND` | `PGND` | |
| `HI` | `PWM_BH` = MCU **PA10** (TIM1_CH3) | |
| `LI` | `PWM_BL` = MCU **PB15** (TIM1_CH3N) | |
| `VB` | `Cboot2` to `SW_B`; `Dboot2` from `+12V` | |
| `VS` | `SW_B` | |
| `HO` | → `Rg3` → `G_Q3` | |
| `LO` | → `Rg4` → `G_Q4` | |

Add a gate–source resistor (~10 kΩ) on each FET to hold it off during power-up.

---

## Sensing front-end → STM32 ADC

| Signal | Circuit | MCU pin | Scaling |
|---|---|---|---|
| `VBAT_SENSE` | `VBAT+` → 18 kΩ → node → 1 kΩ → `AGND`; node → RC (1 kΩ + 100 nF) → pin | **PA0** (ADC1_IN0) | ÷19 |
| `VBUS_SENSE` | `VBUS+` → 18 kΩ → node → 1 kΩ → `AGND`; RC filter → pin | **PA1** (ADC1_IN1) | ÷19 |
| `ISENSE` | current-sensor analog output, **level-shifted/divided to 0–3.3 V** | **PA2** (ADC1_IN2) | bidirectional, mid-rail = 0 A |
| `NTC_SENSE` | `+3V3` → 10 kΩ pull-up → node → NTC → `AGND`; node → pin | **PA3** (ADC1_IN3) | Beta eqn in firmware |

> **Current-sensor level shift (important):** the ACS758 output swings up to 5 V,
> but the F103 ADC max is **3.3 V**. Put a divider (e.g. 10 kΩ/20 kΩ → ×0.667) or
> use a 3.3 V-native sensor, else you clip readings and risk over-volting the pin.
> Calibrate the resulting zero-offset/slope into `config.h`
> (`ICAL_ZERO_COUNTS`, `ISCALE_A_PER_COUNT`).

---

## Protection — hardware overcurrent (primary trip)

A fast comparator compares the (scaled) current signal to a reference set at
`I_TRIP` (~32 A), and its output drives the timer break input:

| Comparator pin | Connects to |
|---|---|
| `IN+` | `ISENSE` (current signal) |
| `IN−` | `VREF_OCP` — divider from `+3V3` set to the trip level |
| `OUT` | `OCP_TRIP` → MCU **PB12** (TIM1_BKIN), **active HIGH** |
| `VCC`/`GND` | `+3V3` / `AGND` |

Because the sensor is bidirectional (mid-rail = 0 A), for full ± protection use a
window comparator (trips on either polarity) or rectify the signal first. A
single comparator covers one direction — fine to start, but note the limitation.

---

## Controller — STM32F103C8T6 (Blue Pill)

| MCU pin | Net | Function |
|---|---|---|
| PA8 | `PWM_AH` | TIM1_CH1 → U1 HI (Q1) |
| PB13 | `PWM_AL` | TIM1_CH1N → U1 LI (Q2) |
| PA10 | `PWM_BH` | TIM1_CH3 → U2 HI (Q3) |
| PB15 | `PWM_BL` | TIM1_CH3N → U2 LI (Q4) |
| PB12 | `OCP_TRIP` | TIM1_BKIN ← comparator (active high) |
| PA0 | `VBAT_SENSE` | ADC1_IN0 |
| PA1 | `VBUS_SENSE` | ADC1_IN1 |
| PA2 | `ISENSE` | ADC1_IN2 |
| PA3 | `NTC_SENSE` | ADC1_IN3 |
| PC13 | `LED` | status (onboard LED, active-low) |
| PB10 / PB11 | `TX` / `RX` | USART3 telemetry (optional) |
| PA13 / PA14 | `SWDIO` / `SWCLK` | debug / programming |
| 3V3 / GND | `+3V3` / `AGND` | supply |

---

## Grounding & supply summary

- **One star-point** joins `AGND` to `PGND` near the MCU/sense ground; do **not**
  let switching return currents flow through the analog ground.
- Decouple every IC (100 nF close to each VDD/VCC).
- `+12V` gate-drive rail: a small buck or module from `VBUS+`, ~1 W is plenty.
- `+3V3`: the Blue Pill's onboard regulator (from 5 V) or an external 3.3 V LDO.

---

When the schematic is captured, return to the PCB rules in
[doc 01, Phase 07](01-design-process.md#phase-07--pcb-layout) before layout, then
the [bring-up procedure](06-bringup-and-test.md).
