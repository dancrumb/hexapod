#include "fiber_queue.h"
#include <stdlib.h>
#include "pico/stdlib.h"

#include "double-link-list.h"

FiberQueue *createFiberQueue()
{
    FiberQueue *queue = malloc(sizeof(FiberQueue));
    hard_assert(queue != NULL);

    queue->list = createDLList();
    hard_assert(queue->list != NULL);

    return queue;
}

Fiber *createFiber(FiberHandler handler, void *initialState)
{
    if (handler == NULL)
    {
        return NULL;
    }

    Fiber *fiber = malloc(sizeof(Fiber));
    hard_assert(fiber != NULL);

    fiber->handler = handler;
    fiber->state = initialState;

    return fiber;
}

Fiber *addFiber(FiberQueue *queue, Fiber *fiber)
{
    if (queue == NULL)
    {
        return NULL;
    }
    if (fiber == NULL)
    {
        return fiber;
    }

    Node *node = malloc(sizeof(Node));
    node->data = fiber;

    addNodeToTail(queue->list, node);

    return fiber;
}

Fiber *getFiber(FiberQueue *queue)
{
    if (queue == NULL)
    {
        return NULL;
    }

    Node *head = queue->list->head;
    if (head == NULL)
    {
        return NULL;
    }
    removeNode(queue->list, head);

    Fiber *fiber = head->data;
    free(head);

    return fiber;
}