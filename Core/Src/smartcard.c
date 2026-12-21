/**
  ******************************************************************************
  * @file    smartcard.c
  * @brief   T=0 协议层 + TDA8035 物理层驱动
  *          移植自 ST 官方 SMARTCARD_T0 例程,适配:
  *            - TDA8035HVQFN-32 独立接口芯片(取代评估板直连)
  *            - USART2 (PA2=I/O半双工, PA4=CK→56pF→TDA8035 XTAL1)
  *            - CLKDIV1=PA0, CLKDIV2=PA1 (网表2026-12-09, MCU可分频)
  *
 * 时序约定(与 ST 官方 SMARTCARD_T0 例程一致):
 *   SC_Reset(GPIO_PIN_SET)    = RSTIN拉高 -> 释放复位, 卡应答 ATR
 *   SC_Reset(GPIO_PIN_RESET)  = RSTIN拉低 -> 卡保持复位
 *     依据: 官方例程 SC_Init() 末尾 Set RSTIN HIGH 后即进入 ATR 接收,
 *     且整个激活期再未拉低过, 故"高=释放"才与代码行为自洽。
 *     (本文件原注释写作"SET=复位有效"方向相反, 已更正)
 *   SC_PowerCmd(ENABLE)       = CMDVCCN拉低,启动激活序列
 *   SC_PowerCmd(DISABLE)      = CMDVCCN拉高,去激活
  ******************************************************************************
  */

/* Includes ------------------------------------------------------------------*/
#include "smartcard.h"
#include "usart.h"   /* MX_USART2_SMARTCARD_Init() 声明 */

/* Private variables ---------------------------------------------------------*/
SC_ATR SC_A2R;
uint8_t SC_ATR_Table[40] = {0};
static __IO uint8_t SCData = 0;
static uint32_t F_Table[16] = {372, 372, 558, 744, 1116, 1488, 1860, 0,
                               0, 512, 768, 1024, 1536, 2048, 0, 0};
static uint32_t D_Table[16] = {0, 1, 2, 4, 8, 16, 32, 0, 12, 20, 0, 0, 0, 0, 0, 0};
/* SCHandle 是 hsc2 的别名, 定义在 smartcard.h。
 * 引脚(PA2开漏/PA4推挽)、时钟、NVIC、初始波特率均由 CubeMX 的
 * MX_USART2_SMARTCARD_Init() + HAL_SMARTCARD_MspInit() 配置, 本文件不再重复初始化 GPIO。 */

/* Private function prototypes -----------------------------------------------*/
static void SC_Init(void);
static void SC_DeInit(void);
static uint8_t SC_Detect(void);
static void SC_AnswerReq(SC_State *SCState, uint8_t *card, uint8_t length);
static uint8_t SC_decode_Answer2reset(uint8_t *card);
static void SC_SendData(SC_ADPU_Commands *SC_ADPU, SC_ADPU_Response *SC_ResponseStatus);
static uint8_t SC_WaitReady(uint32_t timeout_ms);

/**
  * @brief  等待 SMARTCARD 接收状态回到 READY（带超时保护）
  * @retval 1 = READY, 0 = 超时（已 AbortReceive 恢复状态机）
  *
  * ST 原例程这里是 while(GetState!=READY){} 无超时死等；SAM 真正在线后，
  * 一旦卡无响应就会永久卡死。这里改为有界等待，超时后主动 AbortReceive
  * 把 RxState 复位为 READY，避免后续 Receive_IT 全部返回 HAL_BUSY。
  */
static uint8_t SC_WaitReady(uint32_t timeout_ms)
{
  uint32_t t0 = HAL_GetTick();
  while (HAL_SMARTCARD_GetState(&SCHandle) != HAL_SMARTCARD_STATE_READY)
  {
    if ((HAL_GetTick() - t0) >= timeout_ms)
    {
      (void)HAL_SMARTCARD_AbortReceive(&SCHandle);
      return 0;
    }
  }
  return 1;
}

/**
  * @brief  状态机: T=0 传输层
  */
