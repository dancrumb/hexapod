#include <stdlib.h>
#include "pico/stdlib.h"

#include "double-link-list.h"

DoublyLinkedList *createDLList()
{
    DoublyLinkedList *list = malloc(sizeof(DoublyLinkedList));
    list->head = NULL;
    list->tail = NULL;

    return list;
}

Node *createNode(void *data)
{
    Node *node = malloc(sizeof(Node));
    hard_assert(node != NULL);

    node->next = NULL;
    node->prev = NULL;
    node->data = data;

    return node;
}

Node *addNodeToEmptyList(DoublyLinkedList *const list, Node *const node)
{
    hard_assert(list->head == NULL);
    hard_assert(list->tail == NULL);

    list->tail = node;
    list->head = node;
    node->next = NULL;
    node->prev = NULL;

    return node;
}

Node *addNodeToTail(DoublyLinkedList *const list, Node *const node)
{
    if (list == NULL)
    {
        return NULL;
    }
    if (node == NULL)
    {
        return node;
    }
    if (list->tail == NULL)
    {
        return addNodeToEmptyList(list, node);
    }

    Node *tail = list->tail;
    list->tail = node;

    node->next = NULL;
    node->prev = tail;

    tail->next = node;

    return node;
}

Node *addNodeToHead(DoublyLinkedList *const list, Node *const node)
{
    if (list == NULL)
    {
        return NULL;
    }
    if (node == NULL)
    {
        return node;
    }
    if (list->head == NULL)
    {
        return addNodeToEmptyList(list, node);
    }

    Node *head = list->head;
    list->head = node;

    node->prev = NULL;
    node->next = head;

    head->prev = node;

    return node;
}

Node *removeNode(DoublyLinkedList *const list, Node *const node)
{
    if (list == NULL)
    {
        return NULL;
    }
    if (node == NULL)
    {
        return node;
    }
    // If it's an empty list then we do noting
    if (list->head == NULL)
    {
        hard_assert(list->tail == NULL);
    }
    // If there's only one node in the list, we just empty the list
    else if (list->head == node && list->tail == node)
    {
        list->head = NULL;
        list->tail = NULL;
    }
    else
    {

        Node *curr = list->head;
        while (curr != node && curr->next != NULL)
        {
            curr = curr->next;
        }
        hard_assert(curr == node);

        if (node->next != NULL)
        {
            node->next->prev = node->prev;
        }
        else
        {
            list->tail = node->prev;
        }

        if (node->prev != NULL)
        {
            node->prev->next = node->next;
        }
        else
        {
            list->head = node->next;
        }
    }

    node->prev = NULL;
    node->next = NULL;

    return node;
}