#ifndef UART_DMA_H
#define UART_DMA_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "hardware/uart.h"

/**
 * @brief Starts sending a buffer to a UART by DMA, and returns without waiting
 *
 * The DMA channel is claimed here and released by an interrupt handler when
 * the transfer finishes, so tx_buf must stay valid and unchanged until
 * uart_dma_tx_busy() returns false.
 *
 * Only one transfer per UART runs at a time, so bytes from two sends can't
 * interleave.
 *
 * @returns true if the transfer started, or false if one is already running on this UART
 */
bool uart_dma_tx_init_and_send(uart_inst_t *const uart, const uint8_t *const tx_buf, size_t len);

/**
 * @brief Whether a DMA transfer started by uart_dma_tx_init_and_send() is still running on this UART
 */
bool uart_dma_tx_busy(uart_inst_t *const uart);

#endif