void SC_Handler(SC_State *SCState, SC_ADPU_Commands *SC_ADPU, SC_ADPU_Response *SC_Response)
{
  uint32_t i = 0;
  switch(*SCState)
  {
  case SC_POWER_ON:
    if (SC_ADPU->Header.INS == SC_GET_A2R)
    {
      SC_Init();

      for (i = 0; i < 40; i++) { SC_ATR_Table[i] = 0; }
      SC_A2R.TS = 0;
      SC_A2R.T0 = 0;
      for (i = 0; i < SETUP_LENGTH; i++) { SC_A2R.T[i] = 0; }
      for (i = 0; i < HIST_LENGTH; i++) { SC_A2R.H[i] = 0; }
      SC_A2R.Tlength = 0;
      SC_A2R.Hlength = 0;

      *SCState = SC_RESET_LOW;
    }
    break;

  case SC_RESET_LOW:
    if(SC_ADPU->Header.INS == SC_GET_A2R)
    {
      if (SC_Detect())
      {
        while(((*SCState) != SC_POWER_OFF) && ((*SCState) != SC_ACTIVE))
        {
          SC_AnswerReq(SCState, (uint8_t *)&SC_ATR_Table, 40);
        }
      }
      else
      {
        (*SCState) = SC_POWER_OFF;
      }
    }
    break;

  case SC_ACTIVE:
    if (SC_ADPU->Header.INS == SC_GET_A2R)
    {
      if(SC_decode_Answer2reset(&SC_ATR_Table[0]) == T0_PROTOCOL)
      {
        (*SCState) = SC_ACTIVE_ON_T0;
      }
      else
      {
        (*SCState) = SC_POWER_OFF;
      }
    }
    break;

  case SC_ACTIVE_ON_T0:
    SC_SendData(SC_ADPU, SC_Response);
    break;

  case SC_POWER_OFF:
    SC_DeInit();
    break;

  default: (*SCState) = SC_POWER_OFF;
  }
}

/**
  * @brief  TDA8035 CMDVCCN 控制(低有效)
  */
void SC_PowerCmd(FunctionalState NewState)
{
  if(NewState != DISABLE)
  {
    /* 启动激活序列: CMDVCCN 拉低 */
    HAL_GPIO_WritePin(SC_CMDVCC_GPIO_PORT, SC_CMDVCC_PIN, GPIO_PIN_RESET);
  }
  else
  {
    /* 去激活: CMDVCCN 拉高 */
    HAL_GPIO_WritePin(SC_CMDVCC_GPIO_PORT, SC_CMDVCC_PIN, GPIO_PIN_SET);
  }
}

/**
  * @brief  TDA8035 RSTIN 控制(SET=拉高=释放复位/卡应答ATR, RESET=拉低=保持复位)
  *         方向依据见文件头"时序约定": 官方例程 Set RSTIN HIGH 后即收 ATR,
  *         且实测 ATR 成功路径正是 SC_Init 内 SET(拉高) -> SC_RESET_LOW 收 ATR。
  */
void SC_Reset(GPIO_PinState ResetState)
{
  HAL_GPIO_WritePin(SC_RESET_GPIO_PORT, SC_RESET_PIN, ResetState);
}

void SC_ParityErrorHandler(void)
{
  HAL_SMARTCARD_Transmit(&SCHandle, (uint8_t *)&SCData, 1, SC_TRANSMIT_TIMEOUT);
}

/**
  * @brief  PTS 协议类型选择(与ST例程一致, PCLK1=36MHz)
  */
