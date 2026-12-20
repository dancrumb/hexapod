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
Node *createNode(void *data);
Node *addNodeToTail(DoublyLinkedList *const list, Node *const node);
Node *addNodeToHead(DoublyLinkedList *const list, Node *const node);
Node *removeNode(DoublyLinkedList *const list, Node *const node);

#endif