#include "usbd_cdc_if.h"
#include "usb_device.h"
#include "switch_control.h"
#include "fw_update.h"
#include <string.h>

#define CDC_RX_PACKET_SIZE 64U
#define RX_RING_SIZE 256U

static uint8_t usb_rx_packet[CDC_RX_PACKET_SIZE];
static uint8_t line_coding[7] = {0x00, 0xC2, 0x01, 0x00, 0x00, 0x00, 0x08};
static volatile uint16_t rx_head;
static volatile uint16_t rx_tail;
static uint8_t rx_ring[RX_RING_SIZE];
static uint8_t bin_state;
static uint8_t bin_cmd;
static uint16_t bin_len;
static uint16_t bin_pos;
static uint8_t bin_payload[64];

static int8_t CDC_Init_FS(void);
static int8_t CDC_DeInit_FS(void);
static int8_t CDC_Control_FS(uint8_t cmd, uint8_t *pbuf, uint16_t length);
static int8_t CDC_Receive_FS(uint8_t *pbuf, uint32_t *Len);

USBD_CDC_ItfTypeDef USBD_Interface_fops_FS = {
  CDC_Init_FS, CDC_DeInit_FS, CDC_Control_FS, CDC_Receive_FS
};

static int8_t CDC_Init_FS(void)
{
  USBD_CDC_SetTxBuffer(&hUsbDeviceFS, NULL, 0U);
  USBD_CDC_SetRxBuffer(&hUsbDeviceFS, usb_rx_packet);
  return USBD_OK;
}

static int8_t CDC_DeInit_FS(void)
{
  return USBD_OK;
}

static int8_t CDC_Control_FS(uint8_t cmd, uint8_t *pbuf, uint16_t length)
{
  (void)length;
  if (cmd == CDC_SET_LINE_CODING) memcpy(line_coding, pbuf, sizeof(line_coding));
  else if (cmd == CDC_GET_LINE_CODING) memcpy(pbuf, line_coding, sizeof(line_coding));
  return USBD_OK;
}

static int8_t CDC_Receive_FS(uint8_t *pbuf, uint32_t *Len)
{
  uint32_t i;
  for (i = 0U; i < *Len; ++i) {
    uint16_t next = (uint16_t)((rx_head + 1U) % RX_RING_SIZE);
    if (next != rx_tail) {
      rx_ring[rx_head] = pbuf[i];
      rx_head = next;
    }
  }
  USBD_CDC_SetRxBuffer(&hUsbDeviceFS, usb_rx_packet);
  USBD_CDC_ReceivePacket(&hUsbDeviceFS);
  return USBD_OK;
}

uint8_t CDC_Transmit_FS(uint8_t *buf, uint16_t len)
{
  USBD_CDC_HandleTypeDef *hcdc =
      (USBD_CDC_HandleTypeDef *)hUsbDeviceFS.pClassData;
  if ((hcdc == NULL) || (hcdc->TxState != 0U)) return USBD_BUSY;
  USBD_CDC_SetTxBuffer(&hUsbDeviceFS, buf, len);
  return USBD_CDC_TransmitPacket(&hUsbDeviceFS);
}

static void send_text(const char *text)
{
  static uint8_t tx[96];
  uint16_t len = (uint16_t)strlen(text);
  if (len > sizeof(tx)) len = sizeof(tx);
  memcpy(tx, text, len);
  (void)CDC_Transmit_FS(tx, len);
}

static void send_state(void)
{
  static uint8_t reply[] = "STATE 0x00\r\n";
  static const char hex[] = "0123456789ABCDEF";
  uint8_t mask = SwitchControl_GetMask();
  reply[8] = (uint8_t)hex[(mask >> 4U) & 0x0FU];
  reply[9] = (uint8_t)hex[mask & 0x0FU];
  (void)CDC_Transmit_FS(reply, sizeof(reply) - 1U);
}

static char upper(char c)
{
  return ((c >= 'a') && (c <= 'z')) ? (char)(c - ('a' - 'A')) : c;
}

static uint8_t equals_ci(const char *a, const char *b)
{
  while ((*a != '\0') && (*b != '\0')) {
    if (upper(*a++) != upper(*b++)) return 0U;
  }
  return (uint8_t)((*a == '\0') && (*b == '\0'));
}

static int parse_u8(const char *s, uint8_t *value)
{
  uint32_t v = 0U;
  uint8_t base = 10U;
  uint8_t digits = 0U;
  if ((s[0] == '0') && ((s[1] == 'x') || (s[1] == 'X'))) {
    base = 16U;
    s += 2;
  }
  while (*s != '\0') {
    uint8_t d;
    char c = upper(*s++);
    if ((c >= '0') && (c <= '9')) d = (uint8_t)(c - '0');
    else if ((c >= 'A') && (c <= 'F')) d = (uint8_t)(c - 'A' + 10);
    else return -1;
    if (d >= base) return -1;
    v = v * base + d;
    if (v > 255U) return -1;
    digits = 1U;
  }
  if (digits == 0U) return -1;
  *value = (uint8_t)v;
  return 0;
}

