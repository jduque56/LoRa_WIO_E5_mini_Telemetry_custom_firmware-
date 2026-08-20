#ifndef CAN_MESSAGE_H
#define CAN_MESSAGE_H

#include <stdint.h>
#include "stm32l4xx_hal.h"
#include <stdbool.h>

#define BXCAN_RX_QUEUE_SIZE   16U

typedef struct {
    uint32_t        id;        /* 11-bit */
    bool            rtr;       /* remote transmission request */
    uint8_t         dlc;       /* 0-8 */
    uint8_t         data[8];
} bxcan_msg_t;

/**
 * @brief Transmit a message (non-blocking, uses free mailbox).
 * @return true if the message was queued into a mailbox
 */
bool bxcan_send(CAN_HandleTypeDef *hcan, const bxcan_msg_t *msg);

/**
 * @brief Pop one received message from the internal RX queue.
 * @return true if a message was available and copied into msg
 */
bool bxcan_receive(bxcan_msg_t *msg);

/**
 * @brief Number of messages currently waiting in the RX queue.
 */
uint16_t bxcan_available(void);
#endif
