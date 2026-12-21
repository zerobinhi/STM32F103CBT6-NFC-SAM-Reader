/**
  ******************************************************************************
  * @file    debug.h
  * @brief   Debug output: USART1 / Semihosting / RAM (selectable)
  *
  * The RAM ring buffer is ALWAYS written, independent of the selected backend,
  * so firmware never hard-faults when no debugger is attached.
  * The USB CDC mirror (DBG_USB_MIRROR) is also independent of the backend.
  *
  * Memory-view fallback symbols:
  *   g_dbg_log       DBG_LOG_SIZE bytes of ASCII log
  *   g_dbg_log_head  next write offset
  *   g_dbg_log_wrapped  1 = buffer has wrapped at least once
  ******************************************************************************
  */
#ifndef __DEBUG_H
#define __DEBUG_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define DBG_LOG_SIZE  2048U

/* Mirror printf to the CubeMX USB CDC virtual COM port.
 * Set to 0 to disable (logs stay in the selected backend + RAM only). */
#define DBG_USB_MIRROR  1U

/* TX ring buffer size for USB CDC logging. Must be a power of two. */
#define DBG_USB_TX_SIZE 1024U

extern char             g_dbg_log[DBG_LOG_SIZE];
extern volatile uint32_t g_dbg_log_head;
extern volatile uint32_t g_dbg_log_wrapped;

void DBG_Init(void);

/* Non-blocking pump: call once per SysTick (1 kHz). It drains the USB TX
 * ring buffer into the ST CDC stack whenever the endpoint is idle. */
void DBG_USB_Pump(void);

/* ISR-safe raw log write: no printf/newlib, safe from SysTick/interrupts.
 * Writes a pre-built literal string to RAM ring + USB CDC (UART is skipped
 * in ISR context because its TX is blocking). */
void DBG_PutsISRSafe(const char *s);

#ifdef __cplusplus
}
#endif

#endif /* __DEBUG_H */
