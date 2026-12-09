#ifndef STACK_H

#define STACK_H

typedef struct StackNode
{
    struct StackNode *next;
    void *data;
} StackNode;

typedef struct
{
    StackNode *head;
} Stack;

Stack *createStack();
StackNode *push(Stack *stack, StackNode *node);
StackNode *pop(Stack *stack);

#endif