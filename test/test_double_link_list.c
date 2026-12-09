#include <stddef.h>
#include <stdlib.h>

#include <cmocka.h>

#include "utils/double-link-list.h"

/*
 * Behaviour these tests assume, where the header leaves it open:
 *  - createDLList() returns a malloc'd, empty list (head and tail NULL),
 *    which the caller releases with free().
 *  - The caller owns the nodes. Adding a node sets its prev/next links,
 *    overwriting whatever they held, and never touches node->data.
 *  - addNodeTo*() and removeNode() return the node they were given.
 *  - removeNode() sets the removed node's prev/next to NULL, so it can be
 *    reused or added to another list.
 *  - Passing a NULL list or node does nothing and returns NULL.
 */

/* Each test gets a fresh list from createDLList() in *state. */
static int create_list(void **state)
{
    *state = createDLList();
    return *state == NULL ? -1 : 0;
}

static int free_list(void **state)
{
    free(*state);
    *state = NULL;
    return 0;
}

/*
 * Checks that the list holds exactly the expected nodes, in order, and that
 * every link agrees when walked both forwards and backwards. Failures are
 * reported at the line of the ASSERT_LIST call.
 */
static void assert_list_is(const DoublyLinkedList *l, Node *const expected[], size_t count,
                           const char *file, int line)
{
    _assert_ptr_not_equal_msg(l, NULL, file, line, "list is NULL");
    _assert_ptr_equal_msg(expected[0], l->head, file, line, "wrong head");
    _assert_ptr_equal_msg(expected[count - 1], l->tail, file, line, "wrong tail");
    _assert_ptr_equal_msg(l->head->prev, NULL, file, line, "head->prev should be NULL");
    _assert_ptr_equal_msg(l->tail->next, NULL, file, line, "tail->next should be NULL");

    const Node *node = l->head;
    for (size_t i = 0; i < count; i++)
    {
        _assert_ptr_equal_msg(expected[i], node, file, line, "walking forwards: wrong node");
        node = node->next;
    }
    _assert_ptr_equal_msg(node, NULL, file, line, "walking forwards: list is longer than expected");

    node = l->tail;
    for (size_t i = count; i-- > 0;)
    {
        _assert_ptr_equal_msg(expected[i], node, file, line, "walking backwards: wrong node");
        node = node->prev;
    }
    _assert_ptr_equal_msg(node, NULL, file, line, "walking backwards: list is longer than expected");
}

#define ASSERT_LIST(l, ...)                                                                         \
    do                                                                                              \
    {                                                                                               \
        Node *const expected_[] = {__VA_ARGS__};                                                    \
        assert_list_is((l), expected_, sizeof expected_ / sizeof expected_[0], __FILE__, __LINE__); \
    } while (0)

#define ASSERT_LIST_EMPTY(l)                                          \
    do                                                                \
    {                                                                 \
        assert_ptr_not_equal_msg((l), NULL, "list is NULL");          \
        assert_ptr_equal_msg((l)->head, NULL, "head should be NULL"); \
        assert_ptr_equal_msg((l)->tail, NULL, "tail should be NULL"); \
    } while (0)

/* ---- createDLList ---------------------------------------------------- */

static void test_create_returns_empty_list(void **state)
{
    DoublyLinkedList *list = *state;

    ASSERT_LIST_EMPTY(list);
}

static void test_create_returns_distinct_lists(void **state)
{
    DoublyLinkedList *list = *state;
    DoublyLinkedList *other = createDLList();

    assert_non_null(other);
    assert_ptr_not_equal(list, other);
    free(other);
}

/* ---- addNodeToTail --------------------------------------------------- */

static void test_add_to_tail_of_empty_list(void **state)
{
    DoublyLinkedList *list = *state;
    Node a = {0};

    addNodeToTail(list, &a);

    ASSERT_LIST(list, &a);
}

static void test_add_to_tail_appends_in_order(void **state)
{
    DoublyLinkedList *list = *state;
    Node a = {0};
    Node b = {0};
    Node c = {0};

    addNodeToTail(list, &a);
    addNodeToTail(list, &b);
    addNodeToTail(list, &c);

    ASSERT_LIST(list, &a, &b, &c);
}

static void test_add_to_tail_returns_added_node(void **state)
{
    DoublyLinkedList *list = *state;
    Node a = {0};
    Node b = {0};

    assert_ptr_equal(&a, addNodeToTail(list, &a));
    assert_ptr_equal(&b, addNodeToTail(list, &b));
}

