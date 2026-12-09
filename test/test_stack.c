#include <stddef.h>
#include <stdlib.h>

#include <cmocka.h>

#include "utils/stack.h"

/*
 * Behaviour these tests assume, where the header leaves it open:
 *  - createStack() returns a malloc'd, empty stack (head NULL), which the
 *    caller releases with free().
 *  - The caller owns the nodes. push() sets the node's next link, overwriting
 *    whatever it held, and never touches node->data.
 *  - push() returns the node it was given; pop() returns the node that was on
 *    top, or NULL if the stack is empty.
 *  - Passing a NULL stack or node does nothing and returns NULL.
 */

/* Each test gets a fresh stack from createStack() in *state. */
static int create_stack(void **state)
{
    *state = createStack();
    return *state == NULL ? -1 : 0;
}

static int free_stack(void **state)
{
    free(*state);
    *state = NULL;
    return 0;
}

/*
 * Checks that the stack holds exactly the expected nodes, top first, and that
 * the chain of next links ends in NULL. Failures are reported at the line of
 * the ASSERT_STACK call.
 */
static void assert_stack_is(const Stack *s, StackNode *const expected[], size_t count,
                            const char *file, int line)
{
    _assert_ptr_not_equal_msg(s, NULL, file, line, "stack is NULL");
    _assert_ptr_equal_msg(expected[0], s->head, file, line, "wrong top of stack");

    const StackNode *node = s->head;
    for (size_t i = 0; i < count; i++)
    {
        _assert_ptr_equal_msg(expected[i], node, file, line, "walking down: wrong node");
        node = node->next;
    }
    _assert_ptr_equal_msg(node, NULL, file, line, "walking down: stack is deeper than expected");
}

/* ASSERT_STACK(stack, top, ..., bottom) */
#define ASSERT_STACK(s, ...)                                                                         \
    do                                                                                               \
    {                                                                                                \
        StackNode *const expected_[] = {__VA_ARGS__};                                                \
        assert_stack_is((s), expected_, sizeof expected_ / sizeof expected_[0], __FILE__, __LINE__); \
    } while (0)

#define ASSERT_STACK_EMPTY(s)                                         \
    do                                                                \
    {                                                                 \
        assert_ptr_not_equal_msg((s), NULL, "stack is NULL");         \
        assert_ptr_equal_msg((s)->head, NULL, "head should be NULL"); \
    } while (0)

/* ---- createStack ----------------------------------------------------- */

static void test_create_returns_empty_stack(void **state)
{
    Stack *stack = *state;

    ASSERT_STACK_EMPTY(stack);
}

static void test_create_returns_distinct_stacks(void **state)
{
    Stack *stack = *state;
    Stack *other = createStack();

    assert_non_null(other);
    assert_ptr_not_equal(stack, other);
    free(other);
}

/* ---- push ------------------------------------------------------------ */

static void test_push_onto_empty_stack(void **state)
{
    Stack *stack = *state;
    StackNode a = {0};

    push(stack, &a);

    ASSERT_STACK(stack, &a);
}

static void test_push_puts_newest_node_on_top(void **state)
{
    Stack *stack = *state;
    StackNode a = {0};
    StackNode b = {0};
    StackNode c = {0};

    push(stack, &a);
    push(stack, &b);
    push(stack, &c);

    ASSERT_STACK(stack, &c, &b, &a);
}

static void test_push_returns_pushed_node(void **state)
{
    Stack *stack = *state;
    StackNode a = {0};
    StackNode b = {0};

    assert_ptr_equal(&a, push(stack, &a));
    assert_ptr_equal(&b, push(stack, &b));
}

static void test_push_overwrites_stale_next_link(void **state)
{
    Stack *stack = *state;
    StackNode stale = {0};
    StackNode a = {.next = &stale};
    StackNode b = {.next = &stale};

    push(stack, &a);
    push(stack, &b);

    ASSERT_STACK(stack, &b, &a);
}

