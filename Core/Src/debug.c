/**
  ******************************************************************************
  * @file    debug.c
  * @brief   printf backend: USART1 UART (default), Semihosting / RAM optional
  *
  * Selected by DEBUG_BACKEND in pn7160_project_conf.h:
  *   2 Semihosting: BKPT 0xAB per printf -> halts the CPU. ST-Link only.
  *   3 RAM only   : no console output; read g_dbg_log in the debugger Memory view.
  *   4 UART       : USART1 115200-8N1 on PA9/PA10 -> USB-TTL adapter.
  *                  Blocking TX from printf context only (never from ISR).
  *
  * In every mode each byte is ALSO stored in g_dbg_log (RAM ring buffer), so the
  * firmware runs safely with no debugger attached.
  ******************************************************************************
  */
#include "debug.h"
#include "pn7160_project_conf.h"
#include <stdio.h>
#include <stdint.h>
#include <string.h>

#if (DEBUG_BACKEND == DEBUG_BACKEND_UART)
#include "usart.h"    /* huart1, configured by MX_USART1_UART_Init() in main.c */
#endif

#if (DBG_USB_MIRROR)
#include "usbd_cdc_if.h"   /* CDC_Transmit_FS() from the CubeMX USB_DEVICE stack */
#include "usbd_core.h"    /* hUsbDeviceFS / USBD_HandleTypeDef */
#include "usbd_def.h"     /* USBD_STATE_CONFIGURED */
extern USBD_HandleTypeDef hUsbDeviceFS;
#endif

/* ---- RAM ring buffer (always active) ------------------------------------ */
char             g_dbg_log[DBG_LOG_SIZE];
volatile uint32_t g_dbg_log_head    = 0;
volatile uint32_t g_dbg_log_wrapped = 0;

static void dbg_log_put(const char *ptr, int len)
{
  for (int i = 0; i < len; i++)
  {
    g_dbg_log[g_dbg_log_head++] = ptr[i];
    if (g_dbg_log_head >= DBG_LOG_SIZE)
    {
      g_dbg_log_head = 0;
      g_dbg_log_wrapped = 1;
    }
  }
}

void DBG_Init(void)
{
  /* No backend-specific init needed: UART is initialized in main.c by
   * MX_USART1_UART_Init(), RAM ring needs none. Kept for API symmetry. */
}

/* ---- USART1 debug backend ------------------------------------------------
 * huart1 is initialized by MX_USART1_UART_Init() in main.c BEFORE DBG_Init().
 * TX is blocking (USART1 IRQ is NOT enabled in CubeMX, so IT/DMA mode would
 * never complete). Only called from printf/_write context (main loop), never
 * from an ISR -- DBG_PutsISRSafe() deliberately skips UART.
 */
#if (DEBUG_BACKEND == DEBUG_BACKEND_UART)
static void dbg_uart_write(const char *ptr, int len)
{
  if (len <= 0)
  {
    return;
  }
  (void)HAL_UART_Transmit(&huart1, (uint8_t *)ptr, (uint16_t)len,
                          DBG_UART_TX_TIMEOUT_MS);
}
#endif

/* ---- USB CDC log mirror --------------------------------------------------
 * printf() bytes are queued into a small TX ring here (never blocks). The
 * ST USB_DEVICE stack is single-buffered (CDC_Transmit_FS returns USBD_BUSY
 * while an IN transfer is pending), so a SysTick-driven pump drains the ring
 * into the CDC endpoint whenever it becomes idle. This keeps multi-line logs
 * intact without polling in main() (nfc_example() never returns) and without
 * busy-waiting inside printf().
 */
#if (DBG_USB_MIRROR)
/* The ring uses (size-1) masking for wrap-around; guard against a non-power-of-2
 * size being configured later, which would silently corrupt the TX queue. */
_Static_assert((DBG_USB_TX_SIZE & (DBG_USB_TX_SIZE - 1U)) == 0U,
               "DBG_USB_TX_SIZE must be a power of two");
static uint8_t  s_usb_tx_ring[DBG_USB_TX_SIZE];
static volatile uint16_t s_usb_tx_head = 0;   /* write index (producer: _write)   */
static volatile uint16_t s_usb_tx_tail = 0;   /* read index  (consumer: pump)     */

/* Enqueue bytes; called from printf context. Non-blocking: drops on overflow. */
static void dbg_usb_enqueue(const uint8_t *buf, uint32_t len)
{
  for (uint32_t i = 0; i < len; i++)
  {
    uint16_t next = (uint16_t)((s_usb_tx_head + 1U) & (DBG_USB_TX_SIZE - 1U));
    if (next == s_usb_tx_tail)
    {
      break;   /* ring full: drop the rest of this chunk */
    }
    s_usb_tx_ring[s_usb_tx_head] = buf[i];
    s_usb_tx_head = next;
  }
}

