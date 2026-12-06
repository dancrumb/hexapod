#include "console.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#include "pico/stdlib.h"
#include "pico/stdio.h"
#include "queue.h"

Fiber *consoleFiberHandler(Fiber *fiber)
{
    if (fiber == NULL)
    {
        return NULL;
    }

    ConsoleFiberState *state = fiber->state;
    if (state == NULL)
    {
        return NULL;
    }

    QueueNode *node = dequeue(state->messages);
    if (node != NULL)
    {
        char *message = node->data;
        printf("%s\n", message);
        free(message);
        free(node);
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
