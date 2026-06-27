# 06 · Bring-up & Test

Power-electronics bring-up is **incremental on purpose**. Never jump to full
voltage/power. Work behind a current-limited bench supply, with a fused load, and
keep one hand off the board.

## A. Bench setup

- Current-limited DC supply (start low, e.g. 12 V, with a tight current limit).
- Electronic or resistive load, fused.
- Oscilloscope with adequate bandwidth for the 50 kHz switching node + ringing.
- Multimeter, IR thermometer or thermocouples on FETs/inductor.
- SWD debugger (ST-Link) and serial terminal for telemetry.

## B. Staged power-up checklist

> Do not advance a step until the previous one passes.

1. **Cold checks (no power).**
   - [ ] Continuity / no shorts across battery and bus terminals.
   - [ ] Electrolytic polarity correct.
   - [ ] MOSFET orientation and gate-drive connections correct.
2. **Housekeeping power only** (3.3 V / 12 V rails, power rail OFF).
   - [ ] Controller boots; heartbeat LED blinks.
   - [ ] ADC reads Vbat/Vbus/IL/NTC sanely (compare to meter).
   - [ ] Firmware self-check (`sensing_sane()`) passes.
3. **Gate-drive verification** (power rail still OFF, PWM enabled at low duty).
   - [ ] Scope all four gate signals — correct complementary pairs.
   - [ ] **Dead-time present** (~100 ns), no overlap.
4. **Low-voltage power** (e.g. 12 V, current-limited) into a load, open-loop small
   duty.
   - [ ] Switching node clean; ringing within MOSFET V_DS margin.
   - [ ] Current and voltage track expectations.
5. **Verify overcurrent protection physically** — force the OCP comparator (or a
   controlled over-current) and confirm **TIM1_BKIN kills the gates instantly**.
   - [ ] OCP trips and latches FAULT (LED solid); PWM off.
6. **Close the loops at low voltage.**
   - [ ] Tune inner current loop (see [05 · Control](05-control-design.md)).
   - [ ] Tune outer voltage loop; Vbus regulates.
7. **Step up toward operating voltage** (48–58 V battery, 54 V bus) gradually.
8. **Approach full 1 kW** in steps, watching FET and inductor temperatures.

## C. Validation test matrix (Phase 10)

| # | Test | Method | Pass criterion |
|---|---|---|---|
| 1 | Line regulation | Sweep Vbat 48→58 V at fixed load | Vbus = 54 V ± tolerance |
| 2 | Load regulation | Sweep load 0→1 kW at fixed Vbat | Vbus within spec, stable |
| 3 | Efficiency map | Measure Pin/Pout across Vbat & load | ≥ 96 % at rated |
| 4 | Mode transition | Sweep Vbat across 54 V | smooth buck↔boost, no glitch/oscillation |
| 5 | Transient response | Load step (e.g. 50→100 %) | bounded overshoot, fast settle |
| 6 | Bidirectional | Charge then discharge | CC-CV correct; clean direction reversal |
| 7 | Thermal soak | 1 kW for ≥ 1 h | temperatures stable below limits |
| 8 | OCP | Force over-current | HW trip, safe shutdown, no damage |
| 9 | OVP | Force bus over-voltage | trip, PWM off |
| 10 | UVP | Battery below threshold | discharge stops |
| 11 | OTP | Heat heatsink past trip | foldback / shutdown |
| 12 | EMI pre-scan | Near-field probe / LISN | within margin |

## D. Logging

Record every test with: conditions (Vbat, Vbus, load), measured result, and scope
captures of the switching node and transients. This data set is what justifies
any later move to higher power, higher f_sw, or a production controller (Phase 11).

## E. Common bring-up failures & first checks

| Symptom | Likely cause | First check |
|---|---|---|
| FETs blow on first power | shoot-through / power-loop ringing | dead-time, layout loop, gate timing |
| Bus overshoots / oscillates | underdamped / over-aggressive gains | lower loop gains, check load damping |
| Won't regulate, sits at duty min/max | sense sign/scale wrong | verify ADC scaling & current sign |
| OCP nuisance trips | threshold too low / noisy sense | filter sense, raise/calibrate I_TRIP |
| Chatter near 54 V | mode hysteresis too small | increase `MODE_HYST_V` |
