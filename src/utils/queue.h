#ifndef QUEUE_H

#define QUEUE_H

/**
 * A QueueNode is one entry in a Queue.
 *
 * The caller owns the nodes: the Queue only links them together, so a node
 * must not be on more than one Queue (or on the same Queue twice) at a time.
 */
typedef struct QueueNode
{
    struct QueueNode *next;
    void *data;
} QueueNode;

/**
 * A Queue is a first-in, first-out list of QueueNodes.
 *
 * Nodes are added at the tail and removed from the head, both in constant
 * time. A dequeued node can also be put back at the head with requeue(). An
 * empty Queue has head and tail both NULL.
 */
typedef struct
{
    QueueNode *head;
    QueueNode *tail;
} Queue;

Queue *createQueue(void);
QueueNode *createQueueNode(void *data);
QueueNode *enqueue(Queue *const queue, QueueNode *const node);
QueueNode *dequeue(Queue *const queue);
QueueNode *requeue(Queue *const queue, QueueNode *const node);

#endif
