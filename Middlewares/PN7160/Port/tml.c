/*
 * tml.c - PN7160 Transport Mapping Layer for STM32F1 HAL (I2C)
 *
 * Ported from NXP SW6705 NXP-NCI2.0 MCUXpresso examples.
 * Only the board/platform dependent part was rewritten; the TML API is
 * kept identical so NxpNci20.c can be used unmodified.
 */
#include <stdint.h>
#include <string.h>
#include <stdbool.h>

#include "pn7160_conf.h"
#include "tml.h"
#include "tool.h"

/* Use prefixed names: CMSIS already defines TML_ERROR/TML_SUCCESS enumerators. */
typedef enum { TML_ERROR = 0, TML_SUCCESS = !TML_ERROR } TmlStatus;

static bool isDwlMode = false;
#define HEADER_SZ  (isDwlMode == true ? 1 : 2)
#define FOOTER_SZ  (isDwlMode == true ? 2 : 0)

/* hi2c1 is generated and initialized by CubeMX (MX_I2C1_Init). */
extern I2C_HandleTypeDef hi2c1;

/* ------------------------------------------------------------------------- */
/* Low level I2C access                                                       */
/* ------------------------------------------------------------------------- */
static TmlStatus INTF_WRITE(uint8_t *pBuff, uint16_t buffLen)
{
    if (HAL_I2C_Master_Transmit(&hi2c1, PN7160_I2C_ADDR, pBuff, buffLen, PN7160_I2C_TIMEOUT_MS) == HAL_OK)
    {
        return TML_SUCCESS;
    }
    return TML_ERROR;
}

static TmlStatus INTF_READ(uint8_t *pBuff, uint16_t buffLen)
{
    if (HAL_I2C_Master_Receive(&hi2c1, PN7160_I2C_ADDR, pBuff, buffLen, PN7160_I2C_TIMEOUT_MS) == HAL_OK)
    {
        return TML_SUCCESS;
    }
    return TML_ERROR;
}

/* ------------------------------------------------------------------------- */
/* Control pins                                                               */
/* PN7160 VEN/IRQ/DWL/WKUP (PB10-PB13) are configured solely by CubeMX in
 * MX_GPIO_Init(): outputs idle-low, IRQ a polled input. No EXTI is needed by
 * the NXP-NCI2.0 stack. tml_Reset() (below) owns the power-on reset timing.   */
/* ------------------------------------------------------------------------- */

/* ------------------------------------------------------------------------- */
/* TML primitives                                                             */
/* ------------------------------------------------------------------------- */
static TmlStatus tml_Init(void)
{
    isDwlMode = false;
    HAL_GPIO_WritePin(PN7160_DWL_GPIO_PORT, PN7160_DWL_GPIO_PIN, GPIO_PIN_RESET);
    return TML_SUCCESS;
}

static TmlStatus tml_DeInit(void)
{
    HAL_GPIO_WritePin(PN7160_RST_GPIO_PORT, PN7160_RST_GPIO_PIN, GPIO_PIN_RESET);
    return TML_SUCCESS;
}

static TmlStatus tml_Reset(void)
{
    HAL_GPIO_WritePin(PN7160_RST_GPIO_PORT, PN7160_RST_GPIO_PIN, GPIO_PIN_RESET);
    Sleep(10);
    HAL_GPIO_WritePin(PN7160_RST_GPIO_PORT, PN7160_RST_GPIO_PIN, GPIO_PIN_SET);
    Sleep(10);
    return TML_SUCCESS;
}

static TmlStatus tml_Tx(uint8_t *pBuff, uint16_t buffLen)
{
    if (INTF_WRITE(pBuff, buffLen) != TML_SUCCESS)
    {
        Sleep(10);
        if (INTF_WRITE(pBuff, buffLen) != TML_SUCCESS)
        {
            return TML_ERROR;
        }
    }
    return TML_SUCCESS;
}

static TmlStatus tml_Rx(uint8_t *pBuff, uint16_t buffLen, uint16_t *pBytesRead)
{
    if (INTF_READ(pBuff, HEADER_SZ + 1) != TML_SUCCESS)
    {
        return TML_ERROR;
    }

    if ((pBuff[HEADER_SZ] + HEADER_SZ + 1) <= buffLen)
    {
        if (pBuff[HEADER_SZ] > 0)
        {
            if (INTF_READ(&pBuff[HEADER_SZ + 1], pBuff[HEADER_SZ] + FOOTER_SZ) != TML_SUCCESS)
            {
                return TML_ERROR;
            }
            *pBytesRead = pBuff[HEADER_SZ] + HEADER_SZ + 1;
        }
        else
        {
            *pBytesRead = HEADER_SZ + 1;
        }
    }
    else
    {
        return TML_ERROR;
    }

    return TML_SUCCESS;
}

static TmlStatus tml_WaitForRx(uint32_t timeout)
{
    if (timeout == 0)
    {
        while (HAL_GPIO_ReadPin(PN7160_IRQ_GPIO_PORT, PN7160_IRQ_GPIO_PIN) == GPIO_PIN_RESET)
            ;
    }
    else
    {
        int16_t to = (int16_t)timeout;
        while (HAL_GPIO_ReadPin(PN7160_IRQ_GPIO_PORT, PN7160_IRQ_GPIO_PIN) == GPIO_PIN_RESET)
        {
            Sleep(10);
            to -= 10;
            if (to <= 0) return TML_ERROR;
        }
    }
    return TML_SUCCESS;
}

/* ------------------------------------------------------------------------- */
/* Public TML API (declared in tml.h)                                         */
/* ------------------------------------------------------------------------- */
void tml_Connect(void)
{
    tml_Init();
    tml_Reset();
}

void tml_Disconnect(void)
{
    tml_DeInit();
}

void tml_EnterDwlMode(void)
{
    isDwlMode = true;
    HAL_GPIO_WritePin(PN7160_DWL_GPIO_PORT, PN7160_DWL_GPIO_PIN, GPIO_PIN_SET);
    tml_Reset();
}

void tml_LeaveDwlMode(void)
{
    isDwlMode = false;
    HAL_GPIO_WritePin(PN7160_DWL_GPIO_PORT, PN7160_DWL_GPIO_PIN, GPIO_PIN_RESET);
    tml_Reset();
}

void tml_Send(uint8_t *pBuffer, uint16_t BufferLen, uint16_t *pBytesSent)
{
    if (tml_Tx(pBuffer, BufferLen) == TML_ERROR)
    {
        *pBytesSent = 0;
    }
    else
    {
        *pBytesSent = BufferLen;
    }
}

void tml_Receive(uint8_t *pBuffer, uint16_t BufferLen, uint16_t *pBytes, uint16_t timeout)
{
    if (tml_WaitForRx(timeout) == TML_ERROR)
    {
        *pBytes = 0;
    }
    else
    {
        tml_Rx(pBuffer, BufferLen, pBytes);
    }
}
