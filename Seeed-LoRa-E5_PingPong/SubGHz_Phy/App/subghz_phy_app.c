/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    subghz_phy_app.c
  * @brief   WIO E5 LE - USART2 to LoRa telemetry bridge (DEBUG MODE)
  *
  * USART1: logs via USB-C
  * USART2: telemetry input / debug echo
  *
  * Expected input on USART2:
  *   a line of ASCII text terminated by '\n'
  *
  * LoRa output:
  *   same payload received on USART2
  *
  * DEBUG MODE:
  *   Everything received on USART2 is echoed straight back out on
  *   USART2 itself, so you can see exactly what the board captured,
  *   in addition to the normal APP_LOG traces on USART1.
  ******************************************************************************
  */
/* USER CODE END Header */

/* Includes ------------------------------------------------------------------*/
#include "platform.h"
#include "sys_app.h"
#include "subghz_phy_app.h"
#include "radio.h"
#include "usart.h"

/* USER CODE BEGIN Includes */
#include "stm32_timer.h"
#include "stm32_seq.h"
#include "utilities_def.h"
#include "app_version.h"
#include "subghz_phy_version.h"
/* USER CODE END Includes */

/* External variables ---------------------------------------------------------*/
/* USER CODE BEGIN EV */

/* USER CODE END EV */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
typedef enum
{
  RX,
  RX_TIMEOUT,
  RX_ERROR,
} States_t;

typedef struct
{
  uint16_t POTENCIA;
  uint8_t VELOCIDAD;
  uint8_t LATITUD;
  uint16_t LONGITUD;
  uint8_t MINUTOS;
  uint16_t SEGUNDOS;
  uint32_t TIMESTAMP;
} data_send_t;
/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* ============================
 * Configuration
 * ============================ */

#define UART2_LINE_MAX_LEN      180
#define LORA_MAX_PAYLOAD_LEN    180
#define LORA_TX_TIMEOUT_MS      3000

/* USER CODE END PD */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */
static RadioEvents_t RadioEvents;
// USART2 single-byte RX buffer.
static uint8_t uart2_rx_byte;
// pkg build variables
static uint8_t  uart2_line[UART2_LINE_MAX_LEN];
static uint16_t uart2_idx = 0;
// Lora pkg build
static uint8_t lora_tx_buf[LORA_MAX_PAYLOAD_LEN];
static uint8_t lora_tx_len = 0;
//! warning (check if they are actualli needed) Flags Lora logic
static volatile uint8_t line_ready = 0;
static volatile uint8_t radio_busy = 0;
//counters
static uint32_t uart_packet_count = 0;
static uint32_t lora_tx_count = 0;
static uint32_t dropped_count = 0;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/

/* USER CODE BEGIN PFP */
static void TelemetryBridge_Process(void);
static void OnTxDone(void);
static void OnTxTimeout(void);
static void OnRxDone(uint8_t *payload, uint16_t size, int16_t rssi, int8_t snr);
static void OnRxTimeout(void);
static void OnRxError(void);
/* USER CODE END PFP */


/* ============================
 * Callback called from usart_if.c
 * ============================ */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

// usart2 callback
//void WIO_UART2_RxCpltCallback(void)
//{
//	/* ============================
//	 * UART2 byte processing (ISR context - fast, no blocking calls)
//	 * ============================ */
//	/*
//	 * Ignore carriage return.
//	 */
//	if (uart2_rx_byte == '\r')
//	{
//		/* re-arm reception of the next single byte on USART2 */
//		HAL_UART_Receive_IT(&huart2, &uart2_rx_byte, 1);
//		return;
//	}
//
//	/*
//	 * End of line: complete packet.
//	 */
//	if (uart2_rx_byte == '\n')
//	{
//		if (uart2_idx > 0)
//		{
//			uart2_line[uart2_idx] = '\0';
//
//			if (radio_busy == 0)
//			{
//				uint16_t copy_len = uart2_idx;
//
//				if (copy_len > (LORA_MAX_PAYLOAD_LEN - 1))
//				{
//					copy_len = LORA_MAX_PAYLOAD_LEN - 1;
//				}
//				memset(lora_tx_buf, 0, sizeof(lora_tx_buf));
//
//				memcpy(lora_tx_buf, uart2_line, copy_len);
//				lora_tx_len = (uint8_t)copy_len;
//
//				line_ready = 1;
//				uart_packet_count++;
//
//				UTIL_SEQ_SetTask((1 << CFG_SEQ_Task_SubGHz_Phy_App_Process),
//								 CFG_SEQ_Prio_0);
//			}
//			else
//			{
//				dropped_count++;
//			}
//
//			uart2_idx = 0;
//			memset(uart2_line, 0, sizeof(uart2_line));
//		}
//		/* re-arm reception of the next single byte on USART2 */
//		HAL_UART_Receive_IT(&huart2, &uart2_rx_byte, 1);
//
//		return;
//	}
//
//	/*
//	 * Ignore empty byte
//	 */
////	if (uart2_rx_byte == 0x00)
////	{
////		HAL_UART_Receive_IT(&huart2, &uart2_rx_byte, 1);
////		return;
////	}
//	/*
//	 * Normal character.
//	 */
//	if (uart2_idx < (UART2_LINE_MAX_LEN - 1))
//	{
//		uart2_line[uart2_idx++] = uart2_rx_byte;
//	}
//	else
//	{
//		/*
//		 * Line overflow.
//		 */
//		uart2_idx = 0;
//		dropped_count++;
//	}
//
//
//    /* re-arm reception of the next single byte on USART2 */
//    HAL_UART_Receive_IT(&huart2, &uart2_rx_byte, 1);
//}