static void test_push_leaves_node_data_untouched(void **state)
{
    Stack *stack = *state;
    int first = 1;
    int second = 2;
    StackNode a = {.data = &first};
    StackNode b = {.data = &second};

    push(stack, &a);
    push(stack, &b);

    assert_ptr_equal(&first, a.data);
    assert_ptr_equal(&second, b.data);
}

/* ---- pop ------------------------------------------------------------- */

static void test_pop_empty_stack_returns_null(void **state)
{
    Stack *stack = *state;

    assert_null(pop(stack));

    ASSERT_STACK_EMPTY(stack);
}

static void test_pop_empty_stack_repeatedly_returns_null(void **state)
{
    Stack *stack = *state;

    assert_null(pop(stack));
    assert_null(pop(stack));
    assert_null(pop(stack));

    ASSERT_STACK_EMPTY(stack);
}

static void test_pop_only_node_empties_stack(void **state)
{
    Stack *stack = *state;
    StackNode a = {0};
    push(stack, &a);

    assert_ptr_equal(&a, pop(stack));

    ASSERT_STACK_EMPTY(stack);
}

static void test_pop_returns_top_and_leaves_rest(void **state)
{
    Stack *stack = *state;
    StackNode a = {0};
    StackNode b = {0};
    StackNode c = {0};
    push(stack, &a);
    push(stack, &b);
    push(stack, &c);

    assert_ptr_equal(&c, pop(stack));

    ASSERT_STACK(stack, &b, &a);
}

static void test_pop_is_last_in_first_out(void **state)
{
    Stack *stack = *state;
    StackNode a = {0};
    StackNode b = {0};
    StackNode c = {0};
    push(stack, &a);
    push(stack, &b);
    push(stack, &c);

    assert_ptr_equal(&c, pop(stack));
    assert_ptr_equal(&b, pop(stack));
    assert_ptr_equal(&a, pop(stack));
    assert_null(pop(stack));

    ASSERT_STACK_EMPTY(stack);
}

static void test_pop_leaves_node_data_untouched(void **state)
{
    Stack *stack = *state;
    int value = 42;
    StackNode a = {.data = &value};
    push(stack, &a);

    StackNode *popped = pop(stack);

    assert_ptr_equal(&value, popped->data);
}

/* ---- push and pop together ------------------------------------------- */

static void test_interleaved_push_and_pop(void **state)
{
    Stack *stack = *state;
    StackNode a = {0};
    StackNode b = {0};
    StackNode c = {0};
    StackNode d = {0};

    push(stack, &a);
    push(stack, &b);
    assert_ptr_equal(&b, pop(stack));
    push(stack, &c);
    push(stack, &d);
    assert_ptr_equal(&d, pop(stack));

    ASSERT_STACK(stack, &c, &a);
}

static void test_stack_is_usable_after_being_emptied(void **state)
{
    Stack *stack = *state;
    StackNode a = {0};
    StackNode b = {0};
    push(stack, &a);
    pop(stack);

    push(stack, &b);
    push(stack, &a);

    ASSERT_STACK(stack, &a, &b);
}

static void test_popped_node_can_be_pushed_again(void **state)
{
    Stack *stack = *state;
    StackNode a = {0};
    StackNode b = {0};
    StackNode c = {0};
    push(stack, &a);
    push(stack, &b);
    push(stack, &c);

    StackNode *top = pop(stack);
    pop(stack);
    push(stack, top);

    ASSERT_STACK(stack, &c, &a);
}

static void test_node_can_move_between_stacks(void **state)
{
    Stack *stack = *state;
    Stack *other = createStack();
    StackNode a = {0};
    StackNode b = {0};
    push(stack, &a);
    push(stack, &b);

    push(other, pop(stack));

    ASSERT_STACK(stack, &a);
    ASSERT_STACK(other, &b);
    free(other);
}

