#include <stddef.h>
#include <stdlib.h>

#include <cmocka.h>

#include "utils/queue.h"

/*
 * Behaviour these tests assume (documented in utils/queue.h / utils/queue.c):
 *  - createQueue() returns a malloc'd, empty queue (head and tail NULL),
 *    which the caller releases with free().
 *  - The caller owns the nodes. enqueue() sets the node's next link to NULL,
 *    overwriting whatever it held, and never touches node->data.
 *  - enqueue() returns the node it was given; dequeue() returns the node that
 *    was at the head, or NULL if the queue is empty.
 *  - dequeue() sets the removed node's next link to NULL.
 *  - requeue() puts a node at the head, so the next dequeue() returns it. It
 *    sets the node's next link to the old head and never touches node->data.
 *  - Passing a NULL queue or node does nothing and returns NULL.
 */

/* Each test gets a fresh queue from createQueue() in *state. */
static int create_queue(void **state)
{
    *state = createQueue();
    return *state == NULL ? -1 : 0;
}

static int free_queue(void **state)
{
    free(*state);
    *state = NULL;
    return 0;
}

/*
 * Checks that the queue holds exactly the expected nodes, head first, that
 * the chain of next links ends in NULL, and that tail points at the last
 * node. Failures are reported at the line of the ASSERT_QUEUE call.
 */
static void assert_queue_is(const Queue *q, QueueNode *const expected[], size_t count,
                            const char *file, int line)
{
    _assert_ptr_not_equal_msg(q, NULL, file, line, "queue is NULL");
    _assert_ptr_equal_msg(expected[0], q->head, file, line, "wrong head");
    _assert_ptr_equal_msg(expected[count - 1], q->tail, file, line, "wrong tail");
    _assert_ptr_equal_msg(q->tail->next, NULL, file, line, "tail->next should be NULL");

    const QueueNode *node = q->head;
    for (size_t i = 0; i < count; i++)
    {
        _assert_ptr_equal_msg(expected[i], node, file, line, "walking from head: wrong node");
        node = node->next;
    }
    _assert_ptr_equal_msg(node, NULL, file, line, "walking from head: queue is longer than expected");
}

/* ASSERT_QUEUE(queue, head, ..., tail) */
#define ASSERT_QUEUE(q, ...)                                                                         \
    do                                                                                               \
    {                                                                                                \
        QueueNode *const expected_[] = {__VA_ARGS__};                                                \
        assert_queue_is((q), expected_, sizeof expected_ / sizeof expected_[0], __FILE__, __LINE__); \
    } while (0)

#define ASSERT_QUEUE_EMPTY(q)                                         \
    do                                                                \
    {                                                                 \
        assert_ptr_not_equal_msg((q), NULL, "queue is NULL");         \
        assert_ptr_equal_msg((q)->head, NULL, "head should be NULL"); \
        assert_ptr_equal_msg((q)->tail, NULL, "tail should be NULL"); \
    } while (0)

/* ---- createQueue ----------------------------------------------------- */

static void test_create_returns_empty_queue(void **state)
{
    Queue *queue = *state;

    ASSERT_QUEUE_EMPTY(queue);
}

static void test_create_returns_distinct_queues(void **state)
{
    Queue *queue = *state;
    Queue *other = createQueue();

    assert_non_null(other);
    assert_ptr_not_equal(queue, other);
    free(other);
}

/* ---- enqueue --------------------------------------------------------- */

static void test_enqueue_onto_empty_queue(void **state)
{
    Queue *queue = *state;
    QueueNode a = {0};

    enqueue(queue, &a);

    ASSERT_QUEUE(queue, &a);
}

static void test_enqueue_appends_in_order(void **state)
{
    Queue *queue = *state;
    QueueNode a = {0};
    QueueNode b = {0};
    QueueNode c = {0};

    enqueue(queue, &a);
    enqueue(queue, &b);
    enqueue(queue, &c);

    ASSERT_QUEUE(queue, &a, &b, &c);
}

static void test_enqueue_returns_added_node(void **state)
{
    Queue *queue = *state;
    QueueNode a = {0};
    QueueNode b = {0};

    assert_ptr_equal(&a, enqueue(queue, &a));
    assert_ptr_equal(&b, enqueue(queue, &b));
}

static void test_enqueue_overwrites_stale_next_link(void **state)
{
    Queue *queue = *state;
    QueueNode stale = {0};
    QueueNode a = {.next = &stale};
    QueueNode b = {.next = &stale};

    enqueue(queue, &a);
    enqueue(queue, &b);

    ASSERT_QUEUE(queue, &a, &b);
}