void WIO_UART2_RxCpltCallback(void)
{
    uint8_t byte = uart2_rx_byte;

    if (byte == '\r')
    {
        HAL_UART_Receive_IT(&huart2, &uart2_rx_byte, 1);
        return;
    }

    if (byte == '\n')
    {
        if (uart2_idx > 0)
        {
            uint16_t copy_len = uart2_idx;

            if (copy_len > LORA_MAX_PAYLOAD_LEN)
            {
                copy_len = LORA_MAX_PAYLOAD_LEN;
            }

            memset(lora_tx_buf, 0, sizeof(lora_tx_buf));

            memcpy(lora_tx_buf, uart2_line, copy_len);

            lora_tx_len = (uint8_t)copy_len;

            line_ready = 1;
            uart_packet_count++;

            UTIL_SEQ_SetTask(
                (1 << CFG_SEQ_Task_SubGHz_Phy_App_Process),
                CFG_SEQ_Prio_0
            );
        }

        // IMPORTANT: reset frame for next UART packet
        memset(uart2_line, 0, sizeof(uart2_line));
        uart2_idx = 0;

        HAL_UART_Receive_IT(&huart2, &uart2_rx_byte, 1);
        return;
    }

    if (uart2_idx < (UART2_LINE_MAX_LEN - 1))
    {
        uart2_line[uart2_idx++] = byte;
    }
    else
    {
        uart2_idx = 0;
        memset(uart2_line, 0, sizeof(uart2_line));
        dropped_count++;
    }

    HAL_UART_Receive_IT(&huart2, &uart2_rx_byte, 1);
}

// Radio callbacks
//static void OnTxDone(void)
//{
//    radio_busy = 0;
//    lora_tx_count++;
//
//    //APP_LOG(TS_ON, VLEVEL_L,"TX_DONE #%d\n\r",(int)lora_tx_count);
//
//    /* DEBUG: also confirm on USART2 */
//    //HAL_UART_Transmit(&huart2, (uint8_t*)"TX_DONE\r\n", 9, HAL_MAX_DELAY);
//}

static void OnTxDone(void)
{
    radio_busy = 0;
    lora_tx_count++;

    memset(lora_tx_buf, 0, sizeof(lora_tx_buf));
    lora_tx_len = 0;
}

static void OnTxTimeout(void)
{
    radio_busy = 0;

    //APP_LOG(TS_ON, VLEVEL_L,"TX_TIMEOUT\n\r");

    /* DEBUG: also confirm on USART2 */
    //HAL_UART_Transmit(&huart2, (uint8_t*)"TX_TIMEOUT\r\n", 12, HAL_MAX_DELAY);
}

static void OnRxDone(uint8_t *payload, uint16_t size, int16_t rssi, int8_t snr)
{
    (void)payload;
    (void)size;
    (void)rssi;
    (void)snr;
}

static void OnRxTimeout(void)
{
}

