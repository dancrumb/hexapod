#include "fiber_queue.h"
#include <stdlib.h>
#include "pico/stdlib.h"
#include "pico/time.h"

#include "double-link-list.h"

FiberQueue *createFiberQueue()
{
    FiberQueue *queue = malloc(sizeof(FiberQueue));
    hard_assert(queue != NULL);

    queue->list = createDLList();
    hard_assert(queue->list != NULL);

    return queue;
}

/**
 * @brief Creates a new Fiber
 *
 * @returns A pointer to the new Fiber or NULL if the handler passed in was NULL
 */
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
    fiber->added_to_queue = get_absolute_time();

    return fiber;
}

/**
 * @brief Add a Fiber to the end of the queue
 *
 * @param queue The FiberQueue to add the Fiber to
 * @param fiber The Fiber to add
 *
 * @returns A pointer to the added Fiber, or NULL if the queue or fiber is NULL
 */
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
    fiber->added_to_queue = get_absolute_time();

    addNodeToTail(queue->list, node);

    return fiber;
}

/**
 * @brief Retrieves a Fiber from the queue
 *
 * @param queue The FiberQueue to retrieve from
 *
 * @returns a pointer to the next Fiber, or NULL if the queue is NULL or empty
 */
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