#include "console.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "hardware/uart.h"
#include "uart_dma.h"
#include "pico/stdlib.h"
#include "pico/stdio.h"
#include "utils/queue.h"

#define CONSOLE_MAX_SEND_ATTEMPTS 3

Fiber *consoleFiberHandler(Fiber *fiber)
{
    if (fiber == NULL)
    {
        return NULL;
    }

    // If the UART is busy, then we don't try to write
    if (uart_dma_tx_busy(UART_ID))
    {
        return fiber;
    }

    ConsoleFiberState *state = fiber->state;
    if (state == NULL)
    {
        return NULL;
    }
    if (state->sending != NULL)
    {
        free(state->sending);
        state->sending = NULL;
    }

    QueueNode *node = dequeue(state->messages);
    if (node != NULL)
    {
        char *message = node->data;
        int len = snprintf(NULL, 0, "%s\n", message);
        hard_assert(len > 0);

        state->sending = malloc((size_t)len + 1);
        hard_assert(state->sending != NULL);

        snprintf(state->sending, (size_t)len + 1, "%s\n", message);
        bool sent = uart_dma_tx_init_and_send(UART_ID, state->sending, len);
        if (!sent && state->send_attempts + 1 < CONSOLE_MAX_SEND_ATTEMPTS)
        {
            free(state->sending);
            state->sending = NULL;
            state->send_attempts++;
            requeue(state->messages, node);
        }
        else
        {
            if (!sent)
            {
                // Given up: DMA never got the buffer, so it can go now.
                free(state->sending);
                state->sending = NULL;
            }
            free(message);
            free(node);
            state->send_attempts = 0;
        }
    }

    return fiber;
}

Fiber *createConsoleFiber(MessageQueue messageQueue)
{
    if (messageQueue == NULL)
    {
        messageQueue = createMessageQueue();
    }

    ConsoleFiberState *fiberState = malloc(sizeof(ConsoleFiberState));
    hard_assert(fiberState != NULL);
    fiberState->messages = messageQueue;
    fiberState->sending = NULL;
    fiberState->send_attempts = 0;

    return createFiber(consoleFiberHandler, fiberState);
}

void sendMessage(MessageQueue messageQueue, const char *message)
{
    // Keep our own copy, so the caller can reuse or free its buffer straight away.
    // The console fiber frees the copy once it has printed it.
    size_t size = strlen(message) + 1;
    char *copy = malloc(size);
    hard_assert(copy != NULL);
    memcpy(copy, message, size);

    QueueNode *node = malloc(sizeof(QueueNode));
    hard_assert(node != NULL);

    node->data = copy;
    enqueue(messageQueue, node);
}

MessageQueue createMessageQueue()
{
    MessageQueue queue = (MessageQueue)createQueue();
    hard_assert(queue != NULL);
    return queue;
}
