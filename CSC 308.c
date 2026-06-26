#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>

#define NUM_THREADS 5
#define INCREMENTS_PER_THREAD 100000

/* Change to 0 to observe race condition */
#define USE_MUTEX 1

long long shared_counter = 0;
pthread_mutex_t lock;

void* increment_counter(void* arg) {
    for (int i = 0; i < INCREMENTS_PER_THREAD; i++) {

        if (USE_MUTEX)
            pthread_mutex_lock(&lock);

        shared_counter++;

        if (USE_MUTEX)
            pthread_mutex_unlock(&lock);
    }

    return NULL;
}

int main() {
    pthread_t threads[NUM_THREADS];

    if (USE_MUTEX)
        pthread_mutex_init(&lock, NULL);

    printf("Starting %d threads...\n", NUM_THREADS);
    printf("Mutex Protection: %s\n",
           USE_MUTEX ? "ENABLED" : "DISABLED");

    for (int i = 0; i < NUM_THREADS; i++) {
        if (pthread_create(&threads[i], NULL,
                           increment_counter, NULL) != 0) {
            perror("pthread_create");
            exit(EXIT_FAILURE);
        }
    }

    for (int i = 0; i < NUM_THREADS; i++) {
        pthread_join(threads[i], NULL);
    }

    long long expected =
        (long long)NUM_THREADS * INCREMENTS_PER_THREAD;

    printf("\nExpected Counter Value: %lld\n", expected);
    printf("Actual Counter Value:   %lld\n", shared_counter);

    if (shared_counter == expected)
        printf("SUCCESS: Data synchronized.\n");
    else
        printf("FAILURE: Race condition occurred.\n");

    if (USE_MUTEX)
        pthread_mutex_destroy(&lock);

    return 0;
}
#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <semaphore.h>
#include <unistd.h>
#include <time.h>

#define BUFFER_SIZE 5
#define ITEMS_TO_PRODUCE 10

int buffer[BUFFER_SIZE];
int in = 0;
int out = 0;

sem_t mutex_sem;
sem_t empty;
sem_t full;

void* producer(void* arg) {

    for (int i = 0; i < ITEMS_TO_PRODUCE; i++) {

        int item = rand() % 100;

        sem_wait(&empty);
        sem_wait(&mutex_sem);

        buffer[in] = item;

        printf("Producer produced %d at index %d\n",
               item, in);

        in = (in + 1) % BUFFER_SIZE;

        sem_post(&mutex_sem);
        sem_post(&full);

        sleep(1);
    }

    return NULL;
}

void* consumer(void* arg) {

    for (int i = 0; i < ITEMS_TO_PRODUCE; i++) {

        sem_wait(&full);
        sem_wait(&mutex_sem);

        int item = buffer[out];

        printf("Consumer consumed %d from index %d\n",
               item, out);

        out = (out + 1) % BUFFER_SIZE;

        sem_post(&mutex_sem);
        sem_post(&empty);

        sleep(2);
    }

    return NULL;
}

int main() {

    pthread_t producer_thread;
    pthread_t consumer_thread;

    srand(time(NULL));

    sem_init(&mutex_sem, 0, 1);
    sem_init(&empty, 0, BUFFER_SIZE);
    sem_init(&full, 0, 0);

    pthread_create(&producer_thread, NULL,
                   producer, NULL);

    pthread_create(&consumer_thread, NULL,
                   consumer, NULL);

    pthread_join(producer_thread, NULL);
    pthread_join(consumer_thread, NULL);

    sem_destroy(&mutex_sem);
    sem_destroy(&empty);
    sem_destroy(&full);

    return 0;
}
#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <semaphore.h>
#include <unistd.h>

#define TOTAL_THREADS 7
#define MAX_CONCURRENT_THREADS 3

sem_t counting_sem;

void* worker(void* arg) {

    int thread_id = *(int*)arg;

    printf("Thread %d waiting...\n", thread_id);

    sem_wait(&counting_sem);

    printf("Thread %d ENTERED restricted area\n",
           thread_id);

    sleep(2);

    printf("Thread %d LEAVING restricted area\n",
           thread_id);

    sem_post(&counting_sem);

    free(arg);

    return NULL;
}

int main() {

    pthread_t threads[TOTAL_THREADS];

    sem_init(&counting_sem,
             0,
             MAX_CONCURRENT_THREADS);

    for (int i = 0; i < TOTAL_THREADS; i++) {

        int* id = malloc(sizeof(int));

        if (id == NULL) {
            perror("malloc");
            exit(EXIT_FAILURE);
        }

        *id = i + 1;

        pthread_create(&threads[i],
                       NULL,
                       worker,
                       id);
    }

    for (int i = 0; i < TOTAL_THREADS; i++) {
        pthread_join(threads[i], NULL);
    }

    sem_destroy(&counting_sem);

    return 0;
}
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <semaphore.h>
#include <fcntl.h>

#define SHM_SIZE 1024

int main() {

    FILE *fp = fopen("shmfile", "w");
    if (fp != NULL)
        fclose(fp);

    key_t key = ftok("shmfile", 65);

    if (key == -1) {
        perror("ftok");
        exit(EXIT_FAILURE);
    }

    int shmid = shmget(key,
                       SHM_SIZE,
                       0666 | IPC_CREAT);

    if (shmid < 0) {
        perror("shmget");
        exit(EXIT_FAILURE);
    }

    sem_t *sync_sem = sem_open(
        "/shm_sync_sem",
        O_CREAT,
        0644,
        0);

    if (sync_sem == SEM_FAILED) {
        perror("sem_open");
        exit(EXIT_FAILURE);
    }

    pid_t pid = fork();

    if (pid < 0) {

        perror("fork");
        exit(EXIT_FAILURE);

    } else if (pid == 0) {

        char *str =
            (char *)shmat(shmid, NULL, 0);

        if (str == (char *)-1) {
            perror("shmat");
            exit(EXIT_FAILURE);
        }

        printf("Child writing data...\n");

        strcpy(str,
               "Hello from Shared Memory!");

        shmdt(str);

        sem_post(sync_sem);

        exit(0);

    } else {

        sem_wait(sync_sem);

        char *str =
            (char *)shmat(shmid, NULL, 0);

        if (str == (char *)-1) {
            perror("shmat");
            exit(EXIT_FAILURE);
        }

        printf("Parent read: %s\n", str);

        shmdt(str);

        wait(NULL);

        shmctl(shmid,
               IPC_RMID,
               NULL);

        sem_close(sync_sem);
        sem_unlink("/shm_sync_sem");
    }

    return 0;
}