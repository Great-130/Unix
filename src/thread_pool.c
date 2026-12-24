#include "common.h"
#include "thread_pool.h"
#include "http.h"
#include <pthread.h>

#define QUEUE_CAPACITY 1024   /* 环形任务队列容量 */

struct thread_pool {
    task_t tasks[QUEUE_CAPACITY];  /* 环形任务队列 */
    int head;                      /* 下一个取任务的位置 */
    int tail;                      /* 下一个放任务的位置 */
    int count;                     /* 队列中当前任务数 */

    pthread_t *workers;
    int worker_count;

    pthread_mutex_t lock;
    pthread_cond_t not_empty;      /* 唤醒工作线程：有活了 */
    pthread_cond_t not_full;       /* 唤醒主线程：队列有空位 */

    int shutdown;                  /* 关闭标志 */
};

/* 工作线程主循环：不断取任务并处理 */
static void *worker_loop(void *arg)
{
    thread_pool_t *pool = (thread_pool_t *)arg;

    while (1) {
        pthread_mutex_lock(&pool->lock);

        /* 队列空且未关闭：睡眠等待，wait 会自动释放锁 */
        while (pool->count == 0 && !pool->shutdown)
            pthread_cond_wait(&pool->not_empty, &pool->lock);

        /* 已关闭且队列已空：线程退出 */
        if (pool->shutdown && pool->count == 0) {
            pthread_mutex_unlock(&pool->lock);
            break;
        }

        /* 取走一个任务 */
        task_t task = pool->tasks[pool->head];
        pool->head = (pool->head + 1) % QUEUE_CAPACITY;
        pool->count--;
        pthread_cond_signal(&pool->not_full);
        pthread_mutex_unlock(&pool->lock);

        /* 在锁外执行实际 HTTP 处理，避免长时间占用锁 */
        handle_http_request(task.conn_fd);
        close(task.conn_fd);
    }
    return NULL;
}

thread_pool_t *thread_pool_create(int thread_count)
{
    thread_pool_t *pool = calloc(1, sizeof(thread_pool_t));
    if (pool == NULL) {
        perror("calloc pool");
        return NULL;
    }

    pool->workers = calloc(thread_count, sizeof(pthread_t));
    if (pool->workers == NULL) {
        perror("calloc workers");
        free(pool);
        return NULL;
    }
    pool->worker_count = thread_count;

    pthread_mutex_init(&pool->lock, NULL);
    pthread_cond_init(&pool->not_empty, NULL);
    pthread_cond_init(&pool->not_full, NULL);

    /* 预创建工作线程 */
    for (int i = 0; i < thread_count; i++) {
        if (pthread_create(&pool->workers[i], NULL, worker_loop, pool) != 0) {
            perror("pthread_create worker");
            pool->shutdown = 1;
            pthread_cond_broadcast(&pool->not_empty);
            for (int j = 0; j < i; j++)
                pthread_join(pool->workers[j], NULL);
            free(pool->workers);
            free(pool);
            return NULL;
        }
    }

    return pool;
}

int thread_pool_submit(thread_pool_t *pool, int conn_fd)
{
    pthread_mutex_lock(&pool->lock);

    /* 队列满则等待空位 */
    while (pool->count == QUEUE_CAPACITY && !pool->shutdown)
        pthread_cond_wait(&pool->not_full, &pool->lock);

    if (pool->shutdown) {
        pthread_mutex_unlock(&pool->lock);
        return -1;
    }

    pool->tasks[pool->tail].conn_fd = conn_fd;
    pool->tail = (pool->tail + 1) % QUEUE_CAPACITY;
    pool->count++;
    pthread_cond_signal(&pool->not_empty);
    pthread_mutex_unlock(&pool->lock);

    return 0;
}

void thread_pool_destroy(thread_pool_t *pool)
{
    pthread_mutex_lock(&pool->lock);
    pool->shutdown = 1;
    pthread_cond_broadcast(&pool->not_empty);
    pthread_cond_broadcast(&pool->not_full);
    pthread_mutex_unlock(&pool->lock);

    /* 等待所有工作线程退出 */
    for (int i = 0; i < pool->worker_count; i++)
        pthread_join(pool->workers[i], NULL);

    pthread_mutex_destroy(&pool->lock);
    pthread_cond_destroy(&pool->not_empty);
    pthread_cond_destroy(&pool->not_full);
    free(pool->workers);
    free(pool);
}