void SC_PTSConfig(void)
{
  uint32_t workingbaudrate = 0, apbclock = 0;
  uint8_t PPSConfirmStatus = 1;
  uint8_t ptscmd[4] = {0x00};
  uint8_t ptsanswer[4] = {0x00};

  apbclock = HAL_RCC_GetPCLK1Freq();
  apbclock /= ((SCHandle.Instance->GTPR & (uint16_t)0x00FF) * 2);

  /* [DMA-SKIP] 本项目未初始化 DMA, 收发走中断(RXNE)/阻塞方式; DMAR 位置位无意义。
   * 与 Trae 工程一致, 跳过 DMA 请求使能, 避免后人误以为启用了 DMA 接收。 */
  /* __HAL_SMARTCARD_DMA_REQUEST_ENABLE(&SCHandle, SMARTCARD_DMAREQ_RX); */

  if((SC_A2R.T0 & (uint8_t)0x10) == 0x10)
  {
    if(SC_A2R.T[0] != 0x11)
    {
      ptscmd[0] = 0xFF;
      ptscmd[1] = 0x10;
      ptscmd[2] = SC_A2R.T[0];
      ptscmd[3] = (uint8_t)0xFF^(uint8_t)0x10^(uint8_t)SC_A2R.T[0];

      HAL_SMARTCARD_Receive_IT(&SCHandle, (uint8_t *)ptsanswer, 4);
      HAL_SMARTCARD_Transmit(&SCHandle, (uint8_t *)ptscmd, 4, SC_TRANSMIT_TIMEOUT);

      /* __HAL_SMARTCARD_DMA_REQUEST_DISABLE(&SCHandle, SMARTCARD_DMAREQ_RX); */

      /* [精华-吸收自Trae] 超时与内容校验用 else if 串联: 超时后直接放弃,
       * 不再拿残留的陈旧 ptsanswer 去做校验判断, 语义更清晰(避免"拿无效数据判断"的误读)。 */
      if (!SC_WaitReady(SC_RECEIVE_TIMEOUT))
      {
        PPSConfirmStatus = 0x00;   /* PPS 响应超时, 不重配波特率 */
      }
      else if((ptsanswer[0] != 0xFF) || (ptsanswer[1] != 0x10) || (ptsanswer[2] != SC_A2R.T[0]) ||
         (ptsanswer[3] != ((uint8_t)0xFF^(uint8_t)0x10^(uint8_t)SC_A2R.T[0])))
      {
        PPSConfirmStatus = 0x00;
      }

      if(PPSConfirmStatus == 0x01)
      {
        workingbaudrate = apbclock * D_Table[(SC_A2R.T[0] & (uint8_t)0x0F)];
        workingbaudrate /= F_Table[((SC_A2R.T[0] >> 4) & (uint8_t)0x0F)];

        SCHandle.Init.BaudRate = workingbaudrate;
        SCHandle.Init.WordLength = SMARTCARD_WORDLENGTH_9B;
        SCHandle.Init.StopBits = SMARTCARD_STOPBITS_1_5;
        SCHandle.Init.Parity = SMARTCARD_PARITY_EVEN;
        SCHandle.Init.Mode = SMARTCARD_MODE_TX_RX;
        SCHandle.Init.CLKPolarity = SMARTCARD_POLARITY_LOW;
        SCHandle.Init.CLKPhase = SMARTCARD_PHASE_1EDGE;
        SCHandle.Init.CLKLastBit = SMARTCARD_LASTBIT_ENABLE;
        SCHandle.Init.Prescaler = SMARTCARD_PRESCALER_SYSCLK_DIV10;
        SCHandle.Init.GuardTime = 16;
        SCHandle.Init.NACKState = SMARTCARD_NACK_ENABLE;
        SCHandle.Instance = SC_USART;

        /* 失败不致命: 保留原波特率继续, 避免卡死在while(1) */
        (void)HAL_SMARTCARD_Init(&SCHandle);
      }
    }
  }
}

/**
  * @brief  APDU 收发(T=0)
  */