/* ---- addNodeToHead --------------------------------------------------- */

static void test_add_to_head_of_empty_list(void **state)
{
    DoublyLinkedList *list = *state;
    Node a = {0};

    addNodeToHead(list, &a);

    ASSERT_LIST(list, &a);
}

static void test_add_to_head_prepends_in_order(void **state)
{
    DoublyLinkedList *list = *state;
    Node a = {0};
    Node b = {0};
    Node c = {0};

    addNodeToHead(list, &a);
    addNodeToHead(list, &b);
    addNodeToHead(list, &c);

    ASSERT_LIST(list, &c, &b, &a);
}

static void test_add_to_head_returns_added_node(void **state)
{
    DoublyLinkedList *list = *state;
    Node a = {0};
    Node b = {0};

    assert_ptr_equal(&a, addNodeToHead(list, &a));
    assert_ptr_equal(&b, addNodeToHead(list, &b));
}

/* ---- adding, general ------------------------------------------------- */

static void test_mixed_head_and_tail_adds(void **state)
{
    DoublyLinkedList *list = *state;
    Node a = {0};
    Node b = {0};
    Node c = {0};
    Node d = {0};

    addNodeToTail(list, &b);
    addNodeToHead(list, &a);
    addNodeToTail(list, &c);
    addNodeToTail(list, &d);

    ASSERT_LIST(list, &a, &b, &c, &d);
}

static void test_add_leaves_node_data_untouched(void **state)
{
    DoublyLinkedList *list = *state;
    int first = 1;
    int second = 2;
    Node a = {.data = &first};
    Node b = {.data = &second};

    addNodeToTail(list, &a);
    addNodeToHead(list, &b);

    assert_ptr_equal(&first, a.data);
    assert_ptr_equal(&second, b.data);
}

static void test_add_overwrites_stale_links(void **state)
{
    DoublyLinkedList *list = *state;
    Node stale = {0};
    Node a = {.prev = &stale, .next = &stale};
    Node b = {.prev = &stale, .next = &stale};

    addNodeToTail(list, &a);
    addNodeToHead(list, &b);

    ASSERT_LIST(list, &b, &a);
}

/* ---- removeNode ------------------------------------------------------ */

static void test_remove_only_node_empties_list(void **state)
{
    DoublyLinkedList *list = *state;
    Node a = {0};
    addNodeToTail(list, &a);

    removeNode(list, &a);

    ASSERT_LIST_EMPTY(list);
}

static void test_remove_head(void **state)
{
    DoublyLinkedList *list = *state;
    Node a = {0};
    Node b = {0};
    Node c = {0};
    addNodeToTail(list, &a);
    addNodeToTail(list, &b);
    addNodeToTail(list, &c);

    removeNode(list, &a);

    ASSERT_LIST(list, &b, &c);
}

static void test_remove_tail(void **state)
{
    DoublyLinkedList *list = *state;
    Node a = {0};
    Node b = {0};
    Node c = {0};
    addNodeToTail(list, &a);
    addNodeToTail(list, &b);
    addNodeToTail(list, &c);

    removeNode(list, &c);

    ASSERT_LIST(list, &a, &b);
}

static void test_remove_middle(void **state)
{
    DoublyLinkedList *list = *state;
    Node a = {0};
    Node b = {0};
    Node c = {0};
    addNodeToTail(list, &a);
    addNodeToTail(list, &b);
    addNodeToTail(list, &c);

    removeNode(list, &b);

    ASSERT_LIST(list, &a, &c);
}

static void test_remove_returns_removed_node(void **state)
{
    DoublyLinkedList *list = *state;
    Node a = {0};
    Node b = {0};
    addNodeToTail(list, &a);
    addNodeToTail(list, &b);

    assert_ptr_equal(&b, removeNode(list, &b));
    assert_ptr_equal(&a, removeNode(list, &a));
}

static void test_removed_node_is_unlinked(void **state)
{
    DoublyLinkedList *list = *state;
    Node a = {0};
    Node b = {0};
    Node c = {0};
    addNodeToTail(list, &a);
    addNodeToTail(list, &b);
    addNodeToTail(list, &c);

    removeNode(list, &b);

    assert_null(b.prev);
    assert_null(b.next);
}

static void test_remove_leaves_node_data_untouched(void **state)
{
    DoublyLinkedList *list = *state;
    int value = 42;
    Node a = {.data = &value};
    addNodeToTail(list, &a);

    removeNode(list, &a);

    assert_ptr_equal(&value, a.data);
}

