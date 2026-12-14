#ifndef FIBER_QUEUE_H
#define FIBER_QUEUE_H

#include "pico/time.h"
#include "utils/double-link-list.h"

/**
 * A FiberQueue is a circular list of Fibers.
 *
 * Each retrieval removes the head Fiber from the Queue.
 *
 * When a Fiber is returned, it is returned to the end of the Queue
 */
/**
 * How many list nodes the queue allocates at a time when it runs out of
 * spare ones.
 */
#define FIBER_QUEUE_NODES_PER_CHUNK 5

/**
 * A block of list nodes allocated with a single malloc. The queue keeps every
 * chunk it allocates, chained through `next`, until the queue is destroyed.
 */
typedef struct FiberQueueNodeChunk
{
    struct FiberQueueNodeChunk *next;
    Node nodes[FIBER_QUEUE_NODES_PER_CHUNK];
} FiberQueueNodeChunk;

typedef struct FiberQueue
{
    DoublyLinkedList *list;

    /**
     * Nodes that aren't holding a Fiber, ready for the next addFiber().
     * They form a singly linked stack through each node's `next` pointer.
     */
    Node *spareNodes;

    /** Every chunk of nodes the queue has allocated, so they can be freed. */
    FiberQueueNodeChunk *chunks;

} FiberQueue;

/**
 * A FiberHandler is a function that takes a Fiber and does something with it
 *
 * If it returns a Fiber, it means keep the Fiber on the queue.
 * If it returns NULL, it means drop the Fiber from the Queue
 */
typedef struct Fiber *(*FiberHandler)(struct Fiber *const fiber);

/**
 * A Fiber contains a pointer to a handler function and a pointer to state.
 *
 * The handler function defines the "type" of the Fiber, i.e. the work it represents
 * It receives a pointer to the Fiber and is able to cast the `state` value to the appropriate type.
 */
typedef struct Fiber
{
    FiberHandler handler;
    /**
     * This helps repeating fibers know when they were last added to a queue
     * which helps with periodic actions
     */
    absolute_time_t added_to_queue;
    void *state;

} Fiber;

FiberQueue *createFiberQueue();
void destroyFiberQueue(FiberQueue *const queue);
Fiber *createFiber(FiberHandler const handler, void *const initialState);
Fiber *addFiber(FiberQueue *const queue, Fiber *const fiber);
Fiber *getFiber(FiberQueue *const queue);

#endif