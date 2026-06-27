/**
 * system_stm32f1xx.c  —  minimal CMSIS system file
 *
 * The CMSIS device header expects a global SystemCoreClock and a SystemInit().
 * Our clock_init() in main.c does the actual PLL setup and updates
 * SystemCoreClock, so SystemInit() here only needs to leave the chip in a
 * safe default state.
 */
#include <stdint.h>

/* Default at boot: 8 MHz internal HSI. clock_init() raises this to 72 MHz. */
uint32_t SystemCoreClock = 8000000U;

void SystemInit(void)
{
    /* Nothing required before main(): the F103 boots on HSI and our
     * clock_init() configures HSE+PLL. Left intentionally minimal.
     * (If you later relocate the vector table to RAM or use an external
     * bootloader, set SCB->VTOR here.) */
}
