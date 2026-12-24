#include "common.h"
#include "network.h"
#include "thread_pool.h"
#include <sys/epoll.h>

#define WORKER_THREADS 4
#define MAX_EVENTS 1024   /* 一次 epoll_wait 最多处理的事件数 */

int main(void)
{
    /* 1. 创建监听 socket */
    int listen_fd = create_listen_socket(SERVER_PORT);
    if (listen_fd < 0)
        return EXIT_FAILURE;

    /* 2. 创建线程池 */
    thread_pool_t *pool = thread_pool_create(WORKER_THREADS);
    if (pool == NULL) {
        close(listen_fd);
        return EXIT_FAILURE;
    }

    /* 3. 创建 epoll 实例 */
    int epfd = epoll_create1(0);
    if (epfd < 0) {
        perror("epoll_create1 failed");
        close(listen_fd);
        return EXIT_FAILURE;
    }

    /* 4. 把 listen_fd 注册进 epoll，监听可读事件 */
    struct epoll_event ev;
    ev.events = EPOLLIN;        /* 水平触发 LT（默认），数据可读时通知 */
    ev.data.fd = listen_fd;
    if (epoll_ctl(epfd, EPOLL_CTL_ADD, listen_fd, &ev) < 0) {
        perror("epoll_ctl add listen failed");
        close(epfd);
        close(listen_fd);
        return EXIT_FAILURE;
    }

    printf("服务器启动（epoll），监听端口 %d，工作线程 %d 个...\n",
           SERVER_PORT, WORKER_THREADS);

    struct epoll_event events[MAX_EVENTS];

    /* 5. epoll 事件循环 */
    while (1) {
        /* timeout=-1：没有事件时永久阻塞，不占用 CPU */
        int nready = epoll_wait(epfd, events, MAX_EVENTS, -1);
        if (nready < 0) {
            perror("epoll_wait failed");
            continue;
        }

        for (int i = 0; i < nready; i++) {
            int fd = events[i].data.fd;

            if (fd == listen_fd) {
                /* 事件来自监听 fd：有新连接，accept 后注册进 epoll */
                struct sockaddr_in caddr;
                socklen_t clen = sizeof(caddr);
                int conn_fd = accept(listen_fd,
                                     (struct sockaddr *)&caddr, &clen);
                if (conn_fd < 0) {
                    perror("accept failed");
                    continue;
                }

                struct epoll_event cev;
                cev.events = EPOLLIN;
                cev.data.fd = conn_fd;
                if (epoll_ctl(epfd, EPOLL_CTL_ADD, conn_fd, &cev) < 0) {
                    perror("epoll_ctl add conn failed");
                    close(conn_fd);
                    continue;
                }
                printf("新连接注册，conn_fd=%d\n", conn_fd);
            } else {
                /* 事件来自连接 fd：数据可读。
                 * 先从 epoll 摘除，再交给线程池独占处理，
                 * 避免 LT 下重复通知、重复提交。 */
                epoll_ctl(epfd, EPOLL_CTL_DEL, fd, NULL);

                if (thread_pool_submit(pool, fd) != 0) {
                    perror("submit failed");
                    close(fd);
                }
            }
        }
    }

    thread_pool_destroy(pool);
    close(epfd);
    close(listen_fd);
    return 0;
}