static void test_remove_every_node_one_by_one(void **state)
{
    DoublyLinkedList *list = *state;
    Node a = {0};
    Node b = {0};
    Node c = {0};
    addNodeToTail(list, &a);
    addNodeToTail(list, &b);
    addNodeToTail(list, &c);

    removeNode(list, &b);
    ASSERT_LIST(list, &a, &c);
    removeNode(list, &a);
    ASSERT_LIST(list, &c);
    removeNode(list, &c);
    ASSERT_LIST_EMPTY(list);
}

static void test_list_is_usable_after_being_emptied(void **state)
{
    DoublyLinkedList *list = *state;
    Node a = {0};
    Node b = {0};
    addNodeToTail(list, &a);
    removeNode(list, &a);

    addNodeToHead(list, &b);
    addNodeToTail(list, &a);

    ASSERT_LIST(list, &b, &a);
}

static void test_removed_node_can_be_added_again(void **state)
{
    DoublyLinkedList *list = *state;
    Node a = {0};
    Node b = {0};
    Node c = {0};
    addNodeToTail(list, &a);
    addNodeToTail(list, &b);
    addNodeToTail(list, &c);

    removeNode(list, &a);
    addNodeToTail(list, &a);

    ASSERT_LIST(list, &b, &c, &a);
}

static void test_node_can_move_between_lists(void **state)
{
    DoublyLinkedList *list = *state;
    DoublyLinkedList *other = createDLList();
    Node a = {0};
    Node b = {0};
    addNodeToTail(list, &a);
    addNodeToTail(list, &b);

    removeNode(list, &a);
    addNodeToTail(other, &a);

    ASSERT_LIST(list, &b);
    ASSERT_LIST(other, &a);
    free(other);
}

/* ---- NULL arguments -------------------------------------------------- */

static void test_add_with_null_node_returns_null_and_leaves_list_unchanged(void **state)
{
    DoublyLinkedList *list = *state;
    Node a = {0};
    addNodeToTail(list, &a);

    assert_null(addNodeToTail(list, NULL));
    assert_null(addNodeToHead(list, NULL));

    ASSERT_LIST(list, &a);
}

static void test_add_with_null_list_returns_null(void **state)
{
    (void)state;
    Node a = {0};

    assert_null(addNodeToTail(NULL, &a));
    assert_null(addNodeToHead(NULL, &a));
}

static void test_remove_with_null_arguments_returns_null(void **state)
{
    DoublyLinkedList *list = *state;
    Node a = {0};
    addNodeToTail(list, &a);

    assert_null(removeNode(list, NULL));
    assert_null(removeNode(NULL, &a));

    ASSERT_LIST(list, &a);
}

#define LIST_TEST(f) cmocka_unit_test_setup_teardown(f, create_list, free_list)

int main(void)
{
    const struct CMUnitTest tests[] = {
        LIST_TEST(test_create_returns_empty_list),
        LIST_TEST(test_create_returns_distinct_lists),

        LIST_TEST(test_add_to_tail_of_empty_list),
        LIST_TEST(test_add_to_tail_appends_in_order),
        LIST_TEST(test_add_to_tail_returns_added_node),

        LIST_TEST(test_add_to_head_of_empty_list),
        LIST_TEST(test_add_to_head_prepends_in_order),
        LIST_TEST(test_add_to_head_returns_added_node),

        LIST_TEST(test_mixed_head_and_tail_adds),
        LIST_TEST(test_add_leaves_node_data_untouched),
        LIST_TEST(test_add_overwrites_stale_links),

        LIST_TEST(test_remove_only_node_empties_list),
        LIST_TEST(test_remove_head),
        LIST_TEST(test_remove_tail),
        LIST_TEST(test_remove_middle),
        LIST_TEST(test_remove_returns_removed_node),
        LIST_TEST(test_removed_node_is_unlinked),
        LIST_TEST(test_remove_leaves_node_data_untouched),
        LIST_TEST(test_remove_every_node_one_by_one),
        LIST_TEST(test_list_is_usable_after_being_emptied),
        LIST_TEST(test_removed_node_can_be_added_again),
        LIST_TEST(test_node_can_move_between_lists),

        LIST_TEST(test_add_with_null_node_returns_null_and_leaves_list_unchanged),
        LIST_TEST(test_add_with_null_list_returns_null),
        LIST_TEST(test_remove_with_null_arguments_returns_null),
    };

    return cmocka_run_group_tests(tests, NULL, NULL);
}