static void SC_SendData(SC_ADPU_Commands *SC_ADPU, SC_ADPU_Response *SC_ResponseStatus)
{
  uint32_t i = 0;
  uint8_t command[5] = {0x00};
  uint8_t answer[40] = {0x00};

  for(i = 0; i < LC_MAX; i++) { SC_ResponseStatus->Data[i] = 0; }
  SC_ResponseStatus->SW1 = 0;
  SC_ResponseStatus->SW2 = 0;

  /* [DMA-SKIP] 同 SC_PTSConfig(): 未初始化 DMA, 跳过请求使能 */
  /* __HAL_SMARTCARD_DMA_REQUEST_ENABLE(&SCHandle, SMARTCARD_DMAREQ_RX); */

  command[0] = SC_ADPU->Header.CLA;
  command[1] = SC_ADPU->Header.INS;
  command[2] = SC_ADPU->Header.P1;
  command[3] = SC_ADPU->Header.P2;

  if(SC_ADPU->Body.LC)
  {
    command[4] = SC_ADPU->Body.LC;
    (void)HAL_SMARTCARD_Transmit(&SCHandle, (uint8_t *)command, 5, SC_TRANSMIT_TIMEOUT);
  }
  else if(SC_ADPU->Body.LE)
  {
    command[4] = SC_ADPU->Body.LE;
    (void)HAL_SMARTCARD_Transmit(&SCHandle, (uint8_t *)command, 5, SC_TRANSMIT_TIMEOUT);
  }

  __HAL_SMARTCARD_FLUSH_DRREGISTER(&SCHandle);

  (void)HAL_SMARTCARD_Receive_IT(&SCHandle, (uint8_t *)&answer[0], 1);
  if (!SC_WaitReady(SC_RECEIVE_TIMEOUT))
  {
    return;   /* 超时: 无响应, 放弃本次 APDU (SW1/SW2 保持 0) */
  }

  if(((answer[0] & (uint8_t)0xF0) == 0x60) || ((answer[0] & (uint8_t)0xF0) == 0x90))
  {
    /* SW1=6X/9X: 卡已给出结束状态字, 需读第二个字节 SW2。
     * 原 ST demo 用 Receive_IT 后立刻读 answer[1], 此时字节尚未收到,
     * SW2 恒为 0(初始值), 且中断仍会写栈上局部数组——这里改为阻塞接收
     * 并等待完成, SW2 才是真实值, 也避开栈悬空写入。 */
    SC_ResponseStatus->SW1 = answer[0];
    if(HAL_SMARTCARD_Receive(&SCHandle, (uint8_t *)&answer[1], 1, SC_RECEIVE_TIMEOUT) == HAL_OK)
    {
      SC_ResponseStatus->SW2 = answer[1];
    }
  }
  else if(((answer[0] & (uint8_t)0xFE) == (((uint8_t)~(SC_ADPU->Header.INS)) & (uint8_t)0xFE)) || \
    ((answer[0] & (uint8_t)0xFE) == (SC_ADPU->Header.INS & (uint8_t)0xFE)))
  {
    SC_ResponseStatus->Data[0] = answer[0];
  }

  if(SC_ResponseStatus->SW1 == 0x00)
  {
    if(SC_ADPU->Body.LC)
    {
      HAL_SMARTCARD_Transmit(&SCHandle, (uint8_t *)&SC_ADPU->Body.Data[0], SC_ADPU->Body.LC, SC_TRANSMIT_TIMEOUT);
      __HAL_SMARTCARD_FLUSH_DRREGISTER(&SCHandle);
      /* __HAL_SMARTCARD_DMA_REQUEST_DISABLE(&SCHandle, SMARTCARD_DMAREQ_RX); */

      (void)HAL_SMARTCARD_Receive_IT(&SCHandle, (uint8_t *)&answer[0], 2);
      if (!SC_WaitReady(SC_RECEIVE_TIMEOUT))
      {
        return;   /* 超时: 无状态字返回 */
      }
      SC_ResponseStatus->SW1 = answer[0];
      SC_ResponseStatus->SW2 = answer[1];
    }
    else if(SC_ADPU->Body.LE)
    {
      (void)HAL_SMARTCARD_Receive_IT(&SCHandle, (uint8_t *)&answer[0], (SC_ADPU->Body.LE +2));
      if (!SC_WaitReady(SC_RECEIVE_TIMEOUT))
      {
        return;   /* 超时: 无响应数据 */
      }
      for(i = 0; i < SC_ADPU->Body.LE; i++)
      {
        SC_ResponseStatus->Data[i] = answer[i];
      }
      SC_ResponseStatus->SW1 = answer[SC_ADPU->Body.LE];
      SC_ResponseStatus->SW2 = answer[SC_ADPU->Body.LE +1];
    }
  }
}

/**
  * @brief  等待 ATR
  */
static void SC_AnswerReq(SC_State *SCState, uint8_t *card, uint8_t length)
{
  switch(*SCState)
  {
  case SC_RESET_LOW:
    HAL_SMARTCARD_Receive(&SCHandle, card, length, SC_RECEIVE_TIMEOUT);

    if(card[0] != 0x00)
    {
      (*SCState) = SC_ACTIVE;
      SC_Reset(GPIO_PIN_SET);
    }
    else
    {
      (*SCState) = SC_RESET_HIGH;
    }
    break;

  case SC_RESET_HIGH:
    SC_Reset(GPIO_PIN_SET);
    HAL_SMARTCARD_Receive(&SCHandle, card, length, SC_RECEIVE_TIMEOUT);

    if(card[0])
    {
      (*SCState) = SC_ACTIVE;
    }
    else
    {
      (*SCState) = SC_POWER_OFF;
    }
    break;

  case SC_ACTIVE:
    break;

  case SC_POWER_OFF:
    SC_Reset(GPIO_PIN_SET);
    SC_PowerCmd(DISABLE);
    break;

  default:
    (*SCState) = SC_RESET_LOW;
    break;
  }
}

