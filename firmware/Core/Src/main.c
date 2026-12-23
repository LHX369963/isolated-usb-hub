#include "main.h"
#include "switch_control.h"
#include "usb_device.h"
#include "usbd_cdc_if.h"

static void SystemClock_Config(void);

#if POWER_LOAD_TEST
/* Temporary bench-only load.  The MCU already runs at the F103 maximum
 * 72 MHz; this only enables otherwise-unused on-chip activity and does not
 * short GPIOs or deliberately exceed pin/current ratings. */
static void PowerLoad_Init(void)
{
  volatile uint32_t delay;

  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_ADC1_CLK_ENABLE();
  __HAL_RCC_ADC2_CLK_ENABLE();
  __HAL_RCC_TIM2_CLK_ENABLE();
  __HAL_RCC_TIM3_CLK_ENABLE();
  __HAL_RCC_TIM1_CLK_ENABLE();
  __HAL_RCC_CRC_CLK_ENABLE();

  /* PA0/PA1 are unused analog inputs, reducing input-buffer current. */
  GPIOA->CRL &= ~0xFFU;
  MODIFY_REG(RCC->CFGR, RCC_CFGR_ADCPRE, RCC_CFGR_ADCPRE_DIV6);

  ADC1->SMPR2 = 7U << ADC_SMPR2_SMP0_Pos;
  ADC2->SMPR2 = 7U << ADC_SMPR2_SMP0_Pos;
  ADC1->SQR1 = 0U; ADC1->SQR3 = 0U;
  ADC2->SQR1 = 0U; ADC2->SQR3 = 0U;
  ADC1->CR2 = ADC_CR2_ADON;
  ADC2->CR2 = ADC_CR2_ADON;
  for (delay = 0U; delay < 1000U; ++delay) { }
  ADC1->CR2 |= ADC_CR2_RSTCAL; while ((ADC1->CR2 & ADC_CR2_RSTCAL) != 0U) { }
  ADC2->CR2 |= ADC_CR2_RSTCAL; while ((ADC2->CR2 & ADC_CR2_RSTCAL) != 0U) { }
  ADC1->CR2 |= ADC_CR2_CAL; while ((ADC1->CR2 & ADC_CR2_CAL) != 0U) { }
  ADC2->CR2 |= ADC_CR2_CAL; while ((ADC2->CR2 & ADC_CR2_CAL) != 0U) { }
  ADC1->CR2 |= ADC_CR2_CONT | ADC_CR2_EXTTRIG | ADC_CR2_SWSTART;
  ADC2->CR2 |= ADC_CR2_CONT | ADC_CR2_EXTTRIG | ADC_CR2_SWSTART;

  TIM2->PSC = 0U; TIM2->ARR = 0U; TIM2->EGR = TIM_EGR_UG; TIM2->CR1 = TIM_CR1_CEN;
  TIM3->PSC = 0U; TIM3->ARR = 0U; TIM3->EGR = TIM_EGR_UG; TIM3->CR1 = TIM_CR1_CEN;
  TIM1->PSC = 0U; TIM1->ARR = 0U; TIM1->EGR = TIM_EGR_UG; TIM1->CR1 = TIM_CR1_CEN;
  CRC->CR = CRC_CR_RESET;
}

static inline void PowerLoad_Task(void)
{
  uint32_t sample = ADC1->DR ^ ADC2->DR ^ TIM2->CNT ^ TIM3->CNT ^ TIM1->CNT;
  CRC->DR = sample;
}
#else
static inline void PowerLoad_Init(void) { }
static inline void PowerLoad_Task(void) { }
#endif

int main(void)
{
  HAL_Init();
  SystemClock_Config();
  SwitchControl_Init();

  MX_USB_DEVICE_Init();
  PowerLoad_Init();

  while (1) {
    CDC_CommandTask();
    SwitchControl_Service();
    PowerLoad_Task();
  }
}

static void SystemClock_Config(void)
{
  RCC_OscInitTypeDef osc = {0};
  RCC_ClkInitTypeDef clk = {0};
  RCC_PeriphCLKInitTypeDef periph = {0};

  osc.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  osc.HSEState = RCC_HSE_ON;
  osc.HSEPredivValue = RCC_HSE_PREDIV_DIV1;
  osc.PLL.PLLState = RCC_PLL_ON;
  osc.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  /* Use the conventional 72 MHz system clock and PLL/1.5 USB clock, as in
   * the STM32CubeF1 CDC examples. */
  osc.PLL.PLLMUL = RCC_PLL_MUL9;
  if (HAL_RCC_OscConfig(&osc) != HAL_OK) Error_Handler();

  periph.PeriphClockSelection = RCC_PERIPHCLK_USB;
  periph.UsbClockSelection = RCC_USBCLKSOURCE_PLL_DIV1_5;
  if (HAL_RCCEx_PeriphCLKConfig(&periph) != HAL_OK) Error_Handler();

  clk.ClockType = RCC_CLOCKTYPE_SYSCLK | RCC_CLOCKTYPE_HCLK |
                  RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
  clk.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  clk.AHBCLKDivider = RCC_SYSCLK_DIV1;
  clk.APB1CLKDivider = RCC_HCLK_DIV2;
  clk.APB2CLKDivider = RCC_HCLK_DIV1;
  if (HAL_RCC_ClockConfig(&clk, FLASH_LATENCY_2) != HAL_OK) Error_Handler();
}

void Error_Handler(void)
{
  __disable_irq();
  while (1) { }
}
