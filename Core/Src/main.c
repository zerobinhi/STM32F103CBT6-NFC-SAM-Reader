/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    main.c
  * @brief   STM32F103CBT6 NFC (+ optional TDA8035 SAM) reader
  *
  * Hardware (Netlist_Schematic1_2026-12-09.tel):
  *   - PN7160 NFC frontend: I2C1 PB6/PB7, VEN=PB10, IRQ=PB11, DWL=PB12, WKUP=PB13
  *   - TDA8035 SAM: USART2 PA2=IO / PA4=CK + control pins (soldered, always enabled)
  *   - Debug: USART1 115200-8N1 on PA9/PA10 (USB-TTL adapter)
  *
  * Feature switches: Core/Inc/pn7160_project_conf.h
  *   TDA8035 SAM      -> always enabled (chip soldered): init + ATR + PTS + SELECT + READ ICCID
  *   DEBUG_BACKEND   = UART / Semihosting / RAM-only
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "i2c.h"
#include "usart.h"
#include "usb_device.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdio.h>
#include <string.h>
#include "pn7160_project_conf.h"
#include "platform_config.h"
#include "smartcard.h"
#include "pn7160_conf.h"
#include "debug.h"
#include "usb_vbus.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */
/* hi2c1 / huart1 / hsc2 are defined in i2c.c / usart.c (CubeMX generated).
 * Do NOT redefine them here: that caused a duplicate-symbol link error. */
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */
extern void nfc_example(void);
static void SAM_ReadICCID(void);
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_I2C1_Init();
  MX_USART1_UART_Init();
  MX_USART2_SMARTCARD_Init();
  MX_USB_DEVICE_Init();
  /* USER CODE BEGIN 2 */

  DBG_Init();
  USB_VBUS_Init();
  printf("\r\n=== STM32F103 NFC / SAM Reader ===\r\n");
#if (DEBUG_BACKEND == DEBUG_BACKEND_UART)
  printf("[INFO] Debug backend: USART1 UART (PA9/PA10 @115200)\r\n");
#elif (DEBUG_BACKEND == DEBUG_BACKEND_SEMIHOST)
  printf("[INFO] Debug backend: Semihosting\r\n");
#else
  printf("[INFO] Debug backend: RAM buffer only\r\n");
