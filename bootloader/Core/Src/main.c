#include <stdint.h>

#include "stm32f103x6.h"

/*
 * The application is linked only once, at APP_BASE. STAGE_BASE is a
 * non-executable staging area: the USB application writes a complete image
 * there, then the bootloader copies it to APP_BASE on the next reset.
 */
#define FLASH_BASE       0x08000000UL
#define PAGE_SIZE        0x00000400UL
#define BOOT_SIZE        0x00000400UL
#define APP_BASE         (FLASH_BASE + BOOT_SIZE)
#define APP_SIZE         0x00003C00UL       /* 15 KiB */
#define STAGE_BASE       (APP_BASE + APP_SIZE)
#define STAGE_SIZE       0x00003C00UL       /* 15 KiB; leaves metadata page */
#define META_BASE        0x08007C00UL
#define META_MAGIC       0x53544147UL       /* "STAG" */
#define META_PENDING     0xFFFFFFFEUL
#define META_COMMIT      0x434F4D54UL       /* "COMT" */

#define SRAM_START       0x20000000UL
#define SRAM_END         0x20002800UL

#define SCB_VTOR         (*(volatile uint32_t *)0xE000ED08UL)
#define NVIC_ICER        ((volatile uint32_t *)0xE000E180UL)
#define SYST_CSR         (*(volatile uint32_t *)0xE000E010UL)

typedef struct {
  uint32_t magic;
  uint32_t length;
  uint32_t image_crc;
  uint32_t state;
  uint32_t commit;
  uint32_t reserved[4];
} image_meta_t;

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

static uint8_t vector_is_valid(void)
{
  uint32_t sp = *(const uint32_t *)APP_BASE;
  uint32_t reset = *(const uint32_t *)(APP_BASE + 4U);
  return sp >= SRAM_START && sp <= SRAM_END && (sp & 3U) == 0U &&
         (reset & 1U) != 0U && (reset & ~1UL) >= APP_BASE &&
         (reset & ~1UL) < (APP_BASE + APP_SIZE);
}

static uint8_t image_crc_valid(uint32_t base, uint32_t length,
                               uint32_t expected_crc)
{
  uint32_t sp = *(const uint32_t *)base;
  uint32_t reset = *(const uint32_t *)(base + 4U);
  if (length == 0U || length > STAGE_SIZE) return 0U;
  /* The staged copy contains the same vector table, linked for APP_BASE. */
  if (sp < SRAM_START || sp > SRAM_END || (sp & 3U) != 0U ||
      (reset & 1U) == 0U || (reset & ~1UL) < APP_BASE ||
      (reset & ~1UL) >= APP_BASE + APP_SIZE) return 0U;
  return (uint8_t)(crc32((const uint8_t *)base, length) == expected_crc);
}

static uint8_t flash_wait(void)
{
  uint32_t timeout = 8000000UL;
  while ((FLASH->SR & FLASH_SR_BSY) != 0U && timeout-- != 0U) { }
  return (uint8_t)(timeout != 0U &&
                   (FLASH->SR & (FLASH_SR_PGERR | FLASH_SR_WRPRTERR)) == 0U);
}

static void flash_unlock(void)
{
  if ((FLASH->CR & FLASH_CR_LOCK) != 0U) {
    FLASH->KEYR = FLASH_KEY1;
    FLASH->KEYR = FLASH_KEY2;
  }
}

static void flash_lock(void)
{
  FLASH->CR |= FLASH_CR_LOCK;
}

static uint8_t flash_erase(uint32_t base, uint32_t size)
{
  uint32_t pages = (size + PAGE_SIZE - 1U) / PAGE_SIZE;
  flash_unlock();
  FLASH->SR = FLASH_SR_EOP | FLASH_SR_PGERR | FLASH_SR_WRPRTERR;
  for (uint32_t page = 0U; page < pages; ++page) {
    FLASH->CR = FLASH_CR_PER;
    FLASH->AR = base + page * PAGE_SIZE;
    FLASH->CR = FLASH_CR_PER | FLASH_CR_STRT;
    if (!flash_wait()) { flash_lock(); return 0U; }
    FLASH->SR = FLASH_SR_EOP;
  }
  return 1U;
}

static uint8_t flash_halfword(uint32_t address, uint16_t value)
{
  FLASH->CR = FLASH_CR_PG;
  *(volatile uint16_t *)address = value;
  if (!flash_wait() || *(const uint16_t *)address != value) return 0U;
  FLASH->SR = FLASH_SR_EOP;
  return 1U;
}

static uint8_t flash_write(uint32_t address, const uint8_t *data,
                           uint32_t length)
{
  for (uint32_t i = 0U; i < length; i += 2U) {
    uint16_t value = data[i];
    if (i + 1U < length) value |= (uint16_t)data[i + 1U] << 8U;
    else value |= 0xFF00U;
    if (!flash_halfword(address + i, value)) return 0U;
  }
  return 1U;
}

static uint8_t stage_to_app(const image_meta_t *meta)
{
  if (!image_crc_valid(STAGE_BASE, meta->length, meta->image_crc)) return 0U;
  if (!flash_erase(APP_BASE, APP_SIZE)) { flash_lock(); return 0U; }
  if (!flash_write(APP_BASE, (const uint8_t *)STAGE_BASE, meta->length)) {
    flash_lock(); return 0U;
  }
  if (!image_crc_valid(APP_BASE, meta->length, meta->image_crc)) {
    flash_lock(); return 0U;
  }
  flash_unlock();
  if (!flash_halfword(META_BASE + 16U, (uint16_t)META_COMMIT) ||
      !flash_halfword(META_BASE + 18U, (uint16_t)(META_COMMIT >> 16U))) {
    flash_lock(); return 0U;
  }
  flash_lock();
  return 1U;
}

static void jump_to_application(void)
{
  uint32_t i;
  uint32_t stack = *(const uint32_t *)APP_BASE;
  uint32_t reset = *(const uint32_t *)(APP_BASE + 4U);

  __asm volatile("cpsid i" ::: "memory");
  SYST_CSR = 0U;
  for (i = 0U; i < 8U; ++i) NVIC_ICER[i] = 0xFFFFFFFFUL;
  SCB_VTOR = APP_BASE;
  __asm volatile("msr msp, %0\n cpsie i\n bx %1" ::
                 "r"(stack), "r"(reset) : "memory");
  for (;;) { }
}

void SystemInit(void) {}
void __libc_init_array(void) {}

int main(void)
{
  const image_meta_t *meta = (const image_meta_t *)META_BASE;
  uint8_t meta_ok = (uint8_t)(meta->magic == META_MAGIC &&
                              meta->length != 0U &&
                              meta->length <= STAGE_SIZE &&
                              meta->state == META_PENDING);

  if (meta_ok) {
    /* If power failed while copying, the valid staged image remains and this
     * path simply retries. If copying completed before power failed, the
     * application CRC is already good and only the separate erased commit
     * word is programmed. */
    if (image_crc_valid(APP_BASE, meta->length, meta->image_crc)) {
      flash_unlock();
      (void)flash_halfword(META_BASE + 16U, (uint16_t)META_COMMIT);
      (void)flash_halfword(META_BASE + 18U, (uint16_t)(META_COMMIT >> 16U));
      flash_lock();
    } else if (!stage_to_app(meta)) {
      if (!vector_is_valid()) for (;;) { __asm volatile("nop"); }
    }
  }

  if (vector_is_valid()) jump_to_application();
  for (;;) { __asm volatile("nop"); }
}
