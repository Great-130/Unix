#ifndef COMMON_H
#define COMMON_H

/* 公共头文件与全局常量，各模块统一包含 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <unistd.h>
#include <errno.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#define SERVER_PORT 8080   /* 监听端口 */
#define BUF_SIZE    1024   /* 读写缓冲区大小 */
#define BACKLOG     128    /* 监听队列长度 */

#endif /* COMMON_H */
