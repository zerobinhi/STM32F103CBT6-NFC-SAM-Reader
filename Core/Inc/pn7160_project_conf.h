/**
  ******************************************************************************
  * @file    pn7160_project_conf.h
  * @brief   Project-level feature switches (edit this file only)
  *
  *  DEBUG_BACKEND
  *      2 = Semihosting (ST-Link, BKPT halts CPU on every printf)
  *      3 = RAM buffer only (no debugger output, read g_dbg_log in Memory view)
  *      4 = USART1 115200-8N1 on PA9/PA10 (USB-TTL adapter; blocking TX)
  *
  *  The RAM ring buffer g_dbg_log is written in ALL modes as a safe fallback.
  ******************************************************************************
  */
#ifndef __PN7160_PROJECT_CONF_H
#define __PN7160_PROJECT_CONF_H

#ifdef __cplusplus
extern "C" {
#endif

/* TDA8035 SAM is soldered and permanently enabled; its code is compiled unconditionally. */

/* ---- Debug output backend ----------------------------------------------- */
#define DEBUG_BACKEND_SEMIHOST       2
#define DEBUG_BACKEND_RAMONLY        3
#define DEBUG_BACKEND_UART           4
#define DEBUG_BACKEND                DEBUG_BACKEND_UART  /* USART1 PA9/PA10 @115200 */

/* USART1 TX timeout (ms) for the blocking debug backend. 1000 ms is ample at
 * 115200 baud (~87 us/byte) and still bounds the stall if PA9 is disconnected. */
#ifndef DBG_UART_TX_TIMEOUT_MS
#define DBG_UART_TX_TIMEOUT_MS       1000U
#endif

#ifdef __cplusplus
}
#endif

#endif /* __PN7160_PROJECT_CONF_H */
