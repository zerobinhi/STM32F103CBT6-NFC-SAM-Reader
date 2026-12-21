/**
  ******************************************************************************
  * @file    usb_vbus.c
  * @brief   USB VBUS presence detection on PA8, polled from SysTick @1 kHz
  *
  * Design notes:
  *   - Polling lives in SysTick because the NFC discovery loop nfc_example()
  *     never returns to main(), so there is no super-loop to poll from.
  *   - The ISR path only touches static variables and calls DBG_PutsISRSafe()
  *     (raw ring-buffer write, no printf/newlib) on edges -> no reentrancy risk
  *     with printf() calls from other contexts.
  *   - USB device startup is intentionally NOT gated by VBUS: on this board
  *     the PA12 1k5 pull-up is hard-wired to 3V3, so firmware cannot perform a
  *     real soft-disconnect. Use USB_VBUS_IsPresent() in the application if
  *     the state is needed.
  ******************************************************************************
  */
#include "usb_vbus.h"
#include "main.h"     /* USB_VBUS_DET_Pin / USB_VBUS_DET_GPIO_Port */
#include "debug.h"    /* DBG_PutsISRSafe() */

/* Debounce state. Single writer = SysTick; readers use volatile. */
static volatile uint8_t  s_vbus_present = 0;   /* stable, debounced state */
static volatile uint8_t  s_raw_seen     = 0;   /* last sampled raw level */
static          uint16_t s_debounce_cnt = 0;   /* consecutive samples toward a change */

/* Read PA8 and apply polarity. Returns 1 when VBUS is present. */
static uint8_t USB_VBUS_ReadRaw(void)
{
#if (USB_VBUS_ACTIVE_HIGH)
  return (HAL_GPIO_ReadPin(USB_VBUS_DET_GPIO_Port, USB_VBUS_DET_Pin) == GPIO_PIN_SET) ? 1U : 0U;
#else
  return (HAL_GPIO_ReadPin(USB_VBUS_DET_GPIO_Port, USB_VBUS_DET_Pin) == GPIO_PIN_RESET) ? 1U : 0U;
#endif
}

void USB_VBUS_Init(void)
{
  s_raw_seen     = USB_VBUS_ReadRaw();
  s_vbus_present = s_raw_seen;
  s_debounce_cnt = 0;

  /* Called from normal main() context; DBG_PutsISRSafe() is safe everywhere. */
  if (s_vbus_present)
  {
    DBG_PutsISRSafe("[USB] VBUS detect init: present (PA8)\r\n");
  }
  else
  {
    DBG_PutsISRSafe("[USB] VBUS detect init: absent (PA8)\r\n");
  }
}

void USB_VBUS_Tick(void)
{
  uint8_t raw = USB_VBUS_ReadRaw();   /* 1 = present (polarity applied) */

  if (raw == s_vbus_present)
  {
    /* Sample agrees with stable state -> cancel any pending transition. */
    s_raw_seen     = raw;
    s_debounce_cnt = 0;
    return;
  }

  /* Sample disagrees -> integrate only while consecutive samples agree. */
  if (raw == s_raw_seen)
  {
    if (s_debounce_cnt < USB_VBUS_DEBOUNCE_MS)
    {
      s_debounce_cnt++;
    }
  }
  else
  {
    /* Pin bounced mid-window: restart integration on the new level. */
    s_raw_seen     = raw;
    s_debounce_cnt = 0;
  }

  if (s_debounce_cnt >= USB_VBUS_DEBOUNCE_MS)
  {
    s_vbus_present = raw;
    s_debounce_cnt = 0;

    if (raw)
    {
      DBG_PutsISRSafe("[USB] VBUS inserted (cable connected)\r\n");
    }
    else
    {
      DBG_PutsISRSafe("[USB] VBUS removed (cable disconnected)\r\n");
    }
  }
}

uint8_t USB_VBUS_IsPresent(void)
{
  return s_vbus_present;
}

uint8_t USB_VBUS_GetRaw(void)
{
  return USB_VBUS_ReadRaw();
}