static void test_enqueue_leaves_node_data_untouched(void **state)
{
    Queue *queue = *state;
    int first = 1;
    int second = 2;
    QueueNode a = {.data = &first};
    QueueNode b = {.data = &second};

    enqueue(queue, &a);
    enqueue(queue, &b);

    assert_ptr_equal(&first, a.data);
    assert_ptr_equal(&second, b.data);
}

/* ---- dequeue --------------------------------------------------------- */

static void test_dequeue_empty_queue_returns_null(void **state)
{
    Queue *queue = *state;

    assert_null(dequeue(queue));

    ASSERT_QUEUE_EMPTY(queue);
}

static void test_dequeue_empty_queue_repeatedly_returns_null(void **state)
{
    Queue *queue = *state;

    assert_null(dequeue(queue));
    assert_null(dequeue(queue));
    assert_null(dequeue(queue));

    ASSERT_QUEUE_EMPTY(queue);
}

static void test_dequeue_only_node_empties_queue(void **state)
{
    Queue *queue = *state;
    QueueNode a = {0};
    enqueue(queue, &a);

    assert_ptr_equal(&a, dequeue(queue));

    ASSERT_QUEUE_EMPTY(queue);
}

static void test_dequeue_returns_head_and_leaves_rest(void **state)
{
    Queue *queue = *state;
    QueueNode a = {0};
    QueueNode b = {0};
    QueueNode c = {0};
    enqueue(queue, &a);
    enqueue(queue, &b);
    enqueue(queue, &c);

    assert_ptr_equal(&a, dequeue(queue));

    ASSERT_QUEUE(queue, &b, &c);
}

static void test_dequeue_is_first_in_first_out(void **state)
{
    Queue *queue = *state;
    QueueNode a = {0};
    QueueNode b = {0};
    QueueNode c = {0};
    enqueue(queue, &a);
    enqueue(queue, &b);
    enqueue(queue, &c);

    assert_ptr_equal(&a, dequeue(queue));
    assert_ptr_equal(&b, dequeue(queue));
    assert_ptr_equal(&c, dequeue(queue));
    assert_null(dequeue(queue));

    ASSERT_QUEUE_EMPTY(queue);
}

static void test_dequeue_down_to_one_node_keeps_tail(void **state)
{
    Queue *queue = *state;
    QueueNode a = {0};
    QueueNode b = {0};
    enqueue(queue, &a);
    enqueue(queue, &b);

    dequeue(queue);

    ASSERT_QUEUE(queue, &b);
}

static void test_dequeued_node_is_unlinked(void **state)
{
    Queue *queue = *state;
    QueueNode a = {0};
    QueueNode b = {0};
    enqueue(queue, &a);
    enqueue(queue, &b);

    QueueNode *removed = dequeue(queue);

    assert_null(removed->next);
}

static void test_dequeue_leaves_node_data_untouched(void **state)
{
    Queue *queue = *state;
    int value = 42;
    QueueNode a = {.data = &value};
    enqueue(queue, &a);

    QueueNode *removed = dequeue(queue);

    assert_ptr_equal(&value, removed->data);
}

/* ---- enqueue and dequeue together ------------------------------------ */

static void test_interleaved_enqueue_and_dequeue(void **state)
{
    Queue *queue = *state;
    QueueNode a = {0};
    QueueNode b = {0};
    QueueNode c = {0};
    QueueNode d = {0};

    enqueue(queue, &a);
    enqueue(queue, &b);
    assert_ptr_equal(&a, dequeue(queue));
    enqueue(queue, &c);
    assert_ptr_equal(&b, dequeue(queue));
    enqueue(queue, &d);

    ASSERT_QUEUE(queue, &c, &d);
}

/*
 * Emptying the queue must reset tail too; otherwise the next enqueue would
 * link onto a node that is no longer in the queue and head would stay NULL.
 */
static void test_queue_is_usable_after_being_emptied(void **state)
{
    Queue *queue = *state;
    QueueNode a = {0};
    QueueNode b = {0};
    enqueue(queue, &a);
    dequeue(queue);

    enqueue(queue, &b);
    enqueue(queue, &a);

    ASSERT_QUEUE(queue, &b, &a);
}

/* The round-robin pattern the fiber scheduler uses: take one, put it back. */
static void test_dequeued_node_can_be_enqueued_again(void **state)
{
    Queue *queue = *state;
    QueueNode a = {0};
    QueueNode b = {0};
    QueueNode c = {0};
    enqueue(queue, &a);
    enqueue(queue, &b);
    enqueue(queue, &c);

    enqueue(queue, dequeue(queue));

    ASSERT_QUEUE(queue, &b, &c, &a);
}

