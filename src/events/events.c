#include "events.h"
#include "utils/double-link-list.h"
#include "utils/queue.h"
#include <stdlib.h>
#include <stdint.h>
#include "../fiber_queue.h"
#include "pico/stdlib.h"

#define EVENT_COUNT 32

DoublyLinkedList *handlers[EVENT_COUNT];
Queue *events[EVENT_COUNT];

uint32_t EVENTS_FIRED = 0;
uint32_t EVENTS_HANDLED = 0;

int lsb_set(uint32_t word)
{
    int index = -1;
    if (word != 0)
    {
        index = 0;
        while ((word & 1u) == 0)
        {
            word >>= 1u;
            index++;
        }
    }
    return index;
}

uint32_t set_bit(uint32_t word, uint8_t bit_index)
{
    return word | UINT32_C(1) << bit_index;
}

uint32_t clear_bit(uint32_t word, uint8_t bit_index)
{
    return word & ~(UINT32_C(1) << bit_index);
}

void eventsInit()
{
    for (size_t i = 0; i < EVENT_COUNT; i++)
    {
        handlers[i] = createDLList();
        events[i] = createQueue();
    }
}

void eventsTeardown()
{
    EVENTS_FIRED = 0;
    EVENTS_HANDLED = 0;
    for (size_t i = 0; i < EVENT_COUNT; i++)
    {
        while (handlers[i]->head != NULL)
        {
            Node *node = removeNode(handlers[i], handlers[i]->head);
            free(node);
        }
        free(handlers[i]);

        for (QueueNode *n = dequeue(events[i]); n != NULL; n = dequeue(events[i]))
        {
            if (n->data)
            {
                free(n->data);
            }
            free(n);
        }
        free(events[i]);
    }
}

void on(EventType type, EventHandler handler)
{
    hard_assert(type < EVENT_COUNT);
    hard_assert(handler != NULL);

    DoublyLinkedList *handlerList = handlers[type];
    hard_assert(handlerList != NULL); // NULL until eventsInit() has run

    addNodeToTail(handlerList, createNode(handler));
}

void fire(Event event)
{
    EventType type = event.type;
    hard_assert(type < EVENT_COUNT);

    Queue *eventList = events[type];
    hard_assert(eventList != NULL); // NULL until eventsInit() has run

    Event *_event = malloc(sizeof(Event));
    hard_assert(_event != NULL);
    *_event = event;
    enqueue(eventList, createQueueNode(_event));

    EVENTS_FIRED = set_bit(EVENTS_FIRED, type);
}

Fiber *eventsFiber(Fiber *const fiber)
{
    if (EVENTS_FIRED == 0)
    {
        return fiber;
    }
    hard_assert(fiber != NULL);

    int fired_event = lsb_set(EVENTS_FIRED & ~EVENTS_HANDLED);
    if (fired_event < 0)
    {
        EVENTS_HANDLED = 0;
        fired_event = lsb_set(EVENTS_FIRED);
    }
    hard_assert(fired_event >= 0);

    Queue *eventList = events[fired_event];
    Event *event = NULL;

    QueueNode *node = dequeue(eventList);
    if (node != NULL && node->data != NULL)
    {
        event = node->data;
        free(node);
    }
    else
    {
        EVENTS_FIRED = clear_bit(EVENTS_FIRED, fired_event);
    }
    if (event)
    {
        for (Node *handlerNode = handlers[fired_event]->head; handlerNode != NULL; handlerNode = handlerNode->next)
        {
            EventHandler handler = handlerNode->data;
            handler(event);
        }
        free(event);
        EVENTS_HANDLED = set_bit(EVENTS_HANDLED, fired_event);
    }
    return fiber;
}