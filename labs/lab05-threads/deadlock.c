#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

/*
 * ./deadlock        -> worker2 locks mutex2 then mutex1 (opposite order) -> may hang
 * ./deadlock fixed  -> worker2 uses the same order as worker1 (mutex1 -> mutex2)
 */

pthread_mutex_t mutex1 = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex2 = PTHREAD_MUTEX_INITIALIZER;

static int fixed_order = 0;

void *worker1(void *arg)
{
    (void)arg;

    printf("Thread 1: locking mutex1\n");
    pthread_mutex_lock(&mutex1);
    sleep(1);

    printf("Thread 1: locking mutex2\n");
    pthread_mutex_lock(&mutex2);

    printf("Thread 1: critical section\n");

    pthread_mutex_unlock(&mutex2);
    pthread_mutex_unlock(&mutex1);
    return NULL;
}

void *worker2(void *arg)
{
    (void)arg;

    pthread_mutex_t *first = fixed_order ? &mutex1 : &mutex2;
    pthread_mutex_t *second = fixed_order ? &mutex2 : &mutex1;
    const char *first_name = fixed_order ? "mutex1" : "mutex2";
    const char *second_name = fixed_order ? "mutex2" : "mutex1";

    printf("Thread 2: locking %s\n", first_name);
    pthread_mutex_lock(first);
    sleep(1);

    printf("Thread 2: locking %s\n", second_name);
    pthread_mutex_lock(second);

    printf("Thread 2: critical section\n");

    pthread_mutex_unlock(second);
    pthread_mutex_unlock(first);
    return NULL;
}

int main(int argc, char *argv[])
{
    fixed_order = (argc > 1 && strcmp(argv[1], "fixed") == 0);

    pthread_t thread1;
    pthread_t thread2;

    pthread_create(&thread1, NULL, worker1, NULL);
    pthread_create(&thread2, NULL, worker2, NULL);

    pthread_join(thread1, NULL);
    pthread_join(thread2, NULL);

    printf("Main: both threads finished\n");
    return 0;
}