/**
  * @brief  解码 ATR
  */
static uint8_t SC_decode_Answer2reset(uint8_t *card)
{
 uint32_t i = 0, flag = 0, buf = 0, protocol = 0;

  SC_A2R.TS = card[0];
  SC_A2R.T0 = card[1];

  SC_A2R.Hlength = SC_A2R.T0 & (uint8_t)0x0F;

  if ((SC_A2R.T0 & (uint8_t)0x80) == 0x80) { flag = 1; }

  for (i = 0; i < 4; i++)
  {
    SC_A2R.Tlength = SC_A2R.Tlength + (((SC_A2R.T0 & (uint8_t)0xF0) >> (4 + i)) & (uint8_t)0x1);
  }

  for (i = 0; i < SC_A2R.Tlength; i++)
  {
    SC_A2R.T[i] = card[i + 2];
  }

  if ((SC_A2R.T0 & (uint8_t)0x80) == 0x00)
  {
    protocol = 0;
  }
  else
  {
    protocol = SC_A2R.T[SC_A2R.Tlength - 1] & (uint8_t)0x0F;
  }

  while (flag)
  {
    if ((SC_A2R.T[SC_A2R.Tlength - 1] & (uint8_t)0x80) == 0x80) { flag = 1; }
    else { flag = 0; }

    buf = SC_A2R.Tlength;
    SC_A2R.Tlength = 0;

    for (i = 0; i < 4; i++)
    {
      SC_A2R.Tlength = SC_A2R.Tlength + (((SC_A2R.T[buf - 1] & (uint8_t)0xF0) >> (4 + i)) & (uint8_t)0x1);
    }

    for (i = 0;i < SC_A2R.Tlength; i++)
    {
      SC_A2R.T[buf + i] = card[i + 2 + buf];
    }
    SC_A2R.Tlength += (uint8_t)buf;
  }

  for (i = 0; i < SC_A2R.Hlength; i++)
  {
    SC_A2R.H[i] = card[i + 2 + SC_A2R.Tlength];
  }

  return (uint8_t)protocol;
}

/**
  * @brief  USART2 Smartcard 模式初始化
  *         PCLK1=36MHz, 卡CLK = fXTAL = USART2_CK = PCLK1/(2*PSC) = 36MHz/(2*5)=3.6MHz,
  *         ATR 阶段 F=372/D=1 → 9677 baud。
  *         外设寄存器、引脚(PA2开漏/PA4推挽)、NVIC 全部由 CubeMX 的
  *         MX_USART2_SMARTCARD_Init() 配置; 这里只调用它, 再释放复位(RSTIN拉高)
  *         让卡开始发 ATR。
  */
static void SC_Init(void)
{
  /* 重新应用 CubeMX 配置: PTS 之后波特率被改过, 每次上电需恢复 ATR 初值 9677 */
  MX_USART2_SMARTCARD_Init();

  /* 释放复位(RSTIN拉高), 卡应答 ATR */
  SC_Reset(GPIO_PIN_SET);
}

static void SC_DeInit(void)
{
  SC_PowerCmd(DISABLE);
  HAL_SMARTCARD_DeInit(&SCHandle);
}

/**
  * @brief  TDA8035 卡电压选择 (datasheet Table 3 pin description, Rev.3.1)
  *
  *   真值表 (EN_1.8VN=pin8, EN_5V/3VN=pin7):
  *     EN_1.8VN=LOW                -> VCC=1.8V (关键: 低有效)
  *     EN_1.8VN=HIGH, EN_5V/3VN=LOW  -> VCC=3V
  *     EN_1.8VN=HIGH, EN_5V/3VN=HIGH -> VCC=5V
  *
  *   ⚠ Deep Shutdown 陷阱 (datasheet §8.6):
  *     CMDVCCN=HIGH 且 EN_5V/3VN=LOW 且 EN_1.8VN=LOW 时,
  *     芯片进入 Deep Shutdown, "all circuits are disabled", VCC 恒为 0,
  *     卡永远不上电 -> ATR 永远超时。原代码 3V 档把两个电压脚同时拉低,
  *     恰好命中该条件 —— 这是"卡座 VCC 恒 0V / ATR timeout"的真正根因。
  *
  *   修复: 3V 档必须 EN_1.8VN=HIGH + EN_5V/3VN=LOW;
  *         5V 档两脚均 HIGH。任何档位下, 只要 CMDVCCN=HIGH(待机),
  *         EN_1.8VN 绝不能为 LOW, 否则退回 Deep Shutdown。
  */
