#ifndef NETWORK_H
#define NETWORK_H

/*
 * 创建并配置一个监听 socket：
 * 包含 socket / setsockopt / bind / listen 四步。
 * 参数 port：监听端口。
 * 返回值：成功返回监听 fd，失败返回 -1。
 */
int create_listen_socket(int port);

#endif /* NETWORK_H */
