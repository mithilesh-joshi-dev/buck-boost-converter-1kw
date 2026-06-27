# 00 · Start Here

Read this before anything else. It tells you **who this repo is for**, what it
does and does **not** give you, the order to work through it, and the vocabulary
you'll need.

---

## ⚡ Honest reality check

This is a **1 kW converter carrying ~21 A at up to 58 V**. That is enough energy
to start a fire, weld metal, destroy parts instantly, and injure you. A lithium
battery added to the mix can vent or burn if mishandled.

**This repo is a complete *design reference and framework* — not a paint-by-numbers
kit.** It will teach you the process, give you the math, the topology, verified
control firmware, and a safe bring-up plan. It will **not** turn someone with no
electronics background into someone who can safely build this unsupervised.

To follow this successfully you should already be comfortable with:

- Ohm's law, basic DC circuits, reading a schematic.
- What a MOSFET, inductor, and capacitor do.
- Using a multimeter and an oscilloscope.
- Soldering, and basic lab safety around voltage and current.
- A little C programming and flashing an STM32.

**If those are new to you:** that's fine — but treat this as something to *grow
into*, and find an experienced mentor before you connect real power. Consider
building a small, low-power buck converter first to learn the workflow safely.

---

## What this repo gives you ✅ vs what you must still do ⚠️

| Area | In this repo ✅ | You still need to ⚠️ |
|---|---|---|
| Requirements & topology | Fully specified & justified | Confirm battery chemistry / cell count |
| Calculations | All worked out ([doc 02](02-calculations.md)) | Re-check against your exact parts |
| Component selection | BOM with ratings & example parts ([doc 04](04-bom.md)) | Verify availability, footprints, buy & confirm datasheets |
| Schematic | Full net-by-net, pin-by-pin wiring spec ([doc 07](07-wiring-and-connections.md)) + block diagram ([doc 03](03-schematic.md)) | **Transcribe it into KiCad/Altium** and run DRC |
| PCB | Layout *rules* ([doc 01 ph.07](01-design-process.md#phase-07--pcb-layout)) | **Lay out and fabricate the board** (this is expert work) |
| Control law | Written & unit-tested ([firmware/](../firmware/)) | Tune the gains on your hardware |
| Firmware build | Startup + linker + Makefile + CubeIDE path ([build/](../firmware/build/README.md)) | Install toolchain, fetch CMSIS, then `make` & flash |
| Sensing circuits | Scaling math + topology | Build the dividers, **level-shift the 5 V current sensor to 3.3 V**, wire the NTC |
| Protection | HW + SW design, OTP/OCP/OVP in code | Build the overcurrent comparator hardware |
| Bring-up & test | Full staged procedure ([doc 07](06-bringup-and-test.md)) | Actually perform it, with a current-limited supply |

The honest summary: **the engineering thinking is done for you; the physical
realization (schematic capture, PCB, soldering, tuning, testing) is still a real
project that needs real skills.**

---

## The order to work through it

1. **[00 · Start Here](00-start-here.md)** ← you are here.
2. **[01 · Design Process](01-design-process.md)** — read end to end once to see
   the whole journey before diving into details.
3. **[02 · Calculations](02-calculations.md)** — understand *why* every value is
   what it is. Redo the math yourself.
4. **[03 · Schematic](03-schematic.md)** + **[07 · Wiring & Connections](07-wiring-and-connections.md)** + **[04 · BOM](04-bom.md)** — capture the schematic from the
   net/pin tables and gather parts.
5. **[05 · Control Design](05-control-design.md)** + **[firmware/](../firmware/)** —
   understand the loops; run the host tests (`cd firmware/test && make`); set up
   the build ([firmware/build/](../firmware/build/README.md)).
6. **PCB layout** — follow the rules in doc 01, phase 07. Get a review from
   someone experienced before fabricating.
7. **[06 · Bring-up & Test](06-bringup-and-test.md)** — the slow, careful,
   one-step-at-a-time power-up. **Do not skip steps.**

---

## Decide these first (they change everything downstream)

- [ ] **Battery chemistry & cell count.** 48–58 V ≈ 13S Li-ion or ~16S LiFePO₄ —
      this sets the true max charge voltage and every protection threshold.
- [ ] **Direction in practice.** Will you charge, discharge, or both on day one?
- [ ] **Cooling.** Max ambient temperature and whether you have a fan/heatsink.
- [ ] **Your skill & mentorship.** Be honest. Get help if this is your first
      power-electronics build.

---

## Glossary (plain-language)

| Term | Meaning |
|---|---|
| **Buck** | Step voltage *down* (e.g. 58 V → 54 V). |
| **Boost** | Step voltage *up* (e.g. 48 V → 54 V). |
| **Buck-boost** | Can do either — needed because the battery is both above and below 54 V. |
| **Bidirectional** | Energy can flow both ways: battery→bus (discharge) and bus→battery (charge). |
| **Non-isolated** | Battery and bus share a common ground (no transformer). |
| **Synchronous** | Uses MOSFETs instead of diodes for the "lower" switch → more efficient. |
| **Duty cycle (D)** | Fraction of each switching period a switch is on; sets the voltage ratio. |
| **fsw** | Switching frequency (how fast the MOSFETs turn on/off) — 50 kHz here. |
| **PWM** | Pulse-width modulation — the on/off signal that drives the MOSFETs. |
| **Dead-time** | Tiny gap where both switches in a leg are off, to prevent a short (shoot-through). |
| **Shoot-through** | Both switches in a leg on at once = direct short = dead FETs. |
| **CC-CV** | Constant-Current then Constant-Voltage — the standard battery charge profile. |
| **OCP / OVP / UVP / OTP** | Over-Current / Over-Voltage / Under-Voltage / Over-Temperature Protection. |
| **MOSFET (Q)** | The fast electronic switch that does the power conversion. |
| **Gate driver** | Chip that turns the MOSFETs on/off hard and fast. |
| **Inductor (L)** | Energy-storage coil; smooths current between the two legs. |
| **Bulk / HF caps** | Big capacitors hold voltage; small ceramic ones handle fast current spikes. |
| **Ripple** | Small AC wiggle on a DC current or voltage. |
| **Star ground** | Joining grounds at a single point to avoid noise. |
| **ADC** | Analog-to-Digital Converter — how the STM32 "reads" voltages and currents. |
| **Plant** | Control-theory name for "the thing being controlled" (the power stage). |
| **PI controller** | Proportional-Integral feedback that drives error to zero. |

---

When you've read this, continue to **[01 · Design Process](01-design-process.md)**.
