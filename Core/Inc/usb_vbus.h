/**
  ******************************************************************************
  * @file    usb_vbus.h
  * @brief   USB VBUS presence detection on PA8 (USB_VBUS_DET) with debounce
  ******************************************************************************
  * @attention
  *
  * PA8 is configured as GPIO_Input / No pull by MX_GPIO_Init() in CubeMX.
  * This module only READS the pin; it never reconfigures it. To change the
  * electrical setup (pull-up/pull-down, EXTI), edit the .ioc in CubeMX.
  ******************************************************************************
  */
#ifndef __USB_VBUS_H
#define __USB_VBUS_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ---- Configuration ------------------------------------------------------- */
/* VBUS polarity as seen on PA8:
 *   1 = VBUS present drives PA8 HIGH (resistor divider -> default)
 *   0 = VBUS present drives PA8 LOW  (inverting transistor / FET)
 * If "present" logs look inverted on your board, flip this to 0.            */
#ifndef USB_VBUS_ACTIVE_HIGH
#define USB_VBUS_ACTIVE_HIGH        1
#endif

/* Debounce window in SysTick ticks (1 ms each). Must be > 0 and <= 65535.
 * 20 ms covers typical USB plug/unplug bounce.                              */
#ifndef USB_VBUS_DEBOUNCE_MS
#define USB_VBUS_DEBOUNCE_MS        20U
#endif

/* ---- API ----------------------------------------------------------------- */
void    USB_VBUS_Init(void);        /* call once from main() after DBG_Init() */
void    USB_VBUS_Tick(void);        /* call every 1 ms from SysTick (ISR-safe) */

uint8_t USB_VBUS_IsPresent(void);   /* 1 = VBUS present (stable/debounced) */
uint8_t USB_VBUS_GetRaw(void);      /* raw, inverted-by-polarity level (debug aid) */

#ifdef __cplusplus
}
#endif

#endif /* __USB_VBUS_H */
