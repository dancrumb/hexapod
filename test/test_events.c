#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include <cmocka.h>

#include "events/events.h"

/*
 * Behaviour these tests assume, where the header leaves it open:
 *  - fire() copies the event it's given and queues the copy. Handlers only run
 *    when eventsFiber() does.
 *  - Each pass of eventsFiber() dispatches at most one event, to every handler
 *    for its type in the order they were registered, then frees the copy.
 *  - Types with events waiting take turns, lowest first, so a busy type can't
 *    starve the others. Events of one type are dispatched in the order fired.
 *  - A pass may dispatch nothing even though events are waiting (it's how a
 *    type's queue is found to be empty), so tests run more passes than there
 *    are events instead of relying on an exact number.
 *  - An event whose type has no handlers is discarded.
 *  - eventsFiber() always returns its fiber, so it stays on the fiber queue.
 *  - Types from 0 to 31 are valid. Others, and a NULL handler, fail an assert.
 */

#define TYPE_COUNT 32
#define LAST_TYPE (TYPE_COUNT - 1)

/* ---- fixtures and helpers -------------------------------------------- */

/*
 * Internal to events.c. eventsTeardown() resets them, but a test that fails
 * never gets that far, so set_up() does too. Otherwise the next test could fail
 * as well.
 */
extern uint32_t EVENTS_FIRED;
extern uint32_t EVENTS_HANDLED;

/* One call to a handler: which handler it was, and the type it was given. */
typedef struct
{
    char handler;
    int type;
} Call;

#define MAX_CALLS 64

static Call calls[MAX_CALLS];
static size_t callCount;
static int refiresLeft;

static Fiber fiber;

/*
 * Each test calls eventsInit() and eventsTeardown() itself, instead of leaving
 * them to cmocka's setup and teardown. cmocka checks for leaks as soon as the
 * test returns, so this way the check covers everything events.c allocates.
 */
static int set_up(void **state)
{
    (void)state;
    callCount = 0;
    refiresLeft = 0;
    EVENTS_FIRED = 0;
    EVENTS_HANDLED = 0;
    return 0;
}

static void record(char handler, const Event *event)
{
    assert_non_null(event);
    assert_true(callCount < MAX_CALLS);
    calls[callCount++] = (Call){.handler = handler, .type = (int)event->type};
}

static void fire_type(int type)
{
    fire((Event){.type = (EventType)type});
}

static void handler_a(Event *const event)
{
    record('a', event);
}

static void handler_b(Event *const event)
{
    record('b', event);
}

static void handler_c(Event *const event)
{
    record('c', event);
}

/* Fires its own type again, as many times as refiresLeft allows. */
static void refiring_handler(Event *const event)
{
    record('r', event);
    if (refiresLeft > 0)
    {
        refiresLeft--;
        fire_type((int)event->type);
    }
}

static void run_passes(int passes)
{
    for (int i = 0; i < passes; i++)
    {
        assert_ptr_equal(&fiber, eventsFiber(&fiber));
    }
}

/* Failures are reported at the line of the ASSERT_CALLS call. */
static void assert_calls_are(const Call expected[], size_t count, const char *file, int line)
{
    _assert_int_equal(count, callCount, file, line);
    for (size_t i = 0; i < count; i++)
    {
        _assert_int_equal(expected[i].handler, calls[i].handler, file, line);
        _assert_int_equal(expected[i].type, calls[i].type, file, line);
    }
}

/* ASSERT_CALLS({handler, type}, ...), first call first */
#define ASSERT_CALLS(...)                                                                     \
    do                                                                                        \
    {                                                                                         \
        const Call expected_[] = {__VA_ARGS__};                                               \
        assert_calls_are(expected_, sizeof expected_ / sizeof expected_[0], __FILE__, __LINE__); \
    } while (0)

#define ASSERT_NO_CALLS() assert_int_equal(0, callCount)

/* ---- dispatching one event ------------------------------------------- */

static void test_nothing_fired_calls_no_handlers(void **state)
{
    (void)state;
    eventsInit();
    on(0, handler_a);

    run_passes(3);

    ASSERT_NO_CALLS();

    eventsTeardown();
}

