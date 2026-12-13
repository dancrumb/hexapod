#include <stdlib.h>
#include "pico/stdlib.h"

#include "stack.h"

Stack *createStack()
{

    Stack *list = malloc(sizeof(Stack));
    list->head = NULL;

    return list;
}

StackNode *push(Stack *const stack, StackNode *const node)
{
    if (stack == NULL)
    {
        return NULL;
    }
    if (node == NULL)
    {
        return node;
    }

    StackNode *head = stack->head;
    stack->head = node;

    node->next = head;

    return node;
}

StackNode *pop(Stack *const stack)
{
    if (stack == NULL)
    {
        return NULL;
    }

    StackNode *head = stack->head;
    // If it's an empty stack then we do noting
    if (head != NULL)
    {
        stack->head = head->next;
    }

    return head;
}