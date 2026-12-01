#ifndef DOUBLE_LINK_LIST_H

#define DOUBLE_LINK_LIST_H

typedef struct Node
{
    struct Node *prev;
    struct Node *next;
    void *data;
} Node;

typedef struct
{
    Node *head;
    Node *tail;
} DoublyLinkedList;

DoublyLinkedList *createDLList();
Node *addNodeToTail(DoublyLinkedList *list, Node *node);
Node *addNodeToHead(DoublyLinkedList *list, Node *node);
Node *removeNode(DoublyLinkedList *list, Node *node);

#endif