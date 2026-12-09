#include <pthread.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <sys/socket.h>
#include "job_queue.h"

ThreadPool *thread_pool;

static void *worker_thread(void *arg)
{
    ThreadPool *pool = arg;
    Job job;

    while (job_queue_dequeue(pool->job_queue, &job))
    {

        printf("[Worker %lu] Processing %zu bytes for client fd %d\n",
               (unsigned long)pthread_self(), job.len, job.client_fd);

        // handle responses
        const char response[] = "hello habibi";
        ssize_t sent = send(job.client_fd, response, sizeof(response), 0);

        if (sent == -1)
        {
            if (errno != EPIPE && errno != ECONNRESET)
            {
                perror("send failed");
            }
        }

        free(job.data);
    }

    return NULL;
}

ThreadPool *thread_pool_init(int num_threads)
{
    ThreadPool *pool = calloc(1, sizeof(*pool));
    if (!pool)
    {
        perror("malloc thread pool failed");
        exit(EXIT_FAILURE);
    }

    pool->job_queue = job_queue_init();
    pool->threads = calloc((size_t)num_threads, sizeof(*pool->threads));
    if (!pool->threads)
    {
        perror("malloc worker threads failed");
        exit(EXIT_FAILURE);
    }
    pool->num_threads = num_threads;

    for (int i = 0; i < num_threads; i++)
    {
        if (pthread_create(&pool->threads[i], NULL, worker_thread, pool) != 0)
        {
            perror("pthread_create failed");
            exit(EXIT_FAILURE);
        }
    }

    thread_pool = pool;
    return pool;
}

void thread_pool_destroy(ThreadPool *pool)
{
    if (!pool)
    {
        return;
    }

    job_queue_shutdown(pool->job_queue);
    for (int i = 0; i < pool->num_threads; i++)
    {
        pthread_join(pool->threads[i], NULL);
    }

    pthread_mutex_destroy(&pool->job_queue->mutex);
    pthread_cond_destroy(&pool->job_queue->cond);
    free(pool->job_queue);
    free(pool->threads);
    free(pool);
    thread_pool = NULL;
}

void job_queue_shutdown(JobQueue *q)
{
    pthread_mutex_lock(&q->mutex);
    q->shutdown = 1;
    pthread_cond_broadcast(&q->cond);
    pthread_mutex_unlock(&q->mutex);
}

// Initialize the task queue
JobQueue *job_queue_init(void)
{
    JobQueue *q = malloc(sizeof(JobQueue));
    if (!q)
    {
        perror("malloc job queue failed");
        exit(EXIT_FAILURE);
    }
    q->head = q->tail = NULL;
    q->shutdown = 0;
    pthread_mutex_init(&q->mutex, NULL);
    pthread_cond_init(&q->cond, NULL);
    return q;
}

// Push a task to the queue (thread-safe)
void job_queue_enqueue(JobQueue *q, int client_fd, const char *data, size_t len)
{
    Job *job = malloc(sizeof(Job));
    if (!job)
    {
        perror("malloc job failed");
        return;
    }
    job->client_fd = client_fd;
    job->len = len;
    job->data = malloc(len);

    if (!job->data)
    {
        perror("malloc payload buffer failed");
        free(job);
        return;
    }

    // Binary-safe payload copy
    memcpy(job->data, data, len);
    job->next = NULL;

    pthread_mutex_lock(&q->mutex);
    if (q->tail == NULL)
    {
        q->head = q->tail = job;
    }
    else
    {
        q->tail->next = job;
        q->tail = job;
    }

    // Signal one waiting worker thread
    pthread_cond_signal(&q->cond);
    pthread_mutex_unlock(&q->mutex);
}

// Dequeue a task (blocks worker until a job is ready or pool shuts down)
int job_queue_dequeue(JobQueue *q, Job *out_job)
{
    pthread_mutex_lock(&q->mutex);
    while (q->head == NULL && !q->shutdown)
    {
        pthread_cond_wait(&q->cond, &q->mutex);
    }

    if (q->head == NULL && q->shutdown)
    {
        pthread_mutex_unlock(&q->mutex);
        return 0; // Signal worker thread termination
    }

    Job *job = q->head;
    *out_job = *job;
    q->head = q->head->next;
    if (q->head == NULL)
    {
        q->tail = NULL;
    }
    free(job);
    pthread_mutex_unlock(&q->mutex);
    return 1;
}