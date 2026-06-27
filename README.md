# 1 kW Bidirectional Buck-Boost Converter

A non-isolated, bidirectional **4-switch synchronous buck-boost** converter that
links a **48–58 V battery** to a regulated **54 V DC bus** at **1 kW**, with all
four MOSFETs and both control loops driven by an **STM32F103C8T6 "Blue Pill."**

Because the battery range (48–58 V) sits both below and above the 54 V bus, the
converter must *buck and boost*; because energy flows both ways (charge and
discharge), it must be *bidirectional*. The 4-switch buck-boost is the standard,
efficient, transformerless answer.

| | |
|---|---|
| Topology | 4-switch synchronous buck-boost (non-isolated) |
| Battery | 48 – 58 V |
| DC bus | 54 V (regulated) |
| Power | 1000 W |
| Direction | Bidirectional (charge + discharge) |
| Switching frequency | 50 kHz |
| Controller | STM32F103C8T6, TIM1 advanced timer, 12-bit ADC |
| Target efficiency | ≥ 96 % |

## Who this is for

This repo is a complete **design reference and framework** — the requirements,
topology, full calculations, verified control firmware, and a safe bring-up plan.
It is **not a plug-and-play kit**: there is no finished schematic file or PCB, and
the firmware needs a build setup to flash. Realizing it (schematic capture, PCB
layout, soldering, loop tuning, testing) still takes real electronics skill.
**New to power electronics? Read [docs/00-start-here.md](docs/00-start-here.md)
first** — it sets honest expectations and lists prerequisites.

## Documentation

Read the docs in order — each builds on the previous.

| # | Document | What it covers |
|---|---|---|
| 00 | [Start here](docs/00-start-here.md) | Who this is for, prerequisites, scope, glossary — **read first** |
| 01 | [Design process](docs/01-design-process.md) | The full step-by-step engineering process, every phase from spec to validation |
| 02 | [Calculations](docs/02-calculations.md) | All the math: currents, duty, inductor, MOSFET losses, capacitors, thermal |
| 03 | [Schematic & blocks](docs/03-schematic.md) | Block diagram, power stage, gate drive, sensing, protection |
| 04 | [Bill of materials](docs/04-bom.md) | Component list with ratings and example parts |
| 05 | [Control design](docs/05-control-design.md) | Loop architecture, plant models, compensator gains |
| 06 | [Bring-up & test](docs/06-bringup-and-test.md) | Staged power-up procedure and the validation test plan |
| 07 | [Wiring & connections](docs/07-wiring-and-connections.md) | Net-by-net, pin-by-pin spec to transcribe into KiCad |
| — | [Firmware](firmware/README.md) | Code structure, peripheral map, host tests |
| — | [Firmware build & flash](firmware/build/README.md) | Toolchain, CMSIS, startup/linker, flashing |

## Firmware

Bare-metal CMSIS firmware lives in [firmware/](firmware/). The control law is
hardware-independent and unit-tested on a PC:

```sh
cd firmware/test && make      # -> 9 passed, 0 failed
```

## ⚠️ Safety

This is a working design + scaffold, **not a finished, certified product**.
1 kW at ~21 A is dangerous. Every value here is a *starting point* to confirm
against datasheets, simulation, and bench measurement. Always bring up behind a
current-limited supply with the hardware overcurrent trip verified first
(see [doc 07](docs/06-bringup-and-test.md)).

## Reference material

- [MPS — Battery Charger Fundamentals](https://media.monolithicpower.com/mps_cms_document/b/a/battery-charger-fundamentals_r1.pdf) — the CC-CV charging theory behind the charge mode.
- [TI PMP21529 / TIDT046](https://www.ti.com/tool/PMP21529) — a related converter reference design.
