#include "stm32f1xx.h"

#ifndef APP_FLASH_ORIGIN
#define APP_FLASH_ORIGIN FLASH_BASE
#endif

uint32_t SystemCoreClock = 8000000U;
const uint8_t AHBPrescTable[16U] = {0,0,0,0,0,0,0,0,1,2,3,4,6,7,8,9};
const uint8_t APBPrescTable[8U] = {0,0,0,0,1,2,3,4};

void SystemInit(void)
{
  RCC->CR |= RCC_CR_HSION;
  RCC->CFGR &= 0xF8FF0000U;
  RCC->CR &= 0xFEF6FFFFU;
  RCC->CR &= 0xFFFBFFFFU;
  RCC->CFGR &= 0xFF80FFFFU;
  RCC->CIR = 0x009F0000U;
  SCB->VTOR = APP_FLASH_ORIGIN;
}

void SystemCoreClockUpdate(void)
{
  uint32_t tmp, pllmull, pllsource;
  tmp = RCC->CFGR & RCC_CFGR_SWS;
  if (tmp == RCC_CFGR_SWS_HSE) SystemCoreClock = HSE_VALUE;
  else if (tmp == RCC_CFGR_SWS_PLL) {
    pllmull = ((RCC->CFGR & RCC_CFGR_PLLMULL) >> 18U) + 2U;
    pllsource = RCC->CFGR & RCC_CFGR_PLLSRC;
    SystemCoreClock = (pllsource == 0U) ? ((HSI_VALUE >> 1U) * pllmull)
                                       : (HSE_VALUE * pllmull);
  } else SystemCoreClock = HSI_VALUE;
  SystemCoreClock >>= AHBPrescTable[(RCC->CFGR & RCC_CFGR_HPRE) >> 4U];
}
