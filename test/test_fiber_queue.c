#include <stddef.h>
#include <stdlib.h>

#include <cmocka.h>

#include "fiber_queue.h"

/*
 * Behaviour these tests assume, where the header leaves it open:
 *  - createFiberQueue() returns a malloc'd, empty queue. There is no destroy
 *    function yet, so the teardown below drains the queue and frees
 *    queue->list and the queue itself.
 *  - createFiber() returns a malloc'd Fiber holding the given handler and
 *    state, which the caller releases with free(). A NULL handler is
 *    rejected with NULL; a NULL state is fine.
 *  - The queue is first-in, first-out: getFiber() removes and returns the
 *    fiber at the head, or NULL if the queue is empty, and addFiber() puts a
 *    fiber at the tail and returns it.
 *  - The queue doesn't own fibers: it never frees them or changes their
 *    handler or state.
 *  - Any memory the queue allocates to hold a fiber is freed when the fiber
 *    is retrieved. Tests are built with UNIT_TESTING, so cmocka fails any
 *    test that leaks.
 *  - Passing a NULL queue or fiber does nothing and returns NULL.
 */

/* ---- fixtures and helpers -------------------------------------------- */

/* Each test gets a fresh queue from createFiberQueue() in *state. */
static int create_queue(void **state)
{
    *state = createFiberQueue();
    return *state == NULL ? -1 : 0;
}

static int destroy_queue(void **state)
{
    FiberQueue *queue = *state;
    if (queue != NULL)
    {
        // Only needed when a test fails partway through. The queue doesn't own
        // its fibers (tests create and free their own), so don't free them here.
        // Bounded, so a broken getFiber() can't hang the test run.
        for (int i = 0; i < 1000 && getFiber(queue) != NULL; i++)
        {
        }
        free(queue->list);
        free(queue);
    }
    *state = NULL;
    return 0;
}

static Fiber *keep(Fiber *fiber)
{
    return fiber;
}

static Fiber *drop(Fiber *fiber)
{
    (void)fiber;
    return NULL;
}

/* ---- createFiberQueue ------------------------------------------------ */

static void test_create_queue_is_empty(void **state)
{
    FiberQueue *queue = *state;

    assert_non_null(queue->list);
    assert_null(getFiber(queue));
}

static void test_create_queue_returns_distinct_queues(void **state)
{
    FiberQueue *queue = *state;
    void *other = createFiberQueue();

    assert_non_null(other);
    assert_ptr_not_equal(queue, other);
    assert_ptr_not_equal(queue->list, ((FiberQueue *)other)->list);
    destroy_queue(&other);
}

/* ---- createFiber ----------------------------------------------------- */

static void test_create_fiber_stores_handler_and_state(void **state)
{
    (void)state;
    int value = 7;

    Fiber *fiber = createFiber(keep, &value);

    assert_non_null(fiber);
    assert_ptr_equal(keep, fiber->handler);
    assert_ptr_equal(&value, fiber->state);
    free(fiber);
}

static void test_create_fiber_allows_null_state(void **state)
{
    (void)state;

    Fiber *fiber = createFiber(keep, NULL);

    assert_non_null(fiber);
    assert_ptr_equal(keep, fiber->handler);
    assert_null(fiber->state);
    free(fiber);
}

static void test_create_fiber_returns_distinct_fibers(void **state)
{
    (void)state;

    Fiber *first = createFiber(keep, NULL);
    Fiber *second = createFiber(keep, NULL);

    assert_non_null(first);
    assert_non_null(second);
    assert_ptr_not_equal(first, second);
    free(first);
    free(second);
}

static void test_create_fiber_with_null_handler_returns_null(void **state)
{
    (void)state;
    int value = 7;

    assert_null(createFiber(NULL, &value));
}

/* ---- addFiber / getFiber --------------------------------------------- */

static void test_get_from_empty_queue_returns_null(void **state)
{
    FiberQueue *queue = *state;

    assert_null(getFiber(queue));
    assert_null(getFiber(queue));
}

static void test_add_returns_added_fiber(void **state)
{
    FiberQueue *queue = *state;
    Fiber a = {.handler = keep};

    assert_ptr_equal(&a, addFiber(queue, &a));

    // Take it back out: cmocka checks for leaks as soon as the test returns,
    // before teardown, so a test must not leave fibers in the queue.
    assert_ptr_equal(&a, getFiber(queue));
}

