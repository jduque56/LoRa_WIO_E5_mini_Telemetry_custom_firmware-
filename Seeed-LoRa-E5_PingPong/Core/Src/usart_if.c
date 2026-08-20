/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    usart_if.c
  * @brief   Configuration of UART driver interface for hyperterminal communication
  *
  * USART1:
  *   - Kept as logs / USB-C channel.
  *
  * USART2:
  *   - Added as telemetry input channel.
  *   - When a byte arrives on USART2, calls WIO_UART2_RxCpltCallback()
  *     implemented in subghz_phy_app.c.
  ******************************************************************************
  */
/* USER CODE END Header */

/* Includes ------------------------------------------------------------------*/
#include "usart_if.h"

/* USER CODE BEGIN Includes */
#include "usart.h"
/* USER CODE END Includes */

/* External variables ---------------------------------------------------------*/

/**
  * @brief DMA handle for USART1 TX.
  */
extern DMA_HandleTypeDef hdma_usart1_tx;

/**
  * @brief UART handles.
  */
extern UART_HandleTypeDef huart1;
extern UART_HandleTypeDef huart2;

/**
  * @brief Implemented in subghz_phy_app.c.
  *
  * Called when a byte arrives on USART2.
  * subghz_phy_app.c handles processing uart2_rx_byte
  * and re-arming HAL_UART_Receive_IT(&huart2, ...).
  */
void WIO_UART2_RxCpltCallback(void);

/**
  * @brief Buffer to receive 1 character on USART1.
  *
  * This buffer already existed in the original project for vcom_ReceiveInit().
  */
uint8_t charRx;

/* USER CODE BEGIN EV */

/* USER CODE END EV */

/* Private typedef -----------------------------------------------------------*/

/**
  * @brief Trace driver callbacks handler.
  */
const UTIL_ADV_TRACE_Driver_s UTIL_TraceDriver =
{
  vcom_Init,
  vcom_DeInit,
  vcom_ReceiveInit,
  vcom_Trace_DMA,
};

/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private variables ---------------------------------------------------------*/

/**
  * @brief TX complete callback.
  */
static void (*TxCpltCallback)(void *);

/**
  * @brief RX complete callback for USART1/vcom.
  */
static void (*RxCpltCallback)(uint8_t *rxChar, uint16_t size, uint8_t error);

/* USER CODE BEGIN PV */

/* USER CODE END PV */

/* Exported functions --------------------------------------------------------*/

UTIL_ADV_TRACE_Status_t vcom_Init(void (*cb)(void *))
{
  /* USER CODE BEGIN vcom_Init_1 */

  /* USER CODE END vcom_Init_1 */

  TxCpltCallback = cb;

  MX_DMA_Init();
  MX_USART1_UART_Init();

  LL_EXTI_EnableIT_0_31(LL_EXTI_LINE_26);

  return UTIL_ADV_TRACE_OK;

  /* USER CODE BEGIN vcom_Init_2 */

  /* USER CODE END vcom_Init_2 */
}

UTIL_ADV_TRACE_Status_t vcom_DeInit(void)
{
  /* USER CODE BEGIN vcom_DeInit_1 */

  /* USER CODE END vcom_DeInit_1 */

  /*
   * Reset USART1 peripheral.
   */
  __HAL_RCC_USART1_FORCE_RESET();
  __HAL_RCC_USART1_RELEASE_RESET();

  /*
   * MSP deinit USART1.
   */
  HAL_UART_MspDeInit(&huart1);

  /*
   * Disable DMA interrupt.
   */
  HAL_NVIC_DisableIRQ(DMA1_Channel1_IRQn);

  return UTIL_ADV_TRACE_OK;

  /* USER CODE BEGIN vcom_DeInit_2 */

  /* USER CODE END vcom_DeInit_2 */
}

void vcom_Trace(uint8_t *p_data, uint16_t size)
{
  /* USER CODE BEGIN vcom_Trace_1 */

  /* USER CODE END vcom_Trace_1 */

  HAL_UART_Transmit(&huart1, p_data, size, 1000);

  /* USER CODE BEGIN vcom_Trace_2 */

  /* USER CODE END vcom_Trace_2 */
}

UTIL_ADV_TRACE_Status_t vcom_Trace_DMA(uint8_t *p_data, uint16_t size)
{
  /* USER CODE BEGIN vcom_Trace_DMA_1 */

  /* USER CODE END vcom_Trace_DMA_1 */

  HAL_UART_Transmit_DMA(&huart1, p_data, size);

  return UTIL_ADV_TRACE_OK;

  /* USER CODE BEGIN vcom_Trace_DMA_2 */

  /* USER CODE END vcom_Trace_DMA_2 */
}

