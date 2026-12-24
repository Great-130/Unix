#ifndef HTTP_H
#define HTTP_H

/*
 * 处理一个已连接客户端的 HTTP 事务：
 * 读取请求、解析（M3 完善）、构造并写回响应。
 * 参数 conn_fd：已建立的连接 fd。
 * 说明：本函数不负责 close，由调用方统一关闭。
 */
void handle_http_request(int conn_fd);

#endif /* HTTP_H */
