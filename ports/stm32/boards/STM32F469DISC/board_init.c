#include "py/mphal.h"
#include "storage.h"
#include "stm32f4xx_hal.h"

#ifdef MICROPY_F469DISC_USE_SOFTSPI

// SPI flash WP and HOLD pins on STM32F469I-DISCO
#define SPIFLASH_WP                 (pin_F7)
#define SPIFLASH_HOLD               (pin_F6)

void STM32F469DISC_board_early_init(void) {
    // set SPI flash WP and HOLD pins high
    mp_hal_pin_output(SPIFLASH_WP);
    mp_hal_pin_output(SPIFLASH_HOLD);
    mp_hal_pin_write(SPIFLASH_WP, 1);
    mp_hal_pin_write(SPIFLASH_HOLD, 1);
}

#else // MICROPY_F469DISC_USE_SOFTSPI

void STM32F469DISC_board_early_init(void) {
    // Configure PLLSAI for the DSI/LTDC display before peripheral init.
    RCC->CR &= ~RCC_CR_PLLSAION;
    while (RCC->CR & RCC_CR_PLLSAIRDY) {
    }
    RCC->PLLSAICFGR = (384U << RCC_PLLSAICFGR_PLLSAIN_Pos)
                    | (7U << RCC_PLLSAICFGR_PLLSAIR_Pos);
    RCC->DCKCFGR = (RCC->DCKCFGR & ~RCC_DCKCFGR_PLLSAIDIVR) | RCC_PLLSAIDIVR_2;
    RCC->CR |= RCC_CR_PLLSAION;
    while (!(RCC->CR & RCC_CR_PLLSAIRDY)) {
    }
}

#endif // MICROPY_F469DISC_USE_SOFTSPI
