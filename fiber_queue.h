#ifndef FIBER_QUEUE_H
#define FIBER_QUEUE_H

#include "pico/time.h"
#include "double-link-list.h"

/**
 * A FiberQueue is a circular list of Fibers.
 *
 * Each retrieval removes the head Fiber from the Queue.
 *
 * When a Fiber is returned, it is returned to the end of the Queue
 */
typedef struct FiberQueue
{
    DoublyLinkedList *list;

} FiberQueue;

/**
 * A FiberHandler is a function that takes a Fiber and does something with it
 *
 * If it returns a Fiber, it means keep the Fiber on the queue.
 * If it returns NULL, it means drop the Fiber from the Queue
 */
typedef struct Fiber *(*FiberHandler)(struct Fiber *fiber);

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
Fiber *createFiber(FiberHandler handler, void *initialState);
Fiber *addFiber(FiberQueue *queue, Fiber *fiber);
Fiber *getFiber(FiberQueue *queue);

#endif