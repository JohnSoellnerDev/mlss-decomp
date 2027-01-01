#ifndef GUARD_STRUCT_OBJ_LIST_H
#define GUARD_STRUCT_OBJ_LIST_H

#include "global.h"

/* A doubly linked list that keeps copies of the objects added to it */
template <class T> class List
{
public:
    struct Node
    {
        Node *prev;
        Node *next;
        T obj;
    };

    Node *head;
    Node *tail;
    u32 count;

    List();
    virtual ~List();
    virtual void append(T obj);
};

template <class T> List<T>::List()
{
    tail = NULL;
    head = NULL;
    count = 0;
}

template <class T> List<T>::~List()
{
    Node *node;

    for (node = head; node != NULL; node = node->next)
    {
        node->obj.~T();
        delete node;
    }

    tail = NULL;
    head = NULL;
    count = 0;
}

template <class T> void List<T>::append(T obj)
{
    Node *node = new (HEAP_EWRAM, "NODE", false) Node;

    node->obj = obj;

    if (tail == NULL && head == NULL)
    {
        tail = node;
        head = node;
        node->prev = NULL;
        node->next = node; /* BUG: NULL was meant, the destructor does not end with a single node */
    }
    else
    {
        tail->next = node;
        node->prev = tail;
        node->next = NULL;
        tail = node;
    }

    count++;
}

/* An object that can stand in a list */
class BaseObj
{
public:
    BaseObj();
    virtual ~BaseObj();
    virtual void nop();
};

/* An object that owns a list of objects */
class ObjListOwner
{
public:
    List<BaseObj> *list;

    ObjListOwner();
    virtual ~ObjListOwner();
};

#endif /* GUARD_STRUCT_OBJ_LIST_H */
