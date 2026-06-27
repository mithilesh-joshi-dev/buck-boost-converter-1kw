# 01 · Design Process — Step by Step

This is the end-to-end engineering process for the converter, organized as
sequential phases. Each phase states its goal, the work, the decisions made, and
what it hands to the next phase. Detailed math lives in
[02 · Calculations](02-calculations.md); component choices in
[04 · BOM](04-bom.md); control in [05 · Control Design](05-control-design.md).

---

## Phase 00 — Freeze the specification

**Goal: one source of truth before any part is chosen.** A moving spec is the
most expensive bug in power electronics.

| Parameter | Value | Note |
|---|---|---|
| Battery voltage range | 48 – 58 V | straddles the bus → buck *and* boost |
| DC bus (regulated) | 54 V | discharge set-point |
| Rated power | 1000 W | continuous |
| Power flow | bidirectional | battery ↔ bus |
| Isolation | none | common ground |
| Switching frequency | 50 kHz | chosen in Phase 03 |
| Controller | STM32F103C8T6 | 72 MHz M3, TIM1, 12-bit ADC |
| Target efficiency | ≥ 96 % | near-unity ratio makes this realistic |

**Open decisions you still owe yourself (resolve these first):**

1. **Battery chemistry & cell count.** 48–58 V ≈ 13S Li-ion (3.0–4.46 V/cell —
   check!) or ~16S LiFePO₄ (3.0–3.65 V/cell). This pins the true max charge
   voltage and every protection threshold.
2. **Charge profile.** If charging from the bus, you need CC-CV with termination
   (see the MPS reference).
3. **Overload / fault behaviour.** Peak power, inrush limit, bus-fault response.
4. **Ambient & cooling.** Max ambient temperature, forced air yes/no → sets the
   heatsink in Phases 03 & 07.

---

## Phase 01 — Select the topology

**Goal: justify the 4-switch buck-boost.** The requirement nearly decides it.

