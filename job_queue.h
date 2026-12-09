#ifndef JOB_QUEUE_H
#define JOB_QUEUE_H

#include <pthread.h>
#include <stddef.h>

typedef struct Job
{
    int client_fd;
    char *data;
    size_t len;
    struct Job *next;
} Job;

typedef struct
{
    Job *head;
    Job *tail;
    pthread_mutex_t mutex;
    pthread_cond_t cond;
    int shutdown;
} JobQueue;

typedef struct
{
    pthread_t *threads;
    JobQueue *job_queue;
    int num_threads;
} ThreadPool;

extern ThreadPool *thread_pool;

JobQueue *job_queue_init(void);
void job_queue_enqueue(JobQueue *q, int client_fd, const char *data, size_t len);
int job_queue_dequeue(JobQueue *q, Job *out_job);
void job_queue_shutdown(JobQueue *q);

ThreadPool *thread_pool_init(int num_threads);
void thread_pool_destroy(ThreadPool *pool);

#endif