#endif

  /* PN7160 control pins (VEN/IRQ/DWL/WKUP) are configured by CubeMX in
   * MX_GPIO_Init(); IRQ is polled by the NXP NCI2.0 stack (no EXTI). */
  printf("[NFC] PN7160 pins and I2C initialized\r\n");

  /* SAM side: ST official SMARTCARD_T0 driver over TDA8035. */
  SC_IOConfig();
  printf("[SAM] TDA8035 initialized\r\n");
  SAM_ReadICCID();

  /* NXP NCI2.0 card discovery loop (never returns in RW scenario). */
  printf("[NFC] entering card discovery loop\r\n");
  nfc_example();
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};
  RCC_PeriphCLKInitTypeDef PeriphClkInit = {0};

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.HSEPredivValue = RCC_HSE_PREDIV_DIV1;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLMUL = RCC_PLL_MUL9;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
  PeriphClkInit.PeriphClockSelection = RCC_PERIPHCLK_USB;
  PeriphClkInit.UsbClockSelection = RCC_USBCLKSOURCE_PLL_DIV1_5;
  if (HAL_RCCEx_PeriphCLKConfig(&PeriphClkInit) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */
/**
  * @brief  设置 TDA8035 卡电压档 (platform_config.h 引脚宏)
  *         datasheet Table 3:
  *           EN_1.8VN=LOW, EN_5V/3VN=LOW  -> VCC=1.8V
  *           EN_1.8VN=HIGH, EN_5V/3VN=LOW -> VCC=3V
  *         注: 1.8V 档待机时(CMDVCCN=HIGH)会进 Deep Shutdown(省电),
  *             激活时 CMDVCCN 拉低即自动退出, 不影响读卡。
  */
/**
  * @brief  执行一条 APDU 并打印 SW / 返回数据 (PSAM 探测用)
  */
static uint16_t SAM_APDU(const char *tag, uint8_t cla, uint8_t ins,
                         uint8_t p1, uint8_t p2, uint8_t lc, uint8_t *data,
                         uint8_t le, SC_State *st)
{
  SC_ADPU_Commands adpu;
  SC_ADPU_Response rsp;
  uint16_t sw;
  uint8_t i;

  memset(&adpu, 0, sizeof(adpu));
  memset(&rsp, 0, sizeof(rsp));
  adpu.Header.CLA = cla;
  adpu.Header.INS = ins;
  adpu.Header.P1  = p1;
  adpu.Header.P2  = p2;
  adpu.Body.LC    = lc;
  adpu.Body.LE    = le;
  if ((lc != 0U) && (data != NULL)) memcpy(adpu.Body.Data, data, lc);

  SC_Handler(st, &adpu, &rsp);
  sw = ((uint16_t)rsp.SW1 << 8) | rsp.SW2;

  printf("[PSAM] %-12s SW=%04X", tag, sw);
  if ((le != 0U) && (((sw & 0xFF00U) == 0x9000U) || ((sw & 0xFF00U) == 0x9F00U)))
  {
    printf(" DATA=");
    for (i = 0; i < le; i++) printf("%02X ", rsp.Data[i]);
  }
  printf("\r\n");
  return sw;
}

/**
  * @brief Activate the SAM, read ATR, then probe PSAM APDU commands.
  *
  * 实测结论(2026-12-17): 所用卡为「PSAM 测试白卡」——未个人化的空白卡,
  *   卡内无文件系统/应用/密钥, 只有芯片电气层会应答 ATR。
  *   ATR 稳定成功 + T=0 收到真实 6D00 证明读卡器硬件与固件完全正常;
  *   所有标准 APDU 一律 6D00(INS not supported)是空白卡的预期行为,
  *   不是电压/时钟/PTS/CLA/命令集的问题。
  *
  * 本探测保留全部候选命令, 便于日后换上真正个人化的 PSAM/SIM 卡时
  * 直接验证读卡器; 收到 9000/9Fxx 即表示卡内已有应用。
  *
  * 保留已验证的关键时序: 双电压上电(1.8V→3V) + PTS + 400ms 重同步。
  */
static void SAM_ReadICCID(void)
{
  SC_State st;
  SC_ADPU_Commands adpu;
  SC_ADPU_Response rsp;
  uint32_t guard;
  uint8_t volt;
  uint8_t atr_ok = 0;

  /* 先 1.8V 再 3V —— 原样复刻实测成功的双电压序列 */
  for (volt = 0; volt < 2; volt++)
  {
    st = SC_POWER_ON;
    guard = 0;
    memset(&adpu, 0, sizeof(adpu));
    memset(&rsp, 0, sizeof(rsp));

    SC_VoltageConfig(volt ? SC_VOLTAGE_3V : SC_VOLTAGE_1V8);   /* volt0=1.8V, volt1=3V */
    printf("[SAM] power on (%s)...\r\n", volt ? "3V" : "1.8V");
    HAL_Delay(20);

    SC_Reset(GPIO_PIN_RESET);     /* CMDVCCN 下降沿时 RST 保持低 */
    SC_PowerCmd(ENABLE);
    HAL_Delay(100);

    adpu.Header.CLA = 0x00;
    adpu.Header.INS = SC_GET_A2R;
    while ((st != SC_ACTIVE_ON_T0) && (guard++ < 100000))
    {
      SC_Handler(&st, &adpu, &rsp);
    }

    if (st == SC_ACTIVE_ON_T0)
    {
      atr_ok = 1;
      break;
    }

    printf("[SAM] ATR timeout on %s\r\n", volt ? "3V" : "1.8V");
    SC_PowerCmd(DISABLE);         /* 去激活, 下一轮重新上电 */
    HAL_Delay(20);
  }

  if (!atr_ok)
  {
    printf("[SAM] ATR timeout / no card (both volts failed)\r\n");
    SC_PowerCmd(DISABLE);
    return;
  }

  printf("[SAM] ATR TS=%02X T0=%02X H=", SC_A2R.TS, SC_A2R.T0);
  for (uint8_t i = 0; i < SC_A2R.Hlength; i++) printf("%02X ", SC_A2R.H[i]);
  printf("\r\n");

  /* PTS(PPS 交换) + 400ms 时钟重同步 —— 实测必须保留, 否则 APDU 全 0000 */
  SC_PTSConfig();
  HAL_Delay(400);

  printf("[PSAM] === APDU probe (single activation) ===\r\n");

  {
    uint8_t mf[2]   = {0x3F, 0x00};
    uint8_t icc[2]  = {0x2F, 0xE2};
    uint8_t f2f01[2]= {0x2F, 0x01};
    uint16_t s;

    /* 1) SELECT MF — ISO7816-4 (CLA=00)  ← 关键: 之前只试过 A0 */
    s = SAM_APDU("SEL_MF_00", 0x00, SC_SELECT_FILE, 0x00, 0x00, 2, mf, 0, &st);
    if ((s & 0xFF00U) == 0x9F00U)
      SAM_APDU("GETRSP_MF", 0x00, SC_GET_RESPONCE, 0x00, 0x00, 0, NULL, (uint8_t)(s & 0xFFU), &st);

    /* 2) SELECT MF — GSM11 (CLA=A0) 对照, 验证 CLA 理论 */
    SAM_APDU("SEL_MF_A0", SC_CLA_GSM11, SC_SELECT_FILE, 0x00, 0x00, 2, mf, 0, &st);

    /* 3) GET CHALLENGE — 验证卡是否响应任何 ISO7816-4 基本命令 */
    SAM_APDU("GET_CHAL", 0x00, SC_GET_CHALLENGE, 0x00, 0x00, 0, NULL, 4, &st);

    /* 4) SELECT EF 2F01 — PSAM 常见序列号文件 */
    s = SAM_APDU("SEL_2F01", 0x00, SC_SELECT_FILE, 0x00, 0x00, 2, f2f01, 0, &st);
    if ((s & 0xFF00U) == 0x9F00U)
      SAM_APDU("GETRSP_2F01", 0x00, SC_GET_RESPONCE, 0x00, 0x00, 0, NULL, (uint8_t)(s & 0xFFU), &st);

    /* 5) SELECT EF-ICCID 2FE2 (CLA=00) */
    s = SAM_APDU("SEL_ICCID", 0x00, SC_SELECT_FILE, 0x00, 0x00, 2, icc, 0, &st);
    if ((s & 0xFF00U) == 0x9F00U)
      SAM_APDU("GETRSP_ICC", 0x00, SC_GET_RESPONCE, 0x00, 0x00, 0, NULL, (uint8_t)(s & 0xFFU), &st);

    /* 6) READ BINARY — 当前选中文件偏移 0 */
    SAM_APDU("READ_BIN0", 0x00, SC_READ_BINARY, 0x00, 0x00, 0, NULL, 10, &st);

    /* 7) READ BINARY — SFI 方式读 0015 (部分 PSAM 卡序列号在此), P1=0x95 */
    SAM_APDU("READ_SFI", 0x00, SC_READ_BINARY, 0x95, 0x00, 0, NULL, 10, &st);

    /* 8) GET DATA — CLA=00, INS=CA, P1P2=0000 (部分卡返回卡序列号) */
    SAM_APDU("GET_DATA", 0x00, 0xCA, 0x00, 0x00, 0, NULL, 10, &st);

    printf("[PSAM] === probe done ===\r\n");
    printf("[PSAM] If all SW=6D00/0000: card is a blank/unpersonalized "
           "PSAM test card (no filesystem/app). Reader hardware is OK.\r\n");
  }

  SC_PowerCmd(DISABLE);
}
/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
