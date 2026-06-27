# Building & Flashing the Firmware

Two supported paths. **If you're newer to this, use Path A (STM32CubeIDE)** — it
bundles the compiler, CMSIS, startup, and linker script for you. Path B is the
command-line build using the files in this folder.

---

## Path A — STM32CubeIDE (easiest)

1. Install **STM32CubeIDE** (free, from ST).
2. *File → New → STM32 Project* → select part **STM32F103C8T6** → finish.
   Let it generate with CMSIS (you can choose "Empty" / register-level; you do
   **not** need the HAL for this firmware).
3. **Delete** the auto-generated `main.c`. Copy in our sources:
   - `firmware/src/main.c`, `firmware/src/control.c`
   - `firmware/inc/config.h`, `firmware/inc/control.h`  (add `inc/` to include paths)
4. Keep CubeIDE's generated `startup_*.s`, linker script, and `system_stm32f1xx.c`
   (they replace the ones in this `build/` folder — don't use both).
5. Build (hammer icon), then flash with an ST-Link (Run).

> If CubeIDE generated a `SystemClock_Config()` / HAL clock setup, remove the call
> to it — our `clock_init()` in `main.c` configures the 72 MHz PLL directly.

---

## Path B — arm-none-eabi-gcc + Make (command line)

### 1. Install the toolchain

- **macOS:** `brew install --cask gcc-arm-embedded` (or the ARM installer)
- **Linux:** `sudo apt install gcc-arm-none-eabi` (or ARM's tarball)
- Flashing tools: `stlink` (`st-flash`) or `openocd`.

### 2. Fetch CMSIS (one-time)

The build needs two header sets — ARM's CMSIS-Core and ST's F1 device header:

```sh
mkdir -p ~/cmsis && cd ~/cmsis
git clone --depth 1 https://github.com/ARM-software/CMSIS_6.git
git clone --depth 1 https://github.com/STMicroelectronics/cmsis-device-f1.git
```

This provides:
- `~/cmsis/CMSIS_6/CMSIS/Core/Include/core_cm3.h`  (and `cmsis_gcc.h`, etc.)
- `~/cmsis/cmsis-device-f1/Include/stm32f1xx.h`     (and `stm32f103xb.h`)

### 3. Build

```sh
cd firmware/build
make check     # verifies toolchain + CMSIS paths
make           # -> firmware.elf / .bin / .hex  + size report
```

If your CMSIS lives elsewhere, pass the paths:

```sh
make CMSIS_CORE=/path/CMSIS/Core/Include CMSIS_DEVICE=/path/Include
```

### 4. Flash

```sh
make flash        # via st-flash (ST-Link)
# or
make flash-ocd    # via OpenOCD
```

---

## What's in this folder

| File | Purpose |
|---|---|
| `STM32F103C8Tx_FLASH.ld` | Linker script — 64 KB flash, 20 KB RAM |
| `startup_stm32f103xb.c` | Vector table + reset handler (copies .data, zeros .bss, calls main) |
| `system_stm32f1xx.c` | Minimal `SystemInit()` + `SystemCoreClock` |
| `Makefile` | Build / flash / size / check targets |

## ⚠️ Before you flash to a board driving real power

Follow the staged bring-up in
[docs/06-bringup-and-test.md](../../docs/06-bringup-and-test.md). In particular:
flash and verify **PWM at zero duty on the bench with no power rail** and confirm
the **hardware overcurrent trip** works *before* any battery or bus voltage is
connected. The firmware boots with PWM disabled by design — keep it that way until
every check passes.

## Note on register-level details

`main.c` uses CMSIS register definitions and is a **starting-point scaffold**.
Some peripheral details — notably the **ADC external-trigger source selection**
(`ADC_CR2_EXTSEL` / using TIM1 to trigger the ADC) — must be verified against
**RM0008** for your exact configuration; the F103 ADC triggers from specific timer
events (e.g. TIM1_CC1) rather than a generic "TIM1 update," so confirm the routing
and adjust if conversions don't start. Scope-verify ADC timing during bring-up.
