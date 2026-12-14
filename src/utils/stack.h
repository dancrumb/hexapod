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
StackNode *push(Stack *const stack, StackNode *const node);
StackNode *pop(Stack *const stack);

#endif