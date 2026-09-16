#include "main.h"
#include "switch_control.h"

/* Netlist mapping, LPW5209 EN is active high:
 * port 1 -> PB0, port 2 -> PA7, port 3 -> PA6,
 * port 4 -> PA5, port 5 -> PA4, port 6 -> PA3.
 */
static uint8_t switch_mask;

static void apply_mask(uint8_t mask)
{
  uint32_t pa_set = 0U;
  uint32_t pa_reset = GPIO_PIN_3 | GPIO_PIN_4 | GPIO_PIN_5 |
                      GPIO_PIN_6 | GPIO_PIN_7;

  if ((mask & (1U << 1)) != 0U) pa_set |= GPIO_PIN_7;
  if ((mask & (1U << 2)) != 0U) pa_set |= GPIO_PIN_6;
  if ((mask & (1U << 3)) != 0U) pa_set |= GPIO_PIN_5;
  if ((mask & (1U << 4)) != 0U) pa_set |= GPIO_PIN_4;
  if ((mask & (1U << 5)) != 0U) pa_set |= GPIO_PIN_3;

  GPIOA->BSRR = (pa_set & 0xFFFFU) | ((pa_reset & ~pa_set) << 16U);
  if ((mask & 1U) != 0U) {
    GPIOB->BSRR = GPIO_PIN_0;
  } else {
    GPIOB->BRR = GPIO_PIN_0;
  }
}

void SwitchControl_Init(void)
{
  GPIO_InitTypeDef gpio = {0};

  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();

  /* Establish the transparent-hub default before changing the pins to
   * outputs.  Writing the output latch first avoids a low-going glitch when
   * the GPIO mode is switched from reset-state input to push-pull output. */
  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_3 | GPIO_PIN_4 | GPIO_PIN_5 |
                          GPIO_PIN_6 | GPIO_PIN_7, GPIO_PIN_SET);
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0, GPIO_PIN_SET);

  gpio.Pin = GPIO_PIN_3 | GPIO_PIN_4 | GPIO_PIN_5 |
             GPIO_PIN_6 | GPIO_PIN_7;
  gpio.Mode = GPIO_MODE_OUTPUT_PP;
  gpio.Pull = GPIO_NOPULL;
  gpio.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOA, &gpio);

  gpio.Pin = GPIO_PIN_0;
  HAL_GPIO_Init(GPIOB, &gpio);

  switch_mask = SWITCH_ALL_MASK;
  apply_mask(switch_mask);
}

void SwitchControl_SetMask(uint8_t mask)
{
  switch_mask = mask & SWITCH_ALL_MASK;
  apply_mask(switch_mask);
}

uint8_t SwitchControl_GetMask(void)
{
  return switch_mask;
}

int SwitchControl_SetPort(uint8_t port, uint8_t enabled)
{
  uint8_t bit;
  if ((port < 1U) || (port > SWITCH_COUNT)) return -1;
  bit = (uint8_t)(1U << (port - 1U));
  if (enabled != 0U) switch_mask |= bit;
  else switch_mask &= (uint8_t)~bit;
  apply_mask(switch_mask);
  return 0;
}