| Candidate | Fits? | Why / why not |
|---|---|---|
| Sync buck | ✗ | can't boost when battery falls to 48 V |
| Sync boost | ✗ | can't buck when battery rises to 58 V |
| **4-switch buck-boost** | ✓ | bucks, boosts & reverses; non-isolated; high η |
| SEPIC / Ćuk | △ | step up/down but poor η, hard to make bidirectional at 1 kW |
| Dual Active Bridge | overkill | only if isolation were required (it isn't) |

The 4-switch buck-boost is **two synchronous half-bridges sharing one inductor**:

```
   BATTERY SIDE (Port A)              BUS SIDE (Port B)
   48–58 V                            54 V
        +───┬────[Q1]──┐      ┌──[Q3]────┬───+
            │          │      │          │
         = Cbat =    node A ──┴─LLLLLL──┴── node B    = Cbus =
            │          │       22 µH     │
        ────┴────[Q2]──┘      └──[Q4]────┴───
            │                              │
           GND ──────────── common ──────── GND
```

**Operating modes** (battery → bus shown; reverse for charge):

| Mode | Condition | Switching | Duty |
|---|---|---|---|
| Buck | Vbat > 54 V (55–58) | Q1/Q2 chop, Q3 on, Q4 off | D = Vbus / Vbat |
| Boost | Vbat < 54 V (48–53) | Q1 on, Q2 off, Q3/Q4 chop | D = 1 − Vbat / Vbus |
| Blend | Vbat ≈ 54 V | both legs switch | handover band ±2 V |

Because both legs are full synchronous half-bridges, **charge (bus→battery) uses
the same four FETs** with input/output roles swapped — no extra hardware.

The conversion ratio is gentle (54/48 = 1.13 boost, 58/54 = 1.07 buck), so duty
cycles stay in the comfortable region and conduction dominates over switching
loss → high efficiency is achievable.

---

## Phase 02 — Worst-case operating analysis

**Goal: the numbers that size every part.** Full math in
[02 · Calculations](02-calculations.md); summary:

| Worst-case for… | Condition | Value |
|---|---|---|
| Battery current / heating | Vbat = 48 V, full power | **20.8 A** |
| Bus current | 54 V | 18.5 A |
| Design current | + ripple + margin | ~25 A cont / ~32 A peak |
| MOSFET voltage stress | Vbat = 58 V + ringing | → 100 V parts |
| Boost duty | Vbat = 48 V | 0.111 |
| Buck duty | Vbat = 58 V | 0.931 |

**Rule:** size for *combined* worst cases that occur together — lowest battery
voltage gives both highest current *and* deepest boost duty; that's the thermal
corner.

---

## Phase 03 — Power-stage component design

**Goal: inductor, MOSFETs, capacitors, gate drive.**

- **Switching frequency = 50 kHz.** Low switching loss with Si MOSFETs, forgiving
  EMI, and TIM1 (72 MHz) gives 1440 PWM steps (~10.5-bit) of duty resolution.
  Push to 100 kHz+ only later with GaN / low-Q_g FETs.
- **Inductor = 22 µH**, I_sat ≥ 35 A, DCR ≤ 5 mΩ (≈ 6 A ripple).
- **MOSFETs Q1–Q4 = 100 V**, R_DS(on) ≤ 5 mΩ, low Q_g. 100 V (not 80 V) for
  headroom over 58 V + switching-node ringing.
- **Capacitors:** ~1000 µF bulk + 4×10 µF ceramic per side, all 100 V, low-ESR,
  with adequate RMS-ripple rating (see calcs).
- **Gate drivers:** 2 × half-bridge with bootstrap, > 80 V, ~100 ns dead-time.

Full part list in [04 · BOM](04-bom.md).

---

## Phase 04 — Sensing & protection

**Goal: feedback + fail-safe, designed together.**

**Feedback → STM32 ADC:**
- Vbat, Vbus via resistor dividers (18 kΩ/1 kΩ → 1/19, 0–60 V → 0–3.16 V).
- Current — **must be bidirectional**: Hall sensor (ACS758-50B) or shunt +
  bidirectional current-sense amp.
- Heatsink NTC for over-temperature.

**Protection layers:**

| Fault | Detect | Response |
|---|---|---|
| Overcurrent (OCP) | HW comparator on current | → TIM1 `BKIN` instant cutoff + SW backstop |
| Bus over-voltage | ADC threshold | disable PWM, latch fault |
| Battery under/over-voltage | ADC threshold | stop charge/discharge |
| Over-temperature | NTC via ADC | foldback / shutdown |
| Shoot-through | TIM1 dead-time (HW) | ~100 ns insertion |

**Critical:** OCP must trip in *hardware* (comparator → break input). At 50 kHz a
software-only trip is far too slow to save the FETs in a hard short.

---

## Phase 05 — Control architecture

**Goal: loops + mode manager.** Details in
[05 · Control Design](05-control-design.md).

Average-current-mode control: an outer voltage loop sets a current reference; an
inner current loop sets duty. A mode manager picks buck/boost with hysteresis.

```
Vref ─►(Σ)─► Voltage PI ─► Iref ─►(Σ)─► Current PI ─► duty ─► TIM1 ─► gates
        ▲                          ▲                            │
        └──── Vbus (ADC) ──────────┴──── IL (ADC) ──────────────┘
```

| STM32 peripheral | Use |
|---|---|
| TIM1 (advanced) | 4× PWM as 2 complementary pairs + hardware dead-time |
| TIM1_BKIN | hardware overcurrent break → instant gate shutdown |
| ADC1 (12-bit) | Vbat, Vbus, IL, NTC, triggered in sync with PWM via DMA |
| Control ISR | ~25 kHz: read ADC → PI → update duty → mode logic |

> **F103 caveat:** no FPU, slow-ish ADC. Fine for a 50 kHz / 25 kHz-loop
> prototype. For tighter loops or higher f_sw later, **STM32G4** (HRTIM + FPU +
> fast ADC) is the natural upgrade for digital power.

---

## Phase 06 — Schematic capture

**Goal: a buildable design.** Capture in functional sheets (KiCad / Altium):

1. **Power stage** — 4 FETs, inductor, bulk + HF caps, correct voltage ratings.
2. **Gate drive** — 2 half-bridge drivers, bootstrap diodes + caps, gate
   resistors, a derived 12 V gate-drive supply.
3. **Sensing** — dividers, current sensor, NTC, filtered into ADC pins.
4. **Protection** — overcurrent comparator → TIM1_BKIN; OVP clamp.
5. **Controller** — Blue Pill header, 3.3 V rail + decoupling, SWD, 5→3.3 V LDO.
6. **Connectors** — battery, bus, debug, fan.

Run a DRC pass and review against the Phase-02 ratings before layout. See
[03 · Schematic](03-schematic.md).

---

## Phase 07 — PCB layout

**Goal: tight loops, heat out.** At 21 A and 50 kHz, *layout is the design.*

- **Minimize each half-bridge power-loop area** (FETs + HF ceramics) — controls
  switching-node ringing and EMI. This is the single highest-risk item.
- **Wide copper / pours / many vias** on the 21 A paths; consider 2 oz copper.
- **Kelvin connections** for current sense and gate-source returns.
- **Separate power ground from signal ground**, joined at a single star point.
- **Gate drivers next to their FETs**; short gate loops.
- **Thermal vias** under FET pads to a heatsink/plane; route airflow.

---

## Phase 08 — Firmware development

**Goal: safe, measurable code built bottom-up.** See
[firmware/README.md](../firmware/README.md).

1. Clock + GPIO + SWD/UART, heartbeat LED.
2. TIM1 PWM — complementary pairs + dead-time; **scope at zero duty before power**.
3. ADC — read & scale Vbat/Vbus/IL/NTC; sanity-check vs meter.
4. Protection — test `BKIN` shutdown **before** any closed loop.
5. Open-loop duty into a low-voltage resistive load.
6. Inner current loop, then outer voltage loop; tune PI.
7. Mode manager — buck/boost handover with hysteresis.
8. CC-CV charge logic + telemetry + fault reporting.

PWM boots disabled; power is only enabled after sensing reads sane and no fault
is latched.

---

## Phase 09 — Staged bring-up

**Goal: never blow up the board.** Full checklist in
[06 · Bring-up & Test](06-bringup-and-test.md). Summary:

1. Cold checks (continuity, shorts, polarity, FET orientation).
2. Housekeeping power only — controller boots, sensing reads correctly.
3. Gate-drive verification with power rail off — scope all four gates.
4. Low-voltage power (12 V, current-limited), open-loop small duty.
5. **Verify OCP trip physically before raising power.**
6. Close loops at low voltage, then step up toward 48–58 V.
7. Approach full 1 kW gradually, watching FET/inductor temperatures.

---

## Phase 10 — Test & validation

**Goal: prove the spec.** See [06 · Bring-up & Test](06-bringup-and-test.md) for
the full pass/fail matrix — line/load regulation, efficiency map, mode
transition, transient response, bidirectional operation, thermal soak,
protection trips, EMI pre-scan. Log every test with conditions and scope
captures.

---

## Phase 11 — Iterate & productionize

**Goal: prototype → product.**

- Feed measured efficiency/thermals back into FET / inductor / heatsink choices.
- Tighten control gains from real transient data.
- If loops or f_sw must grow, migrate to **STM32G4**.
- Add proper EMI filtering and enclosure-level thermal design.
- Formalize the fault state machine, watchdog, field telemetry.
- Produce a final BOM, test report, and repeatable bring-up checklist.
