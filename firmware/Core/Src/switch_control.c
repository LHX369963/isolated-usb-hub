#include "main.h"
#include "switch_control.h"

/* Netlist mapping, LPW5209 EN is active high:
 * port 1 -> PB0, port 2 -> PA7, port 3 -> PA6,
 * port 4 -> PA5, port 5 -> PA4, port 6 -> PA3.
 */
static uint8_t switch_mask;
static uint8_t startup_pending;
static uint8_t startup_next_port;
static uint32_t startup_deadline;

/* A short interval lets each LPW5209 charge its port capacitance before the
 * next port is enabled.  The sequence is non-blocking so USB CDC can start
 * immediately and a host command can interrupt it. */
#define STARTUP_INTERVAL_MS 30U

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

  /* Establish the safe all-off state before changing the pins to outputs.
   * The hardware 10K pull-downs on EN keep the switches off while the MCU
   * pins are still reset-state inputs. */
  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_3 | GPIO_PIN_4 | GPIO_PIN_5 |
                          GPIO_PIN_6 | GPIO_PIN_7, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0, GPIO_PIN_RESET);

  gpio.Pin = GPIO_PIN_3 | GPIO_PIN_4 | GPIO_PIN_5 |
             GPIO_PIN_6 | GPIO_PIN_7;
  gpio.Mode = GPIO_MODE_OUTPUT_PP;
  gpio.Pull = GPIO_NOPULL;
  gpio.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOA, &gpio);

  gpio.Pin = GPIO_PIN_0;
  HAL_GPIO_Init(GPIOB, &gpio);

  switch_mask = 0U;
  startup_pending = SWITCH_ALL_MASK;
  startup_next_port = 1U;
  startup_deadline = HAL_GetTick();
  apply_mask(0U);
}

void SwitchControl_Service(void)
{
  uint32_t now;
  uint8_t bit;

  if (startup_pending == 0U) return;
  now = HAL_GetTick();
  if ((int32_t)(now - startup_deadline) < 0) return;

  bit = (uint8_t)(1U << (startup_next_port - 1U));
  startup_pending = (uint8_t)(startup_pending & (uint8_t)~bit);
  switch_mask = (uint8_t)(switch_mask | bit);
  apply_mask(switch_mask);

  if (startup_pending != 0U) {
    ++startup_next_port;
    startup_deadline = now + STARTUP_INTERVAL_MS;
  }
}

static void cancel_startup(void)
{
  startup_pending = 0U;
}

void SwitchControl_SetMask(uint8_t mask)
{
  cancel_startup();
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
  cancel_startup();
  bit = (uint8_t)(1U << (port - 1U));
  if (enabled != 0U) switch_mask |= bit;
  else switch_mask &= (uint8_t)~bit;
  apply_mask(switch_mask);
  return 0;
}