UTIL_ADV_TRACE_Status_t vcom_ReceiveInit(void (*RxCb)(uint8_t *rxChar,
                                                      uint16_t size,
                                                      uint8_t error))
{
  /* USER CODE BEGIN vcom_ReceiveInit_1 */

  /* USER CODE END vcom_ReceiveInit_1 */

  UART_WakeUpTypeDef WakeUpSelection;

  /*
   * Record USART1/vcom callback.
   */
  RxCpltCallback = RxCb;

  /*
   * Set wakeUp event on start bit.
   */
  WakeUpSelection.WakeUpEvent = UART_WAKEUP_ON_STARTBIT;

  HAL_UARTEx_StopModeWakeUpSourceConfig(&huart1, WakeUpSelection);

  /*
   * Make sure that no UART transfer is on-going.
   */
  while (__HAL_UART_GET_FLAG(&huart1, USART_ISR_BUSY) == SET)
  {
  }

  /*
   * Make sure that UART is ready to receive.
   */
  while (__HAL_UART_GET_FLAG(&huart1, USART_ISR_REACK) == RESET)
  {
  }

  /*
   * Enable USART1 wakeup interrupt.
   */
  __HAL_UART_ENABLE_IT(&huart1, UART_IT_WUF);

  /*
   * Enable wakeup from stop mode.
   */
  HAL_UARTEx_EnableStopMode(&huart1);

  /*
   * Start USART1 receive interrupt, 1 byte.
   */
  HAL_UART_Receive_IT(&huart1, &charRx, 1);

  return UTIL_ADV_TRACE_OK;

  /* USER CODE BEGIN vcom_ReceiveInit_2 */

  /* USER CODE END vcom_ReceiveInit_2 */
}

void vcom_Resume(void)
{
  /* USER CODE BEGIN vcom_Resume_1 */

  /* USER CODE END vcom_Resume_1 */

  /*
   * Re-enable lost UART settings.
   */
  if (HAL_UART_Init(&huart1) != HAL_OK)
  {
    Error_Handler();
  }

  /*
   * Re-enable lost DMA settings.
   */
  if (HAL_DMA_Init(&hdma_usart1_tx) != HAL_OK)
  {
    Error_Handler();
  }

  /* USER CODE BEGIN vcom_Resume_2 */

  /* USER CODE END vcom_Resume_2 */
}

/* HAL callbacks -------------------------------------------------------------*/

void HAL_UART_TxCpltCallback(UART_HandleTypeDef *huart)
{
  /* USER CODE BEGIN HAL_UART_TxCpltCallback_1 */

  /* USER CODE END HAL_UART_TxCpltCallback_1 */

  /*
   * USART1 DMA/log TX complete.
   */
  if (huart->Instance == USART1)
  {
    if (TxCpltCallback != NULL)
    {
      TxCpltCallback(NULL);
    }
  }

  /* USER CODE BEGIN HAL_UART_TxCpltCallback_2 */

  /* USER CODE END HAL_UART_TxCpltCallback_2 */
}

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
  /* USER CODE BEGIN HAL_UART_RxCpltCallback_1 */

  /* USER CODE END HAL_UART_RxCpltCallback_1 */

  /*
   * USART1:
   * Existing logs / console / vcom channel.
   */
  if (huart->Instance == USART1)
  {
    if ((NULL != RxCpltCallback) &&
        (HAL_UART_ERROR_NONE == huart->ErrorCode))
    {
      RxCpltCallback(&charRx, 1, 0);
    }

    HAL_UART_Receive_IT(huart, &charRx, 1);
  }

  /*
   * USART2:
   * New telemetry input channel.
   *
   * The received byte lives in subghz_phy_app.c as uart2_rx_byte.
   * We only notify the app here to process it and re-arm RX.
   */
  else if (huart->Instance == USART2)
  {
    WIO_UART2_RxCpltCallback();
  }

  /* USER CODE BEGIN HAL_UART_RxCpltCallback_2 */

  /* USER CODE END HAL_UART_RxCpltCallback_2 */
}

/* USER CODE BEGIN EF */

/* USER CODE END EF */

/* Private Functions Definition -----------------------------------------------*/
/* USER CODE BEGIN PrFD */

/* USER CODE END PrFD */