void SC_VoltageConfig(uint32_t SC_Voltage)
{
  if(SC_Voltage == SC_VOLTAGE_5V)
  {
    /* 5V档: EN_5V/3VN=HIGH, EN_1.8VN=HIGH */
    HAL_GPIO_WritePin(SC_5V3V_GPIO_PORT, SC_5V3V_PIN, GPIO_PIN_SET);
    HAL_GPIO_WritePin(SC_1V8V_GPIO_PORT, SC_1V8V_PIN, GPIO_PIN_SET);
  }
  else if(SC_Voltage == SC_VOLTAGE_1V8)
  {
    /* 1.8V档: EN_5V/3VN=LOW, EN_1.8VN=LOW (低有效)。
     * 注意: 两脚同时 LOW 只在 CMDVCCN=LOW(激活序列进行中)时才是合法的 1.8V;
     *       待机(CMDVCCN=HIGH)时这样配会命中 Deep Shutdown。
     * 本档专用于上电探测序列, 超时后由调用方切回 3V 档再进入待机。 */
    HAL_GPIO_WritePin(SC_5V3V_GPIO_PORT, SC_5V3V_PIN, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(SC_1V8V_GPIO_PORT, SC_1V8V_PIN, GPIO_PIN_RESET);
  }
  else
  {
    /* 3V档: EN_5V/3VN=LOW, EN_1.8VN=HIGH (避免 Deep Shutdown) */
    HAL_GPIO_WritePin(SC_5V3V_GPIO_PORT, SC_5V3V_PIN, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(SC_1V8V_GPIO_PORT, SC_1V8V_PIN, GPIO_PIN_SET);
  }
}

/**
  * @brief  TDA8035 上电前的运行时配置 (CubeMX 表达不了的部分)
  *
  * 引脚电气属性全部由 CubeMX 生成, 本函数不再调用 HAL_GPIO_Init:
  *   PA2=USART2_TX(开漏AF_OD), PA4=USART2_CK(推挽AF_PP) -> HAL_SMARTCARD_MspInit (usart.c)
  *   PA0/PA1/PA5/PA6/PA7/PB0/PB1 控制脚 -> MX_GPIO_Init (gpio.c)
  * 这里只做两件 CubeMX 无法表达的事:
  *   1) CLKDIV1/2 置位: (1,0)=fXTAL 直通。gpio.c 已设 PA0 初值=SET、PA1=RESET,
  *      此处再显式写一次, 保证与 datasheet Table 4 一致(datasheet 要求两脚变化间隔>=10ns,
  *      分两次写天然满足)。
  *   2) 卡电压选择: 默认 3V 档, EN_1.8VN=HIGH 避免 Deep Shutdown。
  * 随后调用 SC_Init() -> MX_USART2_SMARTCARD_Init() 让 PA4 时钟先稳定,
  * 再延时 2ms 供 TDA8035 XTAL1 外部时钟锁定(datasheet §8.7 activation sequence)。
  */
void SC_IOConfig(void)
{
  /* CLKDIV1(PA0)=1, CLKDIV2(PA1)=0 → 卡CLK = fXTAL 直通 = 3.6MHz */
  HAL_GPIO_WritePin(SC_CLKDIV1_GPIO_PORT, SC_CLKDIV1_PIN, GPIO_PIN_SET);
  HAL_GPIO_WritePin(SC_CLKDIV2_GPIO_PORT, SC_CLKDIV2_PIN, GPIO_PIN_RESET);

  /* 默认选 3V 档(SAM卡常见); EN_1.8VN=HIGH, 避免 Deep Shutdown */
  SC_VoltageConfig(SC_VOLTAGE_3V);

  /* 让 USART2_CK(PA4) -> TDA8035 XTAL1 的外部时钟在 CMDVCCN 拉低前先稳定 */
  SC_Init();
  HAL_Delay(2);
}

/**
  * @brief  卡检测
  *         本板 PRESN(U2.30) 硬件接地 = 卡恒在位(网表),
  *         因此此处恒返回1(已插卡), 激活序列由主循环主动发起。
  */
static uint8_t SC_Detect(void)
{
  return 1;
}

