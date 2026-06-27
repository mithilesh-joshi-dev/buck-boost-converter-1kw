/**
 * startup_stm32f103xb.c  —  C startup + vector table for STM32F103C8T6
 *
 * Pure C (no assembly) for portability. On reset:
 *   1. copy .data from flash to RAM
 *   2. zero .bss
 *   3. call SystemInit() (defined in system_stm32f1xx.c)
 *   4. call __libc_init_array() for C++/init_array (harmless in C)
 *   5. call main()
 *
 * All interrupt handlers are weak aliases to Default_Handler. The two the
 * firmware actually uses (SysTick_Handler, DMA1_Channel1_IRQHandler) are
 * defined strongly in main.c and override these automatically.
 */
#include <stdint.h>

/* Symbols from the linker script */
extern uint32_t _sidata, _sdata, _edata, _sbss, _ebss, _estack;

extern int  main(void);
extern void SystemInit(void);
extern void __libc_init_array(void);

void Reset_Handler(void);
void Default_Handler(void);

/* ---- Weak handler declarations (override any of these in your code) ---- */
#define WEAK_ALIAS __attribute__((weak, alias("Default_Handler")))

void NMI_Handler(void)            WEAK_ALIAS;
void HardFault_Handler(void)      WEAK_ALIAS;
void MemManage_Handler(void)      WEAK_ALIAS;
void BusFault_Handler(void)       WEAK_ALIAS;
void UsageFault_Handler(void)     WEAK_ALIAS;
void SVC_Handler(void)            WEAK_ALIAS;
void DebugMon_Handler(void)       WEAK_ALIAS;
void PendSV_Handler(void)         WEAK_ALIAS;
void SysTick_Handler(void)        WEAK_ALIAS;

void WWDG_IRQHandler(void)            WEAK_ALIAS;
void PVD_IRQHandler(void)             WEAK_ALIAS;
void TAMPER_IRQHandler(void)          WEAK_ALIAS;
void RTC_IRQHandler(void)             WEAK_ALIAS;
void FLASH_IRQHandler(void)           WEAK_ALIAS;
void RCC_IRQHandler(void)             WEAK_ALIAS;
void EXTI0_IRQHandler(void)           WEAK_ALIAS;
void EXTI1_IRQHandler(void)           WEAK_ALIAS;
void EXTI2_IRQHandler(void)           WEAK_ALIAS;
void EXTI3_IRQHandler(void)           WEAK_ALIAS;
void EXTI4_IRQHandler(void)           WEAK_ALIAS;
void DMA1_Channel1_IRQHandler(void)   WEAK_ALIAS;   /* <- control ISR (main.c) */
void DMA1_Channel2_IRQHandler(void)   WEAK_ALIAS;
void DMA1_Channel3_IRQHandler(void)   WEAK_ALIAS;
void DMA1_Channel4_IRQHandler(void)   WEAK_ALIAS;
void DMA1_Channel5_IRQHandler(void)   WEAK_ALIAS;
void DMA1_Channel6_IRQHandler(void)   WEAK_ALIAS;
void DMA1_Channel7_IRQHandler(void)   WEAK_ALIAS;
void ADC1_2_IRQHandler(void)          WEAK_ALIAS;
void USB_HP_CAN1_TX_IRQHandler(void)  WEAK_ALIAS;
void USB_LP_CAN1_RX0_IRQHandler(void) WEAK_ALIAS;
void CAN1_RX1_IRQHandler(void)        WEAK_ALIAS;
void CAN1_SCE_IRQHandler(void)        WEAK_ALIAS;
void EXTI9_5_IRQHandler(void)         WEAK_ALIAS;
void TIM1_BRK_IRQHandler(void)        WEAK_ALIAS;
void TIM1_UP_IRQHandler(void)         WEAK_ALIAS;
void TIM1_TRG_COM_IRQHandler(void)    WEAK_ALIAS;
void TIM1_CC_IRQHandler(void)         WEAK_ALIAS;
void TIM2_IRQHandler(void)            WEAK_ALIAS;
void TIM3_IRQHandler(void)            WEAK_ALIAS;
void TIM4_IRQHandler(void)            WEAK_ALIAS;
void I2C1_EV_IRQHandler(void)         WEAK_ALIAS;
void I2C1_ER_IRQHandler(void)         WEAK_ALIAS;
void I2C2_EV_IRQHandler(void)         WEAK_ALIAS;
void I2C2_ER_IRQHandler(void)         WEAK_ALIAS;
void SPI1_IRQHandler(void)            WEAK_ALIAS;
void SPI2_IRQHandler(void)            WEAK_ALIAS;
void USART1_IRQHandler(void)          WEAK_ALIAS;
void USART2_IRQHandler(void)          WEAK_ALIAS;
void USART3_IRQHandler(void)          WEAK_ALIAS;
void EXTI15_10_IRQHandler(void)       WEAK_ALIAS;
void RTC_Alarm_IRQHandler(void)       WEAK_ALIAS;
void USBWakeUp_IRQHandler(void)       WEAK_ALIAS;

