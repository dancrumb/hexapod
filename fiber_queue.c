#include "fiber_queue.h"
#include <stdlib.h>
#include "pico/stdlib.h"
#include "pico/time.h"

#include "utils/double-link-list.h"

/**
 * @brief Allocates a chunk of nodes and puts them all on the queue's spare list
 */
static void growSpareNodes(FiberQueue *const queue)
{
    FiberQueueNodeChunk *chunk = malloc(sizeof(FiberQueueNodeChunk));
    hard_assert(chunk != NULL);

    chunk->next = queue->chunks;
    queue->chunks = chunk;

    for (int i = 0; i < FIBER_QUEUE_NODES_PER_CHUNK; i++)
    {
        Node *node = &chunk->nodes[i];
        node->prev = NULL;
        node->data = NULL;
        node->next = queue->spareNodes;
        queue->spareNodes = node;
    }
}

/**
 * @brief Takes a node off the spare list, allocating another chunk if there are none
 */
static Node *takeSpareNode(FiberQueue *const queue)
{
    if (queue->spareNodes == NULL)
    {
        growSpareNodes(queue);
    }

    Node *node = queue->spareNodes;
    queue->spareNodes = node->next;
    node->next = NULL;

    return node;
}

/**
 * @brief Puts a node that's no longer in the list back on the spare list
 */
static void returnSpareNode(FiberQueue *const queue, Node *const node)
{
    node->prev = NULL;
    node->data = NULL;
    node->next = queue->spareNodes;
    queue->spareNodes = node;
}

/**
 * @brief Creates an empty FiberQueue, with one chunk of nodes ready to use
 */
FiberQueue *createFiberQueue()
{
    FiberQueue *queue = malloc(sizeof(FiberQueue));
    hard_assert(queue != NULL);

    queue->list = createDLList();
    hard_assert(queue->list != NULL);

    queue->spareNodes = NULL;
    queue->chunks = NULL;
    growSpareNodes(queue);

    return queue;
}

/**
 * @brief Frees a FiberQueue and all the memory it holds for nodes
 *
 * The queue doesn't own its Fibers, so any still on it are not freed.
 *
 * @param queue The FiberQueue to destroy. NULL does nothing.
 */
void destroyFiberQueue(FiberQueue *const queue)
{
    if (queue == NULL)
    {
        return;
    }

    FiberQueueNodeChunk *chunk = queue->chunks;
    while (chunk != NULL)
    {
        FiberQueueNodeChunk *next = chunk->next;
        free(chunk);
        chunk = next;
    }

    free(queue->list);
    free(queue);
}

/**
 * @brief Creates a new Fiber
 *
 * @returns A pointer to the new Fiber or NULL if the handler passed in was NULL
 */
Fiber *createFiber(FiberHandler const handler, void *const initialState)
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
 * Uses a spare node if the queue has one, otherwise allocates another chunk
 * of FIBER_QUEUE_NODES_PER_CHUNK nodes.
 *
 * @param queue The FiberQueue to add the Fiber to
 * @param fiber The Fiber to add
 *
 * @returns A pointer to the added Fiber, or NULL if the queue or fiber is NULL
 */
Fiber *addFiber(FiberQueue *const queue, Fiber *const fiber)
{
    if (queue == NULL)
    {
        return NULL;
    }
    if (fiber == NULL)
    {
        return fiber;
    }

    Node *node = takeSpareNode(queue);
    node->data = fiber;
    fiber->added_to_queue = get_absolute_time();

    addNodeToTail(queue->list, node);

    return fiber;
}

/**
 * @brief Retrieves a Fiber from the queue
 *
 * The node that held the Fiber goes back on the queue's spare list for reuse.
 *
 * @param queue The FiberQueue to retrieve from
 *
 * @returns a pointer to the next Fiber, or NULL if the queue is NULL or empty
 */
Fiber *getFiber(FiberQueue *const queue)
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
    returnSpareNode(queue, head);

    return fiber;
}