static void handle_command(char *line)
{
  char *arg = strchr(line, ' ');
  uint8_t value;
  if (arg != NULL) {
    *arg++ = '\0';
    while (*arg == ' ') ++arg;
  }

  if (equals_ci(line, "GET") != 0U) {
    send_state();
  } else if (equals_ci(line, "SET") != 0U) {
    if ((arg != NULL) && (parse_u8(arg, &value) == 0) &&
        ((value & (uint8_t)~SWITCH_ALL_MASK) == 0U)) {
      SwitchControl_SetMask(value);
      send_state();
    } else send_text("ERR SET 0..63\r\n");
  } else if ((equals_ci(line, "ON") != 0U) ||
             (equals_ci(line, "OFF") != 0U)) {
    uint8_t on = equals_ci(line, "ON");
    if ((arg != NULL) && (parse_u8(arg, &value) == 0) &&
        (SwitchControl_SetPort(value, on) == 0)) send_state();
    else send_text("ERR PORT 1..6\r\n");
  } else if (equals_ci(line, "ALL") != 0U) {
    if ((arg != NULL) && (equals_ci(arg, "ON") != 0U)) {
      SwitchControl_SetMask(SWITCH_ALL_MASK);
      send_state();
    } else if ((arg != NULL) && (equals_ci(arg, "OFF") != 0U)) {
      SwitchControl_SetMask(0U);
      send_state();
    } else send_text("ERR ALL ON|OFF\r\n");
  } else if (equals_ci(line, "HELP") != 0U) {
    send_text("GET | SET mask | ON n | OFF n | ALL ON | ALL OFF | REBOOT | HELP\r\n");
  } else if (equals_ci(line, "REBOOT") != 0U) {
    send_text("OK REBOOT\r\n");
    /* Drop the USB pull-up before reset so the host sees a real disconnect;
     * the bootloader will copy a pending staged image and restart the app. */
    (void)USBD_Stop(&hUsbDeviceFS);
    HAL_Delay(30U);
    NVIC_SystemReset();
  } else if (*line != '\0') {
    send_text("ERR; send HELP\r\n");
  }
}

static void send_update_ack(uint8_t cmd, uint8_t status)
{
  uint8_t ack[3] = {0xACU, cmd, status};
  (void)CDC_Transmit_FS(ack, sizeof(ack));
}

static void handle_binary(uint8_t cmd, const uint8_t *payload, uint16_t length)
{
  uint8_t status = 0x7FU;
  if (cmd == 1U) FW_UpdateBegin(payload, length, &status);
  else if (cmd == 2U) FW_UpdateData(payload, length, &status);
  else if (cmd == 3U) FW_UpdateEnd(&status);
  send_update_ack(cmd, status);
}

static void consume_byte(uint8_t c, char *line, uint8_t *used)
{
  switch (bin_state) {
  case 0U:
    if (c == 0x55U) bin_state = 1U;
    else if ((c == '\r') || (c == '\n')) {
      if (*used != 0U) { line[*used] = '\0'; handle_command(line); *used = 0U; }
    } else if (*used < 63U) line[(*used)++] = (char)c;
    else { *used = 0U; send_text("ERR LINE TOO LONG\r\n"); }
    break;
  case 1U:
    if (c == 0x50U) bin_state = 2U;
    else { bin_state = 0U; consume_byte(0x55U, line, used); consume_byte(c, line, used); }
    break;
  case 2U: bin_cmd = c; bin_state = 3U; break;
  case 3U: bin_len = c; bin_state = 4U; break;
  case 4U:
    bin_len |= (uint16_t)c << 8U;
    if (bin_len > sizeof(bin_payload)) { bin_state = 0U; send_update_ack(bin_cmd, 0x7EU); }
    else { bin_pos = 0U; bin_state = (bin_len == 0U) ? 0U : 5U; if (bin_len == 0U) handle_binary(bin_cmd, bin_payload, 0U); }
    break;
  case 5U:
    bin_payload[bin_pos++] = c;
    if (bin_pos == bin_len) { handle_binary(bin_cmd, bin_payload, bin_len); bin_state = 0U; }
    break;
  default: bin_state = 0U; break;
  }
}

void CDC_CommandTask(void)
{
  static char line[64];
  static uint8_t used;
  while (rx_tail != rx_head) {
    uint8_t c = rx_ring[rx_tail];
    rx_tail = (uint16_t)((rx_tail + 1U) % RX_RING_SIZE);
    consume_byte(c, line, &used);
  }
}