/* Drain up to one CDC packet per call. Called from SysTick @1 kHz. */
void DBG_USB_Pump(void)
{
  if (s_usb_tx_head == s_usb_tx_tail)
  {
    return;   /* nothing queued */
  }

  /* The ST stack allocates pClassData only at SET_CONFIGURATION. Calling
   * CDC_Transmit_FS() before that dereferences a NULL hcdc -> HardFault, and
   * before the host opens the port the IN endpoint is not ready either.
   * Keep the bytes queued and retry on the next tick once configured. */
  if (hUsbDeviceFS.dev_state != USBD_STATE_CONFIGURED)
  {
    return;
  }
  if (hUsbDeviceFS.pClassData == NULL)
  {
    return;
  }

  /* Only hand a buffer to the CDC stack when the previous IN transfer is done.
   * CDC_Transmit_FS() itself checks TxState and returns USBD_BUSY otherwise. */
  static uint8_t pkt[64];
  uint16_t n = 0;
  while ((n < sizeof(pkt)) && (s_usb_tx_tail != s_usb_tx_head))
  {
    pkt[n++] = s_usb_tx_ring[s_usb_tx_tail];
    s_usb_tx_tail = (uint16_t)((s_usb_tx_tail + 1U) & (DBG_USB_TX_SIZE - 1U));
  }

  /* If the endpoint is busy, we already consumed the bytes -> put them back by
   * rewinding tail. Safe because pump runs only in SysTick (single consumer). */
  if (CDC_Transmit_FS(pkt, n) != USBD_OK)
  {
    s_usb_tx_tail = (uint16_t)((s_usb_tx_tail - n) & (DBG_USB_TX_SIZE - 1U));
  }
}

#else
void DBG_USB_Pump(void) { }
#endif /* DBG_USB_MIRROR */

/* ---- ISR-safe raw log write ----------------------------------------------
 * Writes a fixed string to all active backends WITHOUT printf/newlib, so it is
 * safe to call from SysTick or any interrupt. Used by usb_vbus.c for VBUS edge
 * events. No formatting - pass a pre-built literal string.
 */
void DBG_PutsISRSafe(const char *s)
{
  if (s == 0)
  {
    return;
  }
  int len = (int)strlen(s);

  dbg_log_put(s, len);                 /* RAM ring: always, never blocks */
#if (DBG_USB_MIRROR)
  dbg_usb_enqueue((const uint8_t *)s, (uint32_t)len);
#endif
  /* Semihosting (BKPT halts CPU) and UART (blocking HAL_UART_Transmit) are
   * intentionally skipped in ISR context. The RAM ring + USB CDC still carry
   * the message, so no event is lost when those backends are selected. */
}

/* ---- Semihosting helpers (backend 2 only) ------------------------------- */
#if (DEBUG_BACKEND == DEBUG_BACKEND_SEMIHOST)
#define DBG_DHCSR           (*(volatile uint32_t *)0xE000EDF0UL)
#define DBG_DHCSR_C_DEBUGEN (1UL << 0)
#define SH_SYS_WRITE        0x05UL

static inline int sh_call(unsigned long operation, const void *param)
{
  register unsigned long r0 __asm("r0") = operation;
  register const void *  r1 __asm("r1") = param;
  register long          ret;
  __asm volatile ("bkpt 0xAB" : "=r" (ret) : "r" (r0), "r" (r1) : "memory");
  return (int)ret;
}
#endif

/* ---- newlib syscall: printf -> _write ----------------------------------- */
#ifdef __GNUC__
int _write(int fd, char *ptr, int len)
{
  /* 1) always keep a copy in RAM */
  dbg_log_put(ptr, len);

  /* 2b) queue for the USB CDC virtual COM port (non-blocking, ring buffered;
   *     actually sent by DBG_USB_Pump() from SysTick). */
#if (DBG_USB_MIRROR)
  dbg_usb_enqueue((const uint8_t *)ptr, (uint32_t)len);
#endif

  /* 2) mirror to the selected console backend */
#if (DEBUG_BACKEND == DEBUG_BACKEND_SEMIHOST)
  if ((fd == 1 || fd == 2) && (DBG_DHCSR & DBG_DHCSR_C_DEBUGEN))
  {
    uint32_t param[3];
    param[0] = (uint32_t)fd;
    param[1] = (uint32_t)(uintptr_t)ptr;
    param[2] = (uint32_t)len;
    (void)sh_call(SH_SYS_WRITE, param);
  }
#elif (DEBUG_BACKEND == DEBUG_BACKEND_UART)
  if (fd == 1 || fd == 2)
  {
    /* HAL_UART_Transmit takes uint16_t size; chunk in case a single printf
     * emits more than 65535 bytes (rare, but keeps the API contract safe). */
    int offset = 0;
    while (offset < len)
    {
      int chunk = len - offset;
      if (chunk > 0xFFFF)
      {
        chunk = 0xFFFF;
      }
      dbg_uart_write(ptr + offset, chunk);
      offset += chunk;
    }
  }
#endif
  return len;
}
#else
int fputc(int ch, FILE *f)
{
  (void)f;
  char c = (char)ch;
  dbg_log_put(&c, 1);
#if (DBG_USB_MIRROR)
  dbg_usb_enqueue((const uint8_t *)&c, 1);
#endif
#if (DEBUG_BACKEND == DEBUG_BACKEND_UART)
  dbg_uart_write(&c, 1);
#endif
  return ch;
}
#endif
