#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SIZE 1009

// Set to 1 if you want real-time simulation (1 second per tick)
#define REAL_TIME 0

#if REAL_TIME
    #ifdef _WIN32
        #include <windows.h>
    #else
        #include <unistd.h>
    #endif
#endif

// Process states
#define READY 1
#define RUNNING 2
#define WAITING 3
#define TERMINATED 4
#define KILLED 5


// 1. PROCESS CONTROL BLOCK

typedef struct PCB
{
    int pid;
    char name[50];

    int burstTime;
    int remainingTime;

    int ioStartTime;
    int ioDuration;
    int ioRemaining;

    int executionTime;
    int ioTime;
    int waitingTime;

    int completionTime;
    int turnaroundTime;

    int state;
    int ioDone;

    struct PCB *hashNext;

} PCB;


// 2. QUEUE IMPLEMENTATION

typedef struct QueueNode
{
    PCB *process;
    struct QueueNode *next;

} QueueNode;


typedef struct Queue
{
    QueueNode *front;
    QueueNode *rear;

} Queue;


// 3. KILL EVENT STRUCTURE

typedef struct KillEvent
{
    int pid;
    int killTime;
    int applied;

    struct KillEvent *next;

} KillEvent;


// 4. GLOBAL VARIABLES

PCB *hashMap[SIZE];

Queue readyQueue;
Queue waitingQueue;
Queue terminatedQueue;

PCB *runningProcess = NULL;

KillEvent *killHead = NULL;
KillEvent *killTail = NULL;

int currentTime = 0;
int totalProcesses = 0;
int terminatedCount = 0;


// FUNCTION DECLARATIONS

// Queue
void initializeQueue(Queue *q);
void enqueue(Queue *q, PCB *process);
PCB* dequeue(Queue *q);
int removeProcess(Queue *q, PCB *process);

// HashMap
int hashFunction(int pid);
void insertHash(PCB *process);
PCB* searchHash(int pid);

// Process
void createProcess(char *name, int pid, int burst, int ioStart, int ioDuration);
void terminateProcess(PCB *process, int time, int state);

// Kill events
void addKillEvent(int pid, int time);
void processKillEvents();

// Scheduler
void updateWaitingTime();
void updateIO();
void dispatchProcess();
void executeTick();
void runScheduler();

// Display
void displayResults();
void cleanup();


// 5. QUEUE FUNCTIONS

void initializeQueue(Queue *q)
{
    q->front = NULL;
    q->rear = NULL;
}


void enqueue(Queue *q, PCB *process)
{
    QueueNode *newNode = malloc(sizeof(QueueNode));

    if (newNode == NULL)
    {
        printf("Queue memory allocation failed\n");
        exit(EXIT_FAILURE);
    }

    newNode->process = process;
    newNode->next = NULL;

    if (q->front == NULL)
    {
        q->front = q->rear = newNode;
    }
    else
    {
        q->rear->next = newNode;
        q->rear = newNode;
    }
}


PCB* dequeue(Queue *q)
{
    if (q->front == NULL)
        return NULL;

    QueueNode *temp = q->front;

    PCB *process = temp->process;

    q->front = q->front->next;

    if (q->front == NULL)
        q->rear = NULL;

    free(temp);

    return process;
}


// Remove a particular process from a queue
int removeProcess(Queue *q, PCB *process)
{
    QueueNode *temp = q->front;
    QueueNode *prev = NULL;

    while (temp != NULL)
    {
        if (temp->process == process)
        {
            if (prev == NULL)
                q->front = temp->next;
            else
                prev->next = temp->next;

            if (temp == q->rear)
                q->rear = prev;

            free(temp);

            return 1;
        }

        prev = temp;
        temp = temp->next;
    }

    return 0;
}


// 6. HASHMAP FUNCTIONS

int hashFunction(int pid)
{
    return pid % SIZE;
}


void insertHash(PCB *process)
{
    int index = hashFunction(process->pid);

    process->hashNext = hashMap[index];

    hashMap[index] = process;
}


PCB* searchHash(int pid)
{
    int index = hashFunction(pid);

    PCB *temp = hashMap[index];

    while (temp != NULL)
    {
        if (temp->pid == pid)
            return temp;

        temp = temp->hashNext;
    }

    return NULL;
}


// 7. PROCESS CREATION

void createProcess(char *name, int pid, int burst, int ioStart, int ioDuration)
{
    if (pid < 0 || burst < 0 || ioDuration < 0)
    {
        printf("Invalid process details\n");
        return;
    }

    if (searchHash(pid) != NULL)
    {
        printf("Duplicate PID: %d\n", pid);
        return;
    }

    PCB *process = calloc(1, sizeof(PCB));

    if (process == NULL)
    {
        printf("PCB memory allocation failed\n");
        exit(EXIT_FAILURE);
    }

    process->pid = pid;

    strcpy(process->name, name);

    process->burstTime = burst;
    process->remainingTime = burst;

    process->ioStartTime = ioStart;
    process->ioDuration = ioDuration;

    process->state = READY;

    // Insert into HashMap
    insertHash(process);

    // Initially every process enters Ready Queue
    enqueue(&readyQueue, process);

    totalProcesses++;

    printf("Process created: %s (PID: %d)\n", name, pid);
}


