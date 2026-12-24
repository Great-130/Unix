#include "common.h"
#include "network.h"

int create_listen_socket(int port)
{
    /* 创建 TCP socket */
    int listen_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (listen_fd < 0) {
        perror("socket failed");
        return -1;
    }

    /* 地址复用，避免重启时端口占用 */
    int opt = 1;
    if (setsockopt(listen_fd, SOL_SOCKET, SO_REUSEADDR,
                   &opt, sizeof(opt)) < 0) {
        perror("setsockopt failed");
        close(listen_fd);
        return -1;
    }

    /* 准备地址结构并 bind */
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    addr.sin_addr.s_addr = htonl(INADDR_ANY);

    if (bind(listen_fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("bind failed");
        close(listen_fd);
        return -1;
    }

    /* 开始监听 */
    if (listen(listen_fd, BACKLOG) < 0) {
        perror("listen failed");
        close(listen_fd);
        return -1;
    }

    return listen_fd;
}