static void OnRxError(void)
{
}
// Usart2 -> Lora bridge
static void TelemetryBridge_Process(void)
{
    if (line_ready == 0)
    {
        return;
    }

    if (radio_busy != 0)
    {
        return;
    }

    line_ready = 0;
    radio_busy = 1;

//    APP_LOG(TS_ON, VLEVEL_L,
//            "UART2_RX #%d: %s\n\r",
//            (int)uart_packet_count,
//            (char *)lora_tx_buf);
//
//    APP_LOG(TS_ON, VLEVEL_L,
//            "LORA_TX[%d]\n\r",
//            (int)lora_tx_len);

    /* ===========================================================
     * DEBUG: echo exactly what was received straight back out on
     * USART2 itself, so it's visible on the same wire/adapter that
     * sent it - independent of whatever is on the USART1 log.
     * =========================================================== */
//    HAL_UART_Transmit(&huart2, lora_tx_buf, lora_tx_len, HAL_MAX_DELAY);

    if (lora_tx_len > 9)
    {
        memmove(lora_tx_buf,
                &lora_tx_buf[lora_tx_len - 9],
                9);

        lora_tx_len = 9;
    }

    Radio.Send(lora_tx_buf, lora_tx_len);
}

/* USER CODE END 0 */


/* ============================
 * Init
 * ============================ */

void SubghzApp_Init(void)
{
    APP_LOG(TS_OFF, VLEVEL_M,
            "\n\r=== USART2 -> LORA TELEMETRY BRIDGE (DEBUG MODE) ===\n\r");

    APP_LOG(TS_OFF, VLEVEL_M,
            "APP VERSION: V%X.%X.%X\n\r",
            (uint8_t)APP_VERSION_MAIN,
            (uint8_t)APP_VERSION_SUB1,
            (uint8_t)APP_VERSION_SUB2);

    APP_LOG(TS_OFF, VLEVEL_M,
            "RADIO VERSION: V%X.%X.%X\n\r",
            (uint8_t)SUBGHZ_PHY_VERSION_MAIN,
            (uint8_t)SUBGHZ_PHY_VERSION_SUB1,
            (uint8_t)SUBGHZ_PHY_VERSION_SUB2);

    /*
     * USART2 for telemetry input.
     * USART1 stays intact for logs via USB-C.
     */
    MX_USART2_UART_Init();

    APP_LOG(TS_ON, VLEVEL_L,
            "USART2 ready @115200\n\r");

    /* DEBUG: confirm boot on USART2 itself too */
    HAL_UART_Transmit(&huart2, (uint8_t*)"USART2 READY\r\n", 14, HAL_MAX_DELAY);

    /*
     * Radio callbacks.
     */
    RadioEvents.TxDone    = OnTxDone;
    RadioEvents.TxTimeout = OnTxTimeout;
    RadioEvents.RxDone    = OnRxDone;
    RadioEvents.RxTimeout = OnRxTimeout;
    RadioEvents.RxError   = OnRxError;

    /*
     * Init radio.
     */
    Radio.Init(&RadioEvents);

    /*
     * LoRa configuration.
     */
    Radio.SetChannel(RF_FREQUENCY);

    Radio.SetTxConfig(MODEM_LORA,
                      TX_OUTPUT_POWER,
                      0,
                      LORA_BANDWIDTH,
                      LORA_SPREADING_FACTOR,
                      LORA_CODINGRATE,
                      LORA_PREAMBLE_LENGTH,
                      false,
                      true,
                      0,
                      0,
                      LORA_IQ_INVERSION_ON,
                      LORA_TX_TIMEOUT_MS);

    Radio.SetMaxPayloadLength(MODEM_LORA, LORA_MAX_PAYLOAD_LEN);

    APP_LOG(TS_ON, VLEVEL_L,
            "Radio OK - Freq: %d SF:%d BW:%d PRE:%d PWR:%d dBm\n\r", RF_FREQUENCY, LORA_SPREADING_FACTOR,
			LORA_BANDWIDTH, LORA_PREAMBLE_LENGTH, TX_OUTPUT_POWER);

    /*
     * Register the bridge task.
     */
    UTIL_SEQ_RegTask((1 << CFG_SEQ_Task_SubGHz_Phy_App_Process),
                     UTIL_SEQ_RFU,
                     TelemetryBridge_Process);

    /*
     * Start byte-by-byte reception on USART2.
     */
    HAL_UART_Receive_IT(&huart2, &uart2_rx_byte, 1);

    APP_LOG(TS_ON, VLEVEL_L,
            "Waiting for lines on USART2 RX...\n\r");

    /* DEBUG: confirm ready-to-receive on USART2 itself too */
    HAL_UART_Transmit(&huart2, (uint8_t*)"WAITING FOR DATA\r\n", 19, HAL_MAX_DELAY);
}
