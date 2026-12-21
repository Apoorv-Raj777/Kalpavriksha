#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>

typedef struct {
    int *buffer;
    int capacity;
    int front;
    int rear;
    int count;

    int done;

    pthread_mutex_t mutex;
    pthread_cond_t not_full;
    pthread_cond_t not_empty;

} Buffer;

typedef struct {
    int *values;
    int start;
    int end;
} ProducerArgs;

// Global variables
Buffer sharedBuffer;

int totalConsumed = 0;
long long sum = 0;

// Function declarations
void initializeBuffer(int capacity);
void insert(int value);
int removeElement();

void *produce(void *arg);
void *consume(void *arg);

void destroyBuffer();


// Initialize buffer
void initializeBuffer(int capacity) {

    sharedBuffer.buffer = malloc(capacity * sizeof(int));

    if (sharedBuffer.buffer == NULL) {
        printf("Memory allocation failed\n");
        exit(EXIT_FAILURE);
    }

    sharedBuffer.capacity = capacity;
    sharedBuffer.front = 0;
    sharedBuffer.rear = -1;
    sharedBuffer.count = 0;
    sharedBuffer.done = 0;

    pthread_mutex_init(&sharedBuffer.mutex, NULL);
    pthread_cond_init(&sharedBuffer.not_full, NULL);
    pthread_cond_init(&sharedBuffer.not_empty, NULL);
}


// Insert element into circular buffer
void insert(int value) {

    pthread_mutex_lock(&sharedBuffer.mutex);

    // Wait if buffer is full
    while (sharedBuffer.count == sharedBuffer.capacity) {
        pthread_cond_wait(&sharedBuffer.not_full,
                          &sharedBuffer.mutex);
    }

    sharedBuffer.rear =
        (sharedBuffer.rear + 1) % sharedBuffer.capacity;

    sharedBuffer.buffer[sharedBuffer.rear] = value;

    sharedBuffer.count++;

    // Signal waiting consumers
    pthread_cond_signal(&sharedBuffer.not_empty);

    pthread_mutex_unlock(&sharedBuffer.mutex);
}


// Remove element from circular buffer
int removeElement() {

    pthread_mutex_lock(&sharedBuffer.mutex);

    // Wait if buffer is empty and production is not finished
    while (sharedBuffer.count == 0 && !sharedBuffer.done) {
        pthread_cond_wait(&sharedBuffer.not_empty,
                          &sharedBuffer.mutex);
    }

    // No elements left and all producers have finished
    if (sharedBuffer.count == 0 && sharedBuffer.done) {
        pthread_mutex_unlock(&sharedBuffer.mutex);
        return -1;
    }

    int value = sharedBuffer.buffer[sharedBuffer.front];

    sharedBuffer.front =
        (sharedBuffer.front + 1) % sharedBuffer.capacity;

    sharedBuffer.count--;

    // Signal waiting producers
    pthread_cond_signal(&sharedBuffer.not_full);

    pthread_mutex_unlock(&sharedBuffer.mutex);

    return value;
}


// Producer thread
void *produce(void *arg) {

    ProducerArgs *data = (ProducerArgs *)arg;

    for (int i = data->start; i < data->end; i++) {
        insert(data->values[i]);
    }

    return NULL;
}


// Consumer thread
void *consume(void *arg) {

    (void)arg;

    while (1) {

        int value = removeElement();

        if (value == -1) {
            break;
        }

        pthread_mutex_lock(&sharedBuffer.mutex);

        totalConsumed++;
        sum += value;

        pthread_mutex_unlock(&sharedBuffer.mutex);
    }

    return NULL;
}


// Destroy buffer and synchronization objects
void destroyBuffer() {

    free(sharedBuffer.buffer);

    pthread_mutex_destroy(&sharedBuffer.mutex);

    pthread_cond_destroy(&sharedBuffer.not_full);
    pthread_cond_destroy(&sharedBuffer.not_empty);
}


int main() {

    int N, P, C, S;

    scanf("%d %d %d %d", &N, &P, &C, &S);

    int *values = malloc(N * sizeof(int));

    if (values == NULL) {
        printf("Memory allocation failed\n");
        return 1;
    }

    for (int i = 0; i < N; i++) {
        scanf("%d", &values[i]);
    }

    initializeBuffer(S);

    pthread_t producers[P];
    pthread_t consumers[C];

    ProducerArgs producerArgs[P];

    // Create consumer threads
    for (int i = 0; i < C; i++) {

        pthread_create(&consumers[i], NULL,
                       consume, NULL);
    }

    // Divide elements among producers
    int base = N / P;
    int remainder = N % P;

    int start = 0;

    for (int i = 0; i < P; i++) {

        int assigned = base;

        if (i < remainder) {
            assigned++;
        }

        producerArgs[i].values = values;
        producerArgs[i].start = start;
        producerArgs[i].end = start + assigned;

        start += assigned;

        pthread_create(&producers[i], NULL,
                       produce, &producerArgs[i]);
    }

    // Wait for all producers to finish
    for (int i = 0; i < P; i++) {
        pthread_join(producers[i], NULL);
    }

    // Mark production as finished
    pthread_mutex_lock(&sharedBuffer.mutex);

    sharedBuffer.done = 1;

    pthread_cond_broadcast(&sharedBuffer.not_empty);

    pthread_mutex_unlock(&sharedBuffer.mutex);

    // Wait for all consumers to finish
    for (int i = 0; i < C; i++) {
        pthread_join(consumers[i], NULL);
    }

    // Display results
    printf("Total elements consumed: %d\n", totalConsumed);
    printf("Sum of elements: %lld\n", sum);

    // Cleanup
    destroyBuffer();

    free(values);

    return 0;
}