static void test_fire_does_not_call_handlers_itself(void **state)
{
    (void)state;
    eventsInit();
    on(0, handler_a);

    fire_type(0);

    ASSERT_NO_CALLS();

    eventsTeardown();
}

static void test_event_reaches_its_handler(void **state)
{
    (void)state;
    eventsInit();
    on(4, handler_a);
    fire_type(4);

    run_passes(1);

    ASSERT_CALLS({'a', 4});

    eventsTeardown();
}

/* The pass that finds the queue empty must not call handlers without an event. */
static void test_event_is_only_dispatched_once(void **state)
{
    (void)state;
    eventsInit();
    on(0, handler_a);
    fire_type(0);

    run_passes(5);

    ASSERT_CALLS({'a', 0});

    eventsTeardown();
}

static void test_handlers_are_called_in_registration_order(void **state)
{
    (void)state;
    eventsInit();
    on(2, handler_b);
    on(2, handler_c);
    on(2, handler_a);
    fire_type(2);

    run_passes(1);

    ASSERT_CALLS({'b', 2}, {'c', 2}, {'a', 2});

    eventsTeardown();
}

static void test_handlers_only_get_their_own_type(void **state)
{
    (void)state;
    eventsInit();
    on(1, handler_a);
    on(2, handler_b);
    fire_type(2);

    run_passes(3);

    ASSERT_CALLS({'b', 2});

    eventsTeardown();
}

static void test_one_handler_can_take_several_types(void **state)
{
    (void)state;
    eventsInit();
    on(1, handler_a);
    on(2, handler_a);
    fire_type(1);
    fire_type(2);

    run_passes(5);

    ASSERT_CALLS({'a', 1}, {'a', 2});

    eventsTeardown();
}

static void test_fire_copies_the_event(void **state)
{
    (void)state;
    eventsInit();
    on(3, handler_a);
    on(7, handler_b);
    Event event = {.type = (EventType)3};
    fire(event);

    event.type = (EventType)7;
    run_passes(3);

    ASSERT_CALLS({'a', 3});

    eventsTeardown();
}

/* ---- several events -------------------------------------------------- */

static void test_each_pass_dispatches_one_event(void **state)
{
    (void)state;
    eventsInit();
    on(0, handler_a);
    fire_type(0);
    fire_type(0);

    run_passes(1);
    ASSERT_CALLS({'a', 0});

    run_passes(1);
    ASSERT_CALLS({'a', 0}, {'a', 0});

    eventsTeardown();
}

static void test_every_event_of_one_type_is_dispatched(void **state)
{
    enum
    {
        COUNT = 20
    };
    (void)state;
    eventsInit();
    on(6, handler_a);
    for (int i = 0; i < COUNT; i++)
    {
        fire_type(6);
    }

    run_passes(2 * COUNT);

    assert_int_equal(COUNT, callCount);

    eventsTeardown();
}

static void test_types_take_turns(void **state)
{
    (void)state;
    eventsInit();
    on(0, handler_a);
    on(3, handler_b);
    on(5, handler_c);
    fire_type(0);
    fire_type(0);
    fire_type(0);
    fire_type(3);
    fire_type(3);
    fire_type(5);

    run_passes(20);

    ASSERT_CALLS({'a', 0}, {'b', 3}, {'c', 5}, {'a', 0}, {'b', 3}, {'a', 0});

    eventsTeardown();
}

static void test_busy_type_does_not_starve_others(void **state)
{
    (void)state;
    eventsInit();
    on(0, refiring_handler);
    on(1, handler_a);
    refiresLeft = 3;
    fire_type(0);
    fire_type(1);

    run_passes(2);

    ASSERT_CALLS({'r', 0}, {'a', 1});

    eventsTeardown();
}

static void test_events_fired_after_the_queue_empties_are_dispatched(void **state)
{
    (void)state;
    eventsInit();
    on(0, handler_a);
    fire_type(0);
    run_passes(5);

    fire_type(0);
    run_passes(5);

    ASSERT_CALLS({'a', 0}, {'a', 0});

    eventsTeardown();
}