// 8. PROCESS TERMINATION

void terminateProcess(PCB *process, int time, int state)
{
    process->state = state;

    process->completionTime = time;

    // All processes arrive at time 0
    process->turnaroundTime = time;

    enqueue(&terminatedQueue, process);

    terminatedCount++;
}


// 9. KILL EVENT FUNCTIONS

void addKillEvent(int pid, int time)
{
    KillEvent *newEvent = malloc(sizeof(KillEvent));

    if (newEvent == NULL)
    {
        printf("Kill event allocation failed\n");
        exit(EXIT_FAILURE);
    }

    newEvent->pid = pid;
    newEvent->killTime = time;
    newEvent->applied = 0;
    newEvent->next = NULL;

    if (killHead == NULL)
    {
        killHead = killTail = newEvent;
    }
    else
    {
        killTail->next = newEvent;
        killTail = newEvent;
    }
}


// Apply kill events at the START of the specified tick
void processKillEvents()
{
    KillEvent *temp = killHead;

    while (temp != NULL)
    {
        if (temp->applied == 0 && temp->killTime == currentTime)
        {
            PCB *process = searchHash(temp->pid);

            if (process != NULL &&
                process->state != TERMINATED &&
                process->state != KILLED)
            {
                // Remove from whichever location it occupies
                if (runningProcess == process)
                {
                    runningProcess = NULL;
                }
                else
                {
                    removeProcess(&readyQueue, process);
                    removeProcess(&waitingQueue, process);
                }

                printf("[Time %d] PID %d KILLED\n",
                       currentTime, process->pid);

                terminateProcess(process, currentTime, KILLED);
            }

            temp->applied = 1;
        }

        temp = temp->next;
    }
}


// 10. WAITING TIME UPDATE

void updateWaitingTime()
{
    QueueNode *temp = readyQueue.front;

    while (temp != NULL)
    {
        temp->process->waitingTime++;

        temp = temp->next;
    }
}


// 11. I/O HANDLING

void updateIO()
{
    QueueNode *temp = waitingQueue.front;

    while (temp != NULL)
    {
        QueueNode *next = temp->next;

        PCB *process = temp->process;

        process->ioRemaining--;
        process->ioTime++;

        if (process->ioRemaining == 0)
        {
            // Remove from Waiting Queue
            removeProcess(&waitingQueue, process);

            // Return to Ready Queue
            process->state = READY;

            enqueue(&readyQueue, process);

            printf("[Time %d] PID %d I/O completed -> READY\n",
                   currentTime + 1, process->pid);
        }

        temp = next;
    }
}


// 12. DISPATCH PROCESS

void dispatchProcess()
{
    while (runningProcess == NULL && readyQueue.front != NULL)
    {
        PCB *process = dequeue(&readyQueue);

        // Handle zero CPU burst
        if (process->remainingTime == 0)
        {
            printf("[Time %d] PID %d completed\n",
                   currentTime, process->pid);

            terminateProcess(process, currentTime, TERMINATED);

            continue;
        }

        // Handle I/O requested at time 0
        if (process->ioDone == 0 &&
            process->ioDuration > 0 &&
            process->ioStartTime <= 0)
        {
            process->ioDone = 1;
            process->ioRemaining = process->ioDuration;
            process->state = WAITING;

            enqueue(&waitingQueue, process);

            printf("[Time %d] PID %d started I/O\n",
                   currentTime, process->pid);

            continue;
        }

        // Assign CPU
        runningProcess = process;

        process->state = RUNNING;

        printf("[Time %d] CPU assigned to PID %d (%s)\n",
               currentTime, process->pid, process->name);
    }
}


// 13. EXECUTE ONE CPU TICK

void executeTick()
{
    if (runningProcess == NULL)
        return;

    PCB *process = runningProcess;

    process->executionTime++;
    process->remainingTime--;

    printf("[Time %d] PID %d executing. Remaining CPU: %d\n",
           currentTime, process->pid, process->remainingTime);

    // Check normal completion FIRST
    if (process->remainingTime == 0)
    {
        printf("[Time %d] PID %d completed execution\n",
               currentTime + 1, process->pid);

        runningProcess = NULL;

        terminateProcess(process, currentTime + 1, TERMINATED);

        return;
    }

    // Check I/O request
    if (process->ioDone == 0 &&
        process->ioDuration > 0 &&
        process->executionTime >= process->ioStartTime)
    {
        process->ioDone = 1;

        process->ioRemaining = process->ioDuration;

        process->state = WAITING;

        printf("[Time %d] PID %d blocked for I/O (%d units)\n",
               currentTime + 1, process->pid, process->ioDuration);

        enqueue(&waitingQueue, process);

        runningProcess = NULL;
    }
}