static void test_rotating_a_full_cycle_restores_order(void **state)
{
    Queue *queue = *state;
    QueueNode a = {0};
    QueueNode b = {0};
    QueueNode c = {0};
    enqueue(queue, &a);
    enqueue(queue, &b);
    enqueue(queue, &c);

    for (int i = 0; i < 3; i++)
    {
        enqueue(queue, dequeue(queue));
    }

    ASSERT_QUEUE(queue, &a, &b, &c);
}

static void test_enqueueing_the_only_node_again(void **state)
{
    Queue *queue = *state;
    QueueNode a = {0};
    enqueue(queue, &a);

    enqueue(queue, dequeue(queue));

    ASSERT_QUEUE(queue, &a);
}

static void test_node_can_move_between_queues(void **state)
{
    Queue *queue = *state;
    Queue *other = createQueue();
    QueueNode a = {0};
    QueueNode b = {0};
    enqueue(queue, &a);
    enqueue(queue, &b);

    enqueue(other, dequeue(queue));

    ASSERT_QUEUE(queue, &b);
    ASSERT_QUEUE(other, &a);
    free(other);
}

static void test_draining_into_a_second_queue_preserves_order(void **state)
{
    Queue *queue = *state;
    Queue *other = createQueue();
    QueueNode a = {0};
    QueueNode b = {0};
    QueueNode c = {0};
    enqueue(queue, &a);
    enqueue(queue, &b);
    enqueue(queue, &c);

    QueueNode *node;
    while ((node = dequeue(queue)) != NULL)
    {
        enqueue(other, node);
    }

    ASSERT_QUEUE_EMPTY(queue);
    ASSERT_QUEUE(other, &a, &b, &c);
    free(other);
}

static void test_many_nodes_come_back_in_order(void **state)
{
    enum
    {
        COUNT = 100
    };
    Queue *queue = *state;
    QueueNode nodes[COUNT] = {0};

    for (size_t i = 0; i < COUNT; i++)
    {
        assert_ptr_equal(&nodes[i], enqueue(queue, &nodes[i]));
    }
    for (size_t i = 0; i < COUNT; i++)
    {
        assert_ptr_equal(&nodes[i], dequeue(queue));
    }

    ASSERT_QUEUE_EMPTY(queue);
}

/* ---- requeue --------------------------------------------------------- */

static void test_requeue_onto_empty_queue(void **state)
{
    Queue *queue = *state;
    QueueNode a = {0};

    assert_ptr_equal(&a, requeue(queue, &a));

    ASSERT_QUEUE(queue, &a);
}

static void test_requeue_puts_node_at_the_head(void **state)
{
    Queue *queue = *state;
    QueueNode a = {0};
    QueueNode b = {0};
    QueueNode c = {0};
    enqueue(queue, &b);
    enqueue(queue, &c);

    requeue(queue, &a);

    ASSERT_QUEUE(queue, &a, &b, &c);
}

static void test_requeue_undoes_dequeue(void **state)
{
    Queue *queue = *state;
    QueueNode a = {0};
    QueueNode b = {0};
    QueueNode c = {0};
    enqueue(queue, &a);
    enqueue(queue, &b);
    enqueue(queue, &c);

    requeue(queue, dequeue(queue));

    ASSERT_QUEUE(queue, &a, &b, &c);
    assert_ptr_equal(&a, dequeue(queue));
}

static void test_requeue_undoes_dequeue_of_the_only_node(void **state)
{
    Queue *queue = *state;
    QueueNode a = {0};
    enqueue(queue, &a);

    requeue(queue, dequeue(queue));

    ASSERT_QUEUE(queue, &a);
}

static void test_requeue_overwrites_stale_next_link(void **state)
{
    Queue *queue = *state;
    QueueNode stale = {0};
    QueueNode a = {.next = &stale};

    requeue(queue, &a);

    ASSERT_QUEUE(queue, &a);
}

static void test_requeue_leaves_node_data_untouched(void **state)
{
    Queue *queue = *state;
    int value = 7;
    QueueNode a = {.data = &value};

    requeue(queue, &a);

    assert_ptr_equal(&value, a.data);
    assert_int_equal(7, value);
}

static void test_enqueue_after_requeue_onto_empty_queue_goes_to_the_tail(void **state)
{
    Queue *queue = *state;
    QueueNode a = {0};
    QueueNode b = {0};

    requeue(queue, &a);
    enqueue(queue, &b);

    ASSERT_QUEUE(queue, &a, &b);
}

/* ---- NULL arguments -------------------------------------------------- */

