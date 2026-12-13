#ifndef CONSOLE_H
#define CONSOLE_H
#include "fiber_queue.h"
#include "utils/queue.h"

#define UART_ID uart0

typedef struct ConsoleFiberState
{
    Queue *messages;
    char *sending;
    int send_attempts;
} ConsoleFiberState;

typedef char *MessageQueueEntry;

typedef Queue *MessageQueue;

Fiber *consoleFiberHandler(Fiber *const fiber);

Fiber *createConsoleFiber(MessageQueue const messageQueue);

MessageQueue createMessageQueue(void);

/**
 * Queues a copy of message for the console fiber to print, so the caller
 * keeps ownership of message and may reuse or free it immediately.
 */
void sendMessage(MessageQueue const messageQueue, const char *const message);

#endif
