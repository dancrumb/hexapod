#include "uart_dma.h"

#include "pico/stdlib.h"
#include "hardware/uart.h"
#include "hardware/dma.h"
#include "hardware/irq.h"

// Which of the DMA block's IRQ lines signals that a transfer has finished
#define UART_DMA_IRQ_INDEX 0

// The DMA channel sending to each UART, or -1 when it's idle. Written by the
// interrupt handler, so volatile.
static volatile int tx_channel[NUM_UARTS] = {-1, -1};

static bool irq_handler_installed = false;

/**
 * @brief Releases the DMA channel of every UART transfer that has finished
 *
 * The handler is shared, so it only acknowledges the channels this file claimed.
 */
static void uart_dma_irq_handler(void)
{
    for (uint i = 0; i < NUM_UARTS; i++)
    {
        int chan = tx_channel[i];
        if (chan < 0 || !dma_irqn_get_channel_status(UART_DMA_IRQ_INDEX, chan))
        {
            continue;
        }

        dma_irqn_acknowledge_channel(UART_DMA_IRQ_INDEX, chan);
        dma_irqn_set_channel_enabled(UART_DMA_IRQ_INDEX, chan, false);
        dma_channel_unclaim(chan);
        tx_channel[i] = -1;
    }
}

bool uart_dma_tx_busy(uart_inst_t *const uart)
{
    return tx_channel[uart_get_index(uart)] >= 0;
}

bool uart_dma_tx_init_and_send(uart_inst_t *const uart, const uint8_t *const tx_buf, size_t len)
{
    uint uart_index = uart_get_index(uart);
    if (tx_channel[uart_index] >= 0)
    {
        return false;
    }

    if (!irq_handler_installed)
    {
        uint irq_num = dma_get_irq_num(UART_DMA_IRQ_INDEX);
        irq_add_shared_handler(irq_num, uart_dma_irq_handler, PICO_SHARED_IRQ_HANDLER_DEFAULT_ORDER_PRIORITY);
        irq_set_enabled(irq_num, true);
        irq_handler_installed = true;
    }

    int dma_chan = dma_claim_unused_channel(false);
    if (dma_chan == -1)
    {
        return false;
    }
    dma_channel_config c = dma_channel_get_default_config(dma_chan);

    channel_config_set_transfer_data_size(&c, DMA_SIZE_8);
    channel_config_set_read_increment(&c, true);            // Advance through tx_buf
    channel_config_set_write_increment(&c, false);          // Always write to UART DR
    channel_config_set_dreq(&c, uart_get_dreq(uart, true)); // true = TX DREQ

    dma_channel_configure(
        dma_chan,
        &c,
        &uart_get_hw(uart)->dr, // Destination: UART Data Register
        tx_buf,                 // Source: SRAM buffer
        len,                    // Number of bytes
        false                   // Start below, once the interrupt is set up
    );

    // Record the channel before the transfer can finish, so the handler
    // recognises its interrupt even for a very short transfer.
    tx_channel[uart_index] = dma_chan;
    dma_irqn_set_channel_enabled(UART_DMA_IRQ_INDEX, dma_chan, true);
    dma_channel_start(dma_chan);

    return true;
}
