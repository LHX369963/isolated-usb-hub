#include "fw_update.h"
#include "stm32f1xx_hal.h"
#include <string.h>

typedef struct {
  uint32_t magic;
  uint32_t length;
  uint32_t image_crc;
  uint32_t state;
  uint32_t commit;
  uint32_t reserved[4];
} UpdateMeta;

#define UPDATE_PENDING 0xFFFFFFFEUL

static uint32_t expected_length;
static uint32_t expected_crc;
static uint32_t received;
static uint8_t update_open;

static uint32_t crc32(const uint8_t *data, uint32_t length)
{
  uint32_t crc = 0xFFFFFFFFUL;
  while (length-- != 0U) {
    uint32_t bit;
    crc ^= *data++;
    for (bit = 0U; bit < 8U; ++bit)
      crc = (crc >> 1U) ^ (0xEDB88320UL & (0U - (crc & 1U)));
  }
  return ~crc;
}

static uint32_t rd32(const uint8_t *p)
{
  return (uint32_t)p[0] | ((uint32_t)p[1] << 8U) |
         ((uint32_t)p[2] << 16U) | ((uint32_t)p[3] << 24U);
}

static uint8_t flash_write(const uint8_t *data, uint32_t address,
                           uint32_t length)
{
  for (uint32_t i = 0U; i < length; i += 2U) {
    uint16_t half = data[i];
    if (i + 1U < length) half |= (uint16_t)data[i + 1U] << 8U;
    else half |= 0xFF00U;
    if (HAL_FLASH_Program(FLASH_TYPEPROGRAM_HALFWORD, address + i, half) != HAL_OK)
      return 0U;
  }
  return 1U;
}

static uint8_t flash_wait_raw(void)
{
  uint32_t timeout = 8000000UL;
  while ((FLASH->SR & FLASH_SR_BSY) != 0U && timeout-- != 0U) { }
  return (uint8_t)(timeout != 0U &&
                   (FLASH->SR & (FLASH_SR_PGERR | FLASH_SR_WRPRTERR)) == 0U);
}

static uint8_t erase_staging(void)
{
  HAL_FLASH_Unlock();
  FLASH->SR = FLASH_SR_EOP | FLASH_SR_PGERR | FLASH_SR_WRPRTERR;
  for (uint32_t page = 0U; page < FW_STAGE_PAGES; ++page) {
    FLASH->CR = FLASH_CR_PER;
    FLASH->AR = FW_STAGE_BASE + page * FLASH_PAGE_SIZE;
    FLASH->CR = FLASH_CR_PER | FLASH_CR_STRT;
    if (!flash_wait_raw()) { HAL_FLASH_Lock(); return 0U; }
    FLASH->SR = FLASH_SR_EOP;
    FLASH->CR &= ~FLASH_CR_PER;
  }
  return 1U;
}

static uint8_t write_pending_metadata(void)
{
  UpdateMeta next;
  FLASH_EraseInitTypeDef erase = {0};
  uint32_t error = 0U;

  memset(&next, 0xFF, sizeof(next));
  next.magic = FW_MAGIC;
  next.length = expected_length;
  next.image_crc = expected_crc;
  next.state = UPDATE_PENDING;

  erase.TypeErase = FLASH_TYPEERASE_PAGES;
  erase.PageAddress = FW_META_BASE;
  erase.NbPages = 1U;
  if (HAL_FLASHEx_Erase(&erase, &error) != HAL_OK) return 0U;
  return flash_write((const uint8_t *)&next, FW_META_BASE, sizeof(next));
}

void FW_UpdateBegin(const uint8_t *payload, uint16_t length, uint8_t *status)
{
  /* The one application image is linked for FW_APP_BASE. It is always staged
   * in the non-executable second area; there is no target choice for the host. */
  if (length != 8U) { *status = 1U; return; }
  expected_length = rd32(&payload[0]);
  expected_crc = rd32(&payload[4]);
  if (expected_length == 0U || expected_length > FW_STAGE_SIZE) {
    *status = 2U; return;
  }

  if (!erase_staging()) { *status = 3U; return; }
  received = 0U;
  update_open = 1U;
  *status = 0U;
}

void FW_UpdateData(const uint8_t *payload, uint16_t length, uint8_t *status)
{
  uint32_t offset;
  uint16_t n;
  if (!update_open || length < 6U) { *status = 4U; return; }
  offset = rd32(payload);
  n = (uint16_t)payload[4] | ((uint16_t)payload[5] << 8U);
  if ((uint32_t)n + 6U != length || offset != received ||
      offset + n > expected_length ||
      !flash_write(payload + 6U, FW_STAGE_BASE + offset, n)) {
    *status = 5U; return;
  }
  received += n;
  *status = 0U;
}

void FW_UpdateEnd(uint8_t *status)
{
  uint32_t crc;
  if (!update_open || received != expected_length) { *status = 6U; return; }
  crc = crc32((const uint8_t *)FW_STAGE_BASE, expected_length);
  if (crc != expected_crc || !write_pending_metadata()) { *status = 7U; return; }
  HAL_FLASH_Lock();
  update_open = 0U;
  *status = 0U;
}