static void test_enqueue_null_node_returns_null_and_leaves_queue_unchanged(void **state)
{
    Queue *queue = *state;
    QueueNode a = {0};
    enqueue(queue, &a);

    assert_null(enqueue(queue, NULL));

    ASSERT_QUEUE(queue, &a);
}

static void test_enqueue_null_node_onto_empty_queue(void **state)
{
    Queue *queue = *state;

    assert_null(enqueue(queue, NULL));

    ASSERT_QUEUE_EMPTY(queue);
}

static void test_enqueue_with_null_queue_returns_null_and_leaves_node_untouched(void **state)
{
    (void)state;
    QueueNode stale = {0};
    int value = 7;
    QueueNode a = {.next = &stale, .data = &value};

    assert_null(enqueue(NULL, &a));

    assert_ptr_equal(&stale, a.next);
    assert_ptr_equal(&value, a.data);
}

static void test_dequeue_with_null_queue_returns_null(void **state)
{
    (void)state;

    assert_null(dequeue(NULL));
}

static void test_requeue_null_node_returns_null_and_leaves_queue_unchanged(void **state)
{
    Queue *queue = *state;
    QueueNode a = {0};
    enqueue(queue, &a);

    assert_null(requeue(queue, NULL));

    ASSERT_QUEUE(queue, &a);
}

static void test_requeue_with_null_queue_returns_null_and_leaves_node_untouched(void **state)
{
    (void)state;
    QueueNode stale = {0};
    int value = 7;
    QueueNode a = {.next = &stale, .data = &value};

    assert_null(requeue(NULL, &a));

    assert_ptr_equal(&stale, a.next);
    assert_ptr_equal(&value, a.data);
}

#define QUEUE_TEST(f) cmocka_unit_test_setup_teardown(f, create_queue, free_queue)

int main(void)
{
    const struct CMUnitTest tests[] = {
        QUEUE_TEST(test_create_returns_empty_queue),
        QUEUE_TEST(test_create_returns_distinct_queues),

        QUEUE_TEST(test_enqueue_onto_empty_queue),
        QUEUE_TEST(test_enqueue_appends_in_order),
        QUEUE_TEST(test_enqueue_returns_added_node),
        QUEUE_TEST(test_enqueue_overwrites_stale_next_link),
        QUEUE_TEST(test_enqueue_leaves_node_data_untouched),

        QUEUE_TEST(test_dequeue_empty_queue_returns_null),
        QUEUE_TEST(test_dequeue_empty_queue_repeatedly_returns_null),
        QUEUE_TEST(test_dequeue_only_node_empties_queue),
        QUEUE_TEST(test_dequeue_returns_head_and_leaves_rest),
        QUEUE_TEST(test_dequeue_is_first_in_first_out),
        QUEUE_TEST(test_dequeue_down_to_one_node_keeps_tail),
        QUEUE_TEST(test_dequeued_node_is_unlinked),
        QUEUE_TEST(test_dequeue_leaves_node_data_untouched),

        QUEUE_TEST(test_interleaved_enqueue_and_dequeue),
        QUEUE_TEST(test_queue_is_usable_after_being_emptied),
        QUEUE_TEST(test_dequeued_node_can_be_enqueued_again),
        QUEUE_TEST(test_rotating_a_full_cycle_restores_order),
        QUEUE_TEST(test_enqueueing_the_only_node_again),
        QUEUE_TEST(test_node_can_move_between_queues),
        QUEUE_TEST(test_draining_into_a_second_queue_preserves_order),
        QUEUE_TEST(test_many_nodes_come_back_in_order),

        QUEUE_TEST(test_requeue_onto_empty_queue),
        QUEUE_TEST(test_requeue_puts_node_at_the_head),
        QUEUE_TEST(test_requeue_undoes_dequeue),
        QUEUE_TEST(test_requeue_undoes_dequeue_of_the_only_node),
        QUEUE_TEST(test_requeue_overwrites_stale_next_link),
        QUEUE_TEST(test_requeue_leaves_node_data_untouched),
        QUEUE_TEST(test_enqueue_after_requeue_onto_empty_queue_goes_to_the_tail),

        QUEUE_TEST(test_enqueue_null_node_returns_null_and_leaves_queue_unchanged),
        QUEUE_TEST(test_enqueue_null_node_onto_empty_queue),
        QUEUE_TEST(test_enqueue_with_null_queue_returns_null_and_leaves_node_untouched),
        QUEUE_TEST(test_dequeue_with_null_queue_returns_null),
        QUEUE_TEST(test_requeue_null_node_returns_null_and_leaves_queue_unchanged),
        QUEUE_TEST(test_requeue_with_null_queue_returns_null_and_leaves_node_untouched),
    };

    return cmocka_run_group_tests(tests, NULL, NULL);
}