static void test_get_returns_added_fiber_and_empties_queue(void **state)
{
    FiberQueue *queue = *state;
    Fiber a = {.handler = keep};
    addFiber(queue, &a);

    assert_ptr_equal(&a, getFiber(queue));
    assert_null(getFiber(queue));
}

static void test_fibers_come_out_in_the_order_added(void **state)
{
    FiberQueue *queue = *state;
    Fiber a = {.handler = keep};
    Fiber b = {.handler = keep};
    Fiber c = {.handler = keep};
    addFiber(queue, &a);
    addFiber(queue, &b);
    addFiber(queue, &c);

    assert_ptr_equal(&a, getFiber(queue));
    assert_ptr_equal(&b, getFiber(queue));
    assert_ptr_equal(&c, getFiber(queue));
    assert_null(getFiber(queue));
}

static void test_interleaved_adds_and_gets(void **state)
{
    FiberQueue *queue = *state;
    Fiber a = {.handler = keep};
    Fiber b = {.handler = keep};
    Fiber c = {.handler = keep};

    addFiber(queue, &a);
    addFiber(queue, &b);
    assert_ptr_equal(&a, getFiber(queue));
    addFiber(queue, &c);
    assert_ptr_equal(&b, getFiber(queue));
    assert_ptr_equal(&c, getFiber(queue));
    assert_null(getFiber(queue));
}

static void test_returned_fiber_goes_to_the_end_of_the_queue(void **state)
{
    FiberQueue *queue = *state;
    Fiber a = {.handler = keep};
    Fiber b = {.handler = keep};
    Fiber c = {.handler = keep};
    addFiber(queue, &a);
    addFiber(queue, &b);
    addFiber(queue, &c);

    addFiber(queue, getFiber(queue));

    assert_ptr_equal(&b, getFiber(queue));
    assert_ptr_equal(&c, getFiber(queue));
    assert_ptr_equal(&a, getFiber(queue));
    assert_null(getFiber(queue));
}

static void test_queue_leaves_handler_and_state_untouched(void **state)
{
    FiberQueue *queue = *state;
    int value = 7;
    Fiber a = {.handler = keep, .state = &value};

    addFiber(queue, &a);
    Fiber *got = getFiber(queue);

    assert_ptr_equal(&a, got);
    assert_ptr_equal(keep, got->handler);
    assert_ptr_equal(&value, got->state);
    assert_int_equal(7, value);
}

static void test_queue_is_usable_after_being_emptied(void **state)
{
    FiberQueue *queue = *state;
    Fiber a = {.handler = keep};
    Fiber b = {.handler = keep};
    addFiber(queue, &a);
    getFiber(queue);

    addFiber(queue, &b);
    addFiber(queue, &a);

    assert_ptr_equal(&b, getFiber(queue));
    assert_ptr_equal(&a, getFiber(queue));
    assert_null(getFiber(queue));
}

static void test_queues_are_independent(void **state)
{
    FiberQueue *queue = *state;
    void *other_state = createFiberQueue();
    FiberQueue *other = other_state;
    Fiber a = {.handler = keep};
    Fiber b = {.handler = keep};

    addFiber(queue, &a);
    addFiber(other, &b);

    assert_ptr_equal(&a, getFiber(queue));
    assert_null(getFiber(queue));
    assert_ptr_equal(&b, getFiber(other));
    assert_null(getFiber(other));
    destroy_queue(&other_state);
}

static void test_fibers_from_create_fiber_can_be_queued(void **state)
{
    FiberQueue *queue = *state;
    Fiber *a = createFiber(keep, NULL);
    Fiber *b = createFiber(drop, NULL);

    addFiber(queue, a);
    addFiber(queue, b);

    assert_ptr_equal(a, getFiber(queue));
    assert_ptr_equal(b, getFiber(queue));
    free(a);
    free(b);
}

/* ---- NULL arguments -------------------------------------------------- */

static void test_add_null_fiber_returns_null_and_leaves_queue_unchanged(void **state)
{
    FiberQueue *queue = *state;
    Fiber a = {.handler = keep};
    addFiber(queue, &a);

    assert_null(addFiber(queue, NULL));

    assert_ptr_equal(&a, getFiber(queue));
    assert_null(getFiber(queue));
}

