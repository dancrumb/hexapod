#ifndef EVENTS_H

#define EVENTS_H

#include "../fiber_queue.h"

typedef enum
{
    NumEvents,
} EventType;

typedef struct
{
    EventType type;
} Event;

typedef void (*EventHandler)(Event *const event);

void on(EventType type, EventHandler handler);
void fire(Event event);
void eventsInit();
/**
 * This is ONLY ever called in a test environment
 */
void eventsTeardown();
Fiber *eventsFiber(Fiber *const fiber);

#endif