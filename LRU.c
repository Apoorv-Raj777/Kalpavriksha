#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SIZE 2003

typedef struct Node
{
    int key;
    char *data;

    struct Node *prev;
    struct Node *next;

    struct Node *hashNext;
} Node;

Node *hashMap[SIZE];

Node *head = NULL;
Node *tail = NULL;

int capacity;
int size = 0;

// Function declarations
void createCache(int cap);
Node* search(int key);
void insertHash(Node *node);
void deleteHash(int key);
void moveToFront(Node *node);
void removeNode(Node *node);
char* get(int key);
void put(int key, char *data);
int hashFunction(int key);


// Hash function
int hashFunction(int key)
{
    return key % SIZE;
}


// Search for a key in HashMap
Node* search(int key)
{
    int index = hashFunction(key);

    Node *temp = hashMap[index];

    while (temp != NULL)
    {
        if (temp->key == key)
            return temp;

        temp = temp->hashNext;
    }

    return NULL;
}


// Insert node into HashMap
void insertHash(Node *node)
{
    int index = hashFunction(node->key);

    node->hashNext = hashMap[index];
    hashMap[index] = node;
}


// Delete key from HashMap
void deleteHash(int key)
{
    int index = hashFunction(key);

    Node *temp = hashMap[index];
    Node *prev = NULL;

    while (temp != NULL)
    {
        if (temp->key == key)
        {
            if (prev == NULL)
                hashMap[index] = temp->hashNext;
            else
                prev->hashNext = temp->hashNext;

            return;
        }

        prev = temp;
        temp = temp->hashNext;
    }
}


// Remove node from doubly linked list
void removeNode(Node *node)
{
    if (node->prev != NULL)
        node->prev->next = node->next;
    else
        head = node->next;

    if (node->next != NULL)
        node->next->prev = node->prev;
    else
        tail = node->prev;
}


// Insert node at front (MRU)
void moveToFront(Node *node)
{
    removeNode(node);

    node->prev = NULL;
    node->next = head;

    if (head != NULL)
        head->prev = node;
    else
        tail = node;

    head = node;
}


// Create cache
void createCache(int cap)
{
    capacity = cap;
    size = 0;

    head = NULL;
    tail = NULL;

    for (int i = 0; i < SIZE; i++)
        hashMap[i] = NULL;
}


// Get operation
char* get(int key)
{
    Node *node = search(key);

    if (node == NULL)
        return NULL;

    // Mark as most recently used
    moveToFront(node);

    return node->data;
}


// Put operation
void put(int key, char *data)
{
    Node *node = search(key);

    // If key already exists
    if (node != NULL)
    {
        free(node->data);

        node->data = malloc(strlen(data) + 1);
        strcpy(node->data, data);

        moveToFront(node);
        return;
    }

    // If cache is full, remove LRU node
    if (size == capacity)
    {
        Node *temp = tail;

        removeNode(temp);
        deleteHash(temp->key);

        free(temp->data);
        free(temp);

        size--;
    }

    // Create new node
    node = malloc(sizeof(Node));

    node->key = key;

    node->data = malloc(strlen(data) + 1);
    strcpy(node->data, data);

    node->prev = NULL;
    node->next = NULL;

    // Insert into front of queue
    if (head == NULL)
    {
        head = tail = node;
    }
    else
    {
        node->next = head;
        head->prev = node;
        head = node;
    }

    // Insert into HashMap
    insertHash(node);

    size++;
}


// Main function
int main()
{
    char command[20];
    int key, cap;
    char data[1000];

    while (scanf("%s", command) == 1)
    {
        if (strcmp(command, "createCache") == 0)
        {
            scanf("%d", &cap);
            createCache(cap);
        }
        else if (strcmp(command, "put") == 0)
        {
            scanf("%d %999s", &key, data);
            put(key, data);
        }
        else if (strcmp(command, "get") == 0)
        {
            scanf("%d", &key);

            char *result = get(key);

            if (result == NULL)
                printf("NULL\n");
            else
                printf("%s\n", result);
        }
        else if (strcmp(command, "exit") == 0)
        {
            break;
        }
    }

    return 0;
}