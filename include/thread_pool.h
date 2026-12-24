#ifndef THREAD_POOL_H
#define THREAD_POOL_H

/*
 * 线程池模块（M4）。
 * 内部包含：预创建的工作线程、环形任务队列、
 * 互斥锁 mutex、条件变量 cond。
 */

/* 一个任务：当前只需要连接 fd，后续可扩展字段 */
typedef struct {
    int conn_fd;
} task_t;

typedef struct thread_pool thread_pool_t;

/* 创建含 thread_count 个工作线程的线程池，失败返回 NULL */
thread_pool_t *thread_pool_create(int thread_count);

/*
 * 提交一个连接任务到队列。
 * 队列满时阻塞等待空位。
 * 成功返回 0，关闭或出错返回 -1。
 */
int thread_pool_submit(thread_pool_t *pool, int conn_fd);

/* 销毁线程池：通知所有工作线程退出并回收资源 */
void thread_pool_destroy(thread_pool_t *pool);

#endif /* THREAD_POOL_H */