static void test_reversing_through_a_second_stack(void **state)
{
    Stack *stack = *state;
    Stack *other = createStack();
    StackNode a = {0};
    StackNode b = {0};
    StackNode c = {0};
    push(stack, &a);
    push(stack, &b);
    push(stack, &c);

    StackNode *node;
    while ((node = pop(stack)) != NULL)
    {
        push(other, node);
    }

    ASSERT_STACK_EMPTY(stack);
    ASSERT_STACK(other, &a, &b, &c);
    free(other);
}

static void test_many_nodes_come_back_in_reverse_order(void **state)
{
    enum
    {
        COUNT = 100
    };
    Stack *stack = *state;
    StackNode nodes[COUNT] = {0};

    for (size_t i = 0; i < COUNT; i++)
    {
        assert_ptr_equal(&nodes[i], push(stack, &nodes[i]));
    }
    for (size_t i = COUNT; i-- > 0;)
    {
        assert_ptr_equal(&nodes[i], pop(stack));
    }

    ASSERT_STACK_EMPTY(stack);
}

/* ---- NULL arguments -------------------------------------------------- */

static void test_push_null_node_returns_null_and_leaves_stack_unchanged(void **state)
{
    Stack *stack = *state;
    StackNode a = {0};
    push(stack, &a);

    assert_null(push(stack, NULL));

    ASSERT_STACK(stack, &a);
}

static void test_push_null_node_onto_empty_stack(void **state)
{
    Stack *stack = *state;

    assert_null(push(stack, NULL));

    ASSERT_STACK_EMPTY(stack);
}

static void test_push_with_null_stack_returns_null_and_leaves_node_untouched(void **state)
{
    (void)state;
    StackNode stale = {0};
    int value = 7;
    StackNode a = {.next = &stale, .data = &value};

    assert_null(push(NULL, &a));

    assert_ptr_equal(&stale, a.next);
    assert_ptr_equal(&value, a.data);
}

static void test_pop_with_null_stack_returns_null(void **state)
{
    (void)state;

    assert_null(pop(NULL));
}

#define STACK_TEST(f) cmocka_unit_test_setup_teardown(f, create_stack, free_stack)

int main(void)
{
    const struct CMUnitTest tests[] = {
        STACK_TEST(test_create_returns_empty_stack),
        STACK_TEST(test_create_returns_distinct_stacks),

        STACK_TEST(test_push_onto_empty_stack),
        STACK_TEST(test_push_puts_newest_node_on_top),
        STACK_TEST(test_push_returns_pushed_node),
        STACK_TEST(test_push_overwrites_stale_next_link),
        STACK_TEST(test_push_leaves_node_data_untouched),

        STACK_TEST(test_pop_empty_stack_returns_null),
        STACK_TEST(test_pop_empty_stack_repeatedly_returns_null),
        STACK_TEST(test_pop_only_node_empties_stack),
        STACK_TEST(test_pop_returns_top_and_leaves_rest),
        STACK_TEST(test_pop_is_last_in_first_out),
        STACK_TEST(test_pop_leaves_node_data_untouched),

        STACK_TEST(test_interleaved_push_and_pop),
        STACK_TEST(test_stack_is_usable_after_being_emptied),
        STACK_TEST(test_popped_node_can_be_pushed_again),
        STACK_TEST(test_node_can_move_between_stacks),
        STACK_TEST(test_reversing_through_a_second_stack),
        STACK_TEST(test_many_nodes_come_back_in_reverse_order),

        STACK_TEST(test_push_null_node_returns_null_and_leaves_stack_unchanged),
        STACK_TEST(test_push_null_node_onto_empty_stack),
        STACK_TEST(test_push_with_null_stack_returns_null_and_leaves_node_untouched),
        STACK_TEST(test_pop_with_null_stack_returns_null),
    };

    return cmocka_run_group_tests(tests, NULL, NULL);
}
