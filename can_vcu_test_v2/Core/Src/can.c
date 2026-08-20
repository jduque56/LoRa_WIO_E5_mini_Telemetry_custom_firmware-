#include "can.h"

static volatile bxcan_msg_t rx_queue[BXCAN_RX_QUEUE_SIZE];
static volatile uint16_t    rx_head = 0;
static volatile uint16_t    rx_tail = 0;

static inline uint16_t rx_next(uint16_t idx)
{
    return (uint16_t)((idx + 1U) & (BXCAN_RX_QUEUE_SIZE - 1U));
}

static void rx_queue_push(const bxcan_msg_t *msg)
{
    uint16_t next = rx_next(rx_head);
    if (next == rx_tail) {
        /* queue full: drop oldest to make room (or just drop newest, your call) */
        rx_tail = rx_next(rx_tail);
    }
    rx_queue[rx_head] = *msg;
    rx_head = next;
}

bool bxcan_send(CAN_HandleTypeDef *hcan, const bxcan_msg_t *msg)
{
    CAN_TxHeaderTypeDef header = {0};
    uint32_t mailbox;

	header.StdId = msg->id;
	header.IDE = CAN_ID_STD;

    header.RTR = CAN_RTR_DATA;
    header.DLC = 8;
    header.TransmitGlobalTime = DISABLE;

    if (HAL_CAN_GetTxMailboxesFreeLevel(hcan) == 0U) {
        return false; /* all mailboxes busy */
    }

    return (HAL_CAN_AddTxMessage(hcan, &header, (uint8_t *)msg->data, &mailbox) == HAL_OK);
}

bool bxcan_receive(bxcan_msg_t *msg)
{
    if (rx_tail == rx_head) {
        return false; /* empty */
    }
    *msg = rx_queue[rx_tail];
    rx_tail = rx_next(rx_tail);
    return true;
}

uint16_t bxcan_available(void)
{
    return (uint16_t)((rx_head - rx_tail) & (BXCAN_RX_QUEUE_SIZE - 1U));
}

bool bxcan_config_filter(CAN_HandleTypeDef *hcan){
    CAN_FilterTypeDef canfilterconfig={0};

    canfilterconfig.FilterActivation = CAN_FILTER_ENABLE;
    canfilterconfig.FilterBank = 12;  // anything between 0 to SlaveStartFilterBank
    canfilterconfig.FilterFIFOAssignment = CAN_RX_FIFO0;
    //canfilterconfig.FilterIdHigh = 0x103<<5;
    canfilterconfig.FilterIdHigh = 0x0000;
    canfilterconfig.FilterIdLow = 0x0000;
    //canfilterconfig.FilterMaskIdHigh = 0x1<<13;
    canfilterconfig.FilterMaskIdHigh = 0x0;
    canfilterconfig.FilterMaskIdLow = 0x0;
    canfilterconfig.FilterMode = CAN_FILTERMODE_IDMASK;
    canfilterconfig.FilterScale = CAN_FILTERSCALE_32BIT;
    //canfilterconfig.SlaveStartFilterBank = 13;  // 13 to 27 are assigned to slave CAN (CAN 2) OR 0 to 12 are assgned to CAN1

    if (HAL_CAN_ConfigFilter(hcan, &canfilterconfig) != HAL_OK){
    	return false;
    }

    if (HAL_CAN_Start(hcan) != HAL_OK)
    {
      return false;
    }

    if (HAL_CAN_ActivateNotification(
            hcan,
            //CAN_IT_TX_MAILBOX_EMPTY | //Callback when mailbox empty
            CAN_IT_RX_FIFO0_MSG_PENDING | // Trigger when a new message is received and stored in RX FIFO0.
            //CAN_IT_RX_FIFO0_FULL | // Trigger when RX FIFO0 becomes full
            //CAN_IT_RX_FIFO0_OVERRUN | // Trigger when a new frame arrives while FIFO0 is already full
            CAN_IT_RX_FIFO1_MSG_PENDING  // Trigger when a new message is received and stored in RX FIFO0.
            //CAN_IT_RX_FIFO1_FULL | // Trigger when RX FIFO0 becomes full
            //CAN_IT_RX_FIFO1_OVERRUN // Trigger when a new frame arrives while FIFO0 is already full
            //CAN_IT_WAKEUP | // Trigger when the CAN peripheral wakes up from Sleep mode due to bus activity.
            //CAN_IT_SLEEP_ACK | // Trigger when the peripheral has successfully entered Sleep mode.
            //CAN_IT_ERROR_WARNING | // Trigger when the Transmit Error Counter (TEC) or Receive Error Counter (REC) reaches the Error Warning threshold (typically 96).
            //CAN_IT_ERROR_PASSIVE | // Trigger when the node enters or exits Error Passive state (TEC or REC >= 128).
            //CAN_IT_BUSOFF |  // Trigger when the controller enters Bus-Off state (TEC >= 256). Transmission is disabled until recovery.
            //CAN_IT_LAST_ERROR_CODE | // Trigger when the Last Error Code (LEC) register is updated with a protocol error.
            //CAN_IT_ERROR // // Global CAN error interrupt. Triggered for any enabled CAN error condition above.
        ) != HAL_OK){
    	return false;
    }
    return true;
}

/* ------------------------------------------------------------------------ */
/* HAL callbacks - pull frames out of hardware FIFOs into our ring buffer   */
/* ------------------------------------------------------------------------ */

static void bxcan_drain_fifo(CAN_HandleTypeDef *hcan, uint32_t fifo)
{
    CAN_RxHeaderTypeDef header;
    bxcan_msg_t msg;

    if (HAL_CAN_GetRxMessage(hcan, fifo, &header, msg.data) != HAL_OK) {
        return;
    }

    // standar message
    msg.id = header.StdId;

    // enable if extended messages might be received
//    if (header.IDE == CAN_ID_STD) {
//        msg.id = header.StdId;
//    } else {
//        msg.id = header.ExtId;
//    }
    msg.rtr = (header.RTR == CAN_RTR_REMOTE);
    msg.dlc = (uint8_t)header.DLC;

    rx_queue_push(&msg);
}

void HAL_CAN_RxFifo0MsgPendingCallback(CAN_HandleTypeDef *hcan)
{
    bxcan_drain_fifo(hcan, CAN_RX_FIFO0);
}

void HAL_CAN_RxFifo1MsgPendingCallback(CAN_HandleTypeDef *hcan)
{
    bxcan_drain_fifo(hcan, CAN_RX_FIFO1);
}