/* ---- Vector table (F103xB order, matches ST startup_stm32f103xb.s) ---- */
__attribute__((section(".isr_vector"), used))
void (* const g_pfnVectors[])(void) =
{
    (void (*)(void))(&_estack),  /* 0x00 initial stack pointer */
    Reset_Handler,
    NMI_Handler,
    HardFault_Handler,
    MemManage_Handler,
    BusFault_Handler,
    UsageFault_Handler,
    0, 0, 0, 0,                  /* reserved */
    SVC_Handler,
    DebugMon_Handler,
    0,                           /* reserved */
    PendSV_Handler,
    SysTick_Handler,

    WWDG_IRQHandler,
    PVD_IRQHandler,
    TAMPER_IRQHandler,
    RTC_IRQHandler,
    FLASH_IRQHandler,
    RCC_IRQHandler,
    EXTI0_IRQHandler,
    EXTI1_IRQHandler,
    EXTI2_IRQHandler,
    EXTI3_IRQHandler,
    EXTI4_IRQHandler,
    DMA1_Channel1_IRQHandler,
    DMA1_Channel2_IRQHandler,
    DMA1_Channel3_IRQHandler,
    DMA1_Channel4_IRQHandler,
    DMA1_Channel5_IRQHandler,
    DMA1_Channel6_IRQHandler,
    DMA1_Channel7_IRQHandler,
    ADC1_2_IRQHandler,
    USB_HP_CAN1_TX_IRQHandler,
    USB_LP_CAN1_RX0_IRQHandler,
    CAN1_RX1_IRQHandler,
    CAN1_SCE_IRQHandler,
    EXTI9_5_IRQHandler,
    TIM1_BRK_IRQHandler,
    TIM1_UP_IRQHandler,
    TIM1_TRG_COM_IRQHandler,
    TIM1_CC_IRQHandler,
    TIM2_IRQHandler,
    TIM3_IRQHandler,
    TIM4_IRQHandler,
    I2C1_EV_IRQHandler,
    I2C1_ER_IRQHandler,
    I2C2_EV_IRQHandler,
    I2C2_ER_IRQHandler,
    SPI1_IRQHandler,
    SPI2_IRQHandler,
    USART1_IRQHandler,
    USART2_IRQHandler,
    USART3_IRQHandler,
    EXTI15_10_IRQHandler,
    RTC_Alarm_IRQHandler,
    USBWakeUp_IRQHandler,
};

/* ---- Reset handler ---- */
void Reset_Handler(void)
{
    uint32_t *src = &_sidata;
    uint32_t *dst = &_sdata;
    while (dst < &_edata) *dst++ = *src++;   /* copy .data  */
    for (dst = &_sbss; dst < &_ebss; ) *dst++ = 0; /* zero .bss */

    SystemInit();
    __libc_init_array();
    main();
    for (;;) { }     /* main() should never return */
}

/* ---- Default trap: spin so a debugger can catch it ---- */
void Default_Handler(void)
{
    for (;;) { }
}
