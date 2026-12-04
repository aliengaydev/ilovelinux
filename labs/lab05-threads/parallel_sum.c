#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>

#define THREAD_COUNT 4
#define DEFAULT_N 1000000L

typedef struct {
    int id;
    long start;
    long end;
    long result;
} Task;

/* Each thread works only on its own Task: no shared mutable state, no mutex. */
void *calculate_sum(void *arg)
{
    Task *task = arg;
    long sum = 0;                 /* thread-local accumulator (on this thread's stack) */

    for (long i = task->start; i <= task->end; i++) {
        sum += i;
    }

    task->result = sum;           /* single write into this thread's own slot */
    return NULL;
}

int main(int argc, char *argv[])
{
    long n = DEFAULT_N;
    if (argc > 1) {
        char *end = NULL;
        n = strtol(argv[1], &end, 10);
        if (end == argv[1] || *end != '\0' || n < 1) {
            fprintf(stderr, "Usage: %s [N >= 1]\n", argv[0]);
            return EXIT_FAILURE;
        }
    }

    pthread_t threads[THREAD_COUNT];
    Task tasks[THREAD_COUNT];

    /* Split 1..n into THREAD_COUNT contiguous ranges; the last one takes the remainder. */
    long chunk = n / THREAD_COUNT;
    for (int i = 0; i < THREAD_COUNT; i++) {
        tasks[i].id = i + 1;
        tasks[i].start = (long)i * chunk + 1;
        tasks[i].end = (i == THREAD_COUNT - 1) ? n : (long)(i + 1) * chunk;
        tasks[i].result = 0;

        int rc = pthread_create(&threads[i], NULL, calculate_sum, &tasks[i]);
        if (rc != 0) {
            fprintf(stderr, "pthread_create failed: %d\n", rc);
            for (int j = 0; j < i; j++) {
                pthread_join(threads[j], NULL);
            }
            return EXIT_FAILURE;
        }
    }

    long total = 0;
    for (int i = 0; i < THREAD_COUNT; i++) {
        pthread_join(threads[i], NULL);   /* results are read only after join */
        printf("Thread %d: %ld ... %ld -> %ld\n",
               tasks[i].id, tasks[i].start, tasks[i].end, tasks[i].result);
        total += tasks[i].result;
    }

    long expected = n * (n + 1) / 2;

    printf("Parallel result: %ld\n", total);
    printf("Expected result: %ld\n", expected);
    printf("Correct: %s\n", total == expected ? "YES" : "NO");

    return total == expected ? EXIT_SUCCESS : EXIT_FAILURE;
}