// 14. MAIN SCHEDULER

void runScheduler()
{
    while (terminatedCount < totalProcesses)
    {
        // Step 1: Process KILL events at start of tick
        processKillEvents();

        // Step 2: Select next process using FCFS
        dispatchProcess();

        // Step 3: Update Ready Queue waiting times
        updateWaitingTime();

        // Step 4: Update all ongoing I/O operations
        updateIO();

        // Step 5: Execute one CPU tick
        if (runningProcess != NULL)
        {
            executeTick();
        }
        else if (waitingQueue.front == NULL &&
                 readyQueue.front == NULL)
        {
            break;
        }
        else
        {
            printf("[Time %d] CPU IDLE\n", currentTime);
        }

        // Move simulation clock forward
        currentTime++;

        // Optional real-time delay
        #if REAL_TIME
            #ifdef _WIN32
                Sleep(1000);
            #else
                sleep(1);
            #endif
        #endif
    }
}


// 15. DISPLAY FINAL RESULTS

void displayResults()
{
    printf("\n");
    printf("=============== FINAL PROCESS DETAILS ===============\n");

    printf("%-8s %-15s %-12s %-10s %-12s %-10s %-12s\n",
           "PID",
           "Name",
           "CPU Burst",
           "IO Time",
           "Turnaround",
           "Waiting",
           "Status");

    printf("--------------------------------------------------------------------------\n");

    PCB *process;

    while ((process = dequeue(&terminatedQueue)) != NULL)
    {
        // Derive waiting time from total elapsed time
        process->waitingTime =
            process->turnaroundTime -
            process->executionTime -
            process->ioTime;

        if (process->waitingTime < 0)
            process->waitingTime = 0;

        printf("%-8d %-15s %-12d %-10d %-12d %-10d %-12s\n",
               process->pid,
               process->name,
               process->burstTime,
               process->ioTime,
               process->turnaroundTime,
               process->waitingTime,
               process->state == KILLED ? "KILLED" : "COMPLETED");
    }

    printf("==========================================================================\n");
}


// 16. MEMORY CLEANUP

void cleanup()
{
    // Free all queue nodes
    Queue *queues[] = {
        &readyQueue,
        &waitingQueue,
        &terminatedQueue
    };

    for (int i = 0; i < 3; i++)
    {
        while (queues[i]->front != NULL)
        {
            dequeue(queues[i]);
        }
    }

    // Free PCBs stored in HashMap
    for (int i = 0; i < SIZE; i++)
    {
        PCB *temp = hashMap[i];

        while (temp != NULL)
        {
            PCB *next = temp->hashNext;

            free(temp);

            temp = next;
        }

        hashMap[i] = NULL;
    }

    // Free kill events
    KillEvent *temp = killHead;

    while (temp != NULL)
    {
        KillEvent *next = temp->next;

        free(temp);

        temp = next;
    }
}


// 17. MAIN FUNCTION

int main()
{
    // Initialize queues
    initializeQueue(&readyQueue);
    initializeQueue(&waitingQueue);
    initializeQueue(&terminatedQueue);

    // Initialize HashMap
    for (int i = 0; i < SIZE; i++)
    {
        hashMap[i] = NULL;
    }

    printf("Enter process details:\n");
    printf("Format: name PID burst_time io_start_time io_duration\n");
    printf("For kill events: KILL PID kill_time\n");
    printf("Enter EXIT to finish input.\n\n");

    char line[200];
    char name[50];
    char command[50];

    int pid, burst, ioStart, ioDuration, killTime;

    // Read all input
    while (fgets(line, sizeof(line), stdin) != NULL)
    {
        if (sscanf(line, "%49s", command) != 1)
            continue;

        if (strcmp(command, "EXIT") == 0 ||
            strcmp(command, "exit") == 0)
        {
            break;
        }

        if (strcmp(command, "KILL") == 0 ||
            strcmp(command, "kill") == 0)
        {
            if (sscanf(line, "%49s %d %d",
                       command, &pid, &killTime) == 3)
            {
                addKillEvent(pid, killTime);
            }
            else
            {
                printf("Invalid KILL command\n");
            }
        }
        else
        {
            if (sscanf(line, "%49s %d %d %d %d",
                       name, &pid, &burst,
                       &ioStart, &ioDuration) == 5)
            {
                createProcess(name, pid, burst,
                              ioStart, ioDuration);
            }
            else
            {
                printf("Invalid process input: %s", line);
            }
        }
    }

    printf("\nStarting FCFS Scheduler...\n\n");

    // Execute scheduler
    runScheduler();

    // Display statistics
    displayResults();

    // Release allocated memory
    cleanup();

    return 0;
}