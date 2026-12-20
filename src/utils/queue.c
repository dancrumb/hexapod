#include <stdlib.h>
#include "pico/stdlib.h"

#include "queue.h"

/**
 * @brief Creates a new, empty Queue
 *
 * @returns A pointer to the new Queue, which the caller releases with free()
 */
Queue *createQueue(void)
{
    Queue *queue = malloc(sizeof(Queue));
    hard_assert(queue != NULL);

    queue->head = NULL;
    queue->tail = NULL;

    return queue;
}

QueueNode *createQueueNode(void *data)
{
    QueueNode *node = malloc(sizeof(QueueNode));
    hard_assert(node != NULL);

    node->data = data;
    node->next = NULL;

    return node;
}

/**
 * @brief Adds a node to the tail of the queue
 *
 * Overwrites node->next; never touches node->data.
 *
 * @param queue The Queue to add the node to
 * @param node The node to add
 *
 * @returns The added node, or NULL if the queue or node is NULL
 */
QueueNode *enqueue(Queue *const queue, QueueNode *const node)
{
    if (queue == NULL || node == NULL)
    {
        return NULL;
    }

    node->next = NULL;

    if (queue->tail == NULL)
    {
        queue->head = node;
    }
    else
    {
        queue->tail->next = node;
    }
    queue->tail = node;

    return node;
}

/**
 * @brief Removes the node at the head of the queue
 *
 * The removed node's next link is set to NULL, so it can be reused straight
 * away.
 *
 * @param queue The Queue to remove from
 *
 * @returns The removed node, or NULL if the queue is NULL or empty
 */
QueueNode *dequeue(Queue *const queue)
{
    if (queue == NULL)
    {
        return NULL;
    }

    QueueNode *head = queue->head;
    if (head == NULL)
    {
        return NULL;
    }

    queue->head = head->next;
    if (queue->head == NULL)
    {
        queue->tail = NULL;
    }
    head->next = NULL;

    return head;
}

/**
 * @brief Puts a node back at the head of the queue, where dequeue() took it from
 *
 * The next dequeue() returns this node. Use it to undo a dequeue() when the
 * node can't be dealt with yet, without moving it behind the rest of the queue.
 *
 * Overwrites node->next; never touches node->data.
 *
 * @param queue The Queue to put the node back on
 * @param node The node to put back
 *
 * @returns The node, or NULL if the queue or node is NULL
 */
QueueNode *requeue(Queue *const queue, QueueNode *const node)
{
    if (queue == NULL || node == NULL)
    {
        return NULL;
    }

    node->next = queue->head;
    queue->head = node;
    if (queue->tail == NULL)
    {
        queue->tail = node;
    }

    return node;
}