static void test_add_to_null_queue_returns_null(void **state)
{
    (void)state;
    Fiber a = {.handler = keep};

    assert_null(addFiber(NULL, &a));
}

static void test_get_from_null_queue_returns_null(void **state)
{
    (void)state;

    assert_null(getFiber(NULL));
}

/* ---- the scheduling pattern the header describes ---------------------- */

/*
 * A fiber that records each run in a shared log and asks to stay queued
 * until it has run `runs` times.
 */
typedef struct
{
    char name;
    int runs;
} CountdownState;

static char run_log[32];
static size_t run_log_length;

static Fiber *countdown(Fiber *fiber)
{
    CountdownState *countdown_state = fiber->state;
    if (run_log_length < sizeof run_log - 1)
    {
        run_log[run_log_length++] = countdown_state->name;
    }
    countdown_state->runs--;
    return countdown_state->runs > 0 ? fiber : NULL;
}

/*
 * The loop a scheduler would run: take the next fiber, run it, and put it
 * back on the end of the queue if its handler returns it.
 */
static void run_until_empty(FiberQueue *queue)
{
    run_log_length = 0;
    Fiber *fiber;
    for (int steps = 0; steps < 100 && (fiber = getFiber(queue)) != NULL; steps++)
    {
        if (fiber->handler(fiber) != NULL)
        {
            addFiber(queue, fiber);
        }
    }
    run_log[run_log_length] = '\0';
}

static void test_fibers_take_turns_until_they_finish(void **state)
{
    FiberQueue *queue = *state;
    CountdownState a_state = {.name = 'A', .runs = 2};
    CountdownState b_state = {.name = 'B', .runs = 1};
    CountdownState c_state = {.name = 'C', .runs = 3};
    Fiber *a = createFiber(countdown, &a_state);
    Fiber *b = createFiber(countdown, &b_state);
    Fiber *c = createFiber(countdown, &c_state);
    addFiber(queue, a);
    addFiber(queue, b);
    addFiber(queue, c);

    run_until_empty(queue);

    assert_string_equal("ABCACC", run_log);
    assert_null(getFiber(queue));
    free(a);
    free(b);
    free(c);
}

static void test_fiber_that_finishes_at_once_runs_once(void **state)
{
    FiberQueue *queue = *state;
    CountdownState a_state = {.name = 'A', .runs = 1};
    Fiber *a = createFiber(countdown, &a_state);
    addFiber(queue, a);

    run_until_empty(queue);

    assert_string_equal("A", run_log);
    assert_null(getFiber(queue));
    free(a);
}

#define QUEUE_TEST(f) cmocka_unit_test_setup_teardown(f, create_queue, destroy_queue)

int main(void)
{
    const struct CMUnitTest tests[] = {
        QUEUE_TEST(test_create_queue_is_empty),
        QUEUE_TEST(test_create_queue_returns_distinct_queues),

        QUEUE_TEST(test_create_fiber_stores_handler_and_state),
        QUEUE_TEST(test_create_fiber_allows_null_state),
        QUEUE_TEST(test_create_fiber_returns_distinct_fibers),
        QUEUE_TEST(test_create_fiber_with_null_handler_returns_null),

        QUEUE_TEST(test_get_from_empty_queue_returns_null),
        QUEUE_TEST(test_add_returns_added_fiber),
        QUEUE_TEST(test_get_returns_added_fiber_and_empties_queue),
        QUEUE_TEST(test_fibers_come_out_in_the_order_added),
        QUEUE_TEST(test_interleaved_adds_and_gets),
        QUEUE_TEST(test_returned_fiber_goes_to_the_end_of_the_queue),
        QUEUE_TEST(test_queue_leaves_handler_and_state_untouched),
        QUEUE_TEST(test_queue_is_usable_after_being_emptied),
        QUEUE_TEST(test_queues_are_independent),
        QUEUE_TEST(test_fibers_from_create_fiber_can_be_queued),

        QUEUE_TEST(test_add_null_fiber_returns_null_and_leaves_queue_unchanged),
        QUEUE_TEST(test_add_to_null_queue_returns_null),
        QUEUE_TEST(test_get_from_null_queue_returns_null),

        QUEUE_TEST(test_fibers_take_turns_until_they_finish),
        QUEUE_TEST(test_fiber_that_finishes_at_once_runs_once),
    };

    return cmocka_run_group_tests(tests, NULL, NULL);
}