/* ---- firing from a handler ------------------------------------------- */

static void test_event_fired_by_a_handler_waits_for_a_later_pass(void **state)
{
    (void)state;
    eventsInit();
    on(5, refiring_handler);
    refiresLeft = 1;
    fire_type(5);

    run_passes(1);
    ASSERT_CALLS({'r', 5});

    run_passes(5);
    ASSERT_CALLS({'r', 5}, {'r', 5});

    eventsTeardown();
}

/* ---- types with no handlers ------------------------------------------ */

static void test_event_without_handlers_is_discarded(void **state)
{
    (void)state;
    eventsInit();
    fire_type(0);
    run_passes(3);

    on(0, handler_a);
    run_passes(3);

    ASSERT_NO_CALLS();

    eventsTeardown();
}

static void test_event_without_handlers_does_not_block_others(void **state)
{
    (void)state;
    eventsInit();
    on(1, handler_a);
    fire_type(0);
    fire_type(1);

    run_passes(5);

    ASSERT_CALLS({'a', 1});

    eventsTeardown();
}

/* ---- limits and bad arguments ---------------------------------------- */

static void test_first_and_last_types_work(void **state)
{
    (void)state;
    eventsInit();
    on(0, handler_a);
    on(LAST_TYPE, handler_b);
    fire_type(LAST_TYPE);
    fire_type(0);

    run_passes(5);

    ASSERT_CALLS({'a', 0}, {'b', LAST_TYPE});

    eventsTeardown();
}

static void test_types_out_of_range_are_rejected(void **state)
{
    (void)state;
    eventsInit();
    expect_assert_failure(on((EventType)TYPE_COUNT, handler_a));
    expect_assert_failure(fire((Event){.type = (EventType)TYPE_COUNT}));

    eventsTeardown();
}

static void test_null_handler_is_rejected(void **state)
{
    (void)state;
    eventsInit();
    expect_assert_failure(on(0, NULL));

    eventsTeardown();
}

/* ---- eventsTeardown -------------------------------------------------- */

/* Events still waiting are freed without being dispatched. */
static void test_teardown_frees_everything(void **state)
{
    (void)state;
    eventsInit();
    on(0, handler_a);
    on(0, handler_b);
    on(LAST_TYPE, handler_c);
    fire_type(0);
    fire_type(0);
    fire_type(LAST_TYPE);
    eventsTeardown();

    ASSERT_NO_CALLS();
}

#define EVENTS_TEST(f) cmocka_unit_test_setup(f, set_up)

int main(void)
{
    const struct CMUnitTest tests[] = {
        EVENTS_TEST(test_nothing_fired_calls_no_handlers),
        EVENTS_TEST(test_fire_does_not_call_handlers_itself),
        EVENTS_TEST(test_event_reaches_its_handler),
        EVENTS_TEST(test_event_is_only_dispatched_once),
        EVENTS_TEST(test_handlers_are_called_in_registration_order),
        EVENTS_TEST(test_handlers_only_get_their_own_type),
        EVENTS_TEST(test_one_handler_can_take_several_types),
        EVENTS_TEST(test_fire_copies_the_event),

        EVENTS_TEST(test_each_pass_dispatches_one_event),
        EVENTS_TEST(test_every_event_of_one_type_is_dispatched),
        EVENTS_TEST(test_types_take_turns),
        EVENTS_TEST(test_busy_type_does_not_starve_others),
        EVENTS_TEST(test_events_fired_after_the_queue_empties_are_dispatched),

        EVENTS_TEST(test_event_fired_by_a_handler_waits_for_a_later_pass),

        EVENTS_TEST(test_event_without_handlers_is_discarded),
        EVENTS_TEST(test_event_without_handlers_does_not_block_others),

        EVENTS_TEST(test_first_and_last_types_work),
        EVENTS_TEST(test_types_out_of_range_are_rejected),
        EVENTS_TEST(test_null_handler_is_rejected),

        EVENTS_TEST(test_teardown_frees_everything),
    };

    return cmocka_run_group_tests(tests, NULL, NULL);
}
