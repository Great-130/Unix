#include "common.h"
#include "http.h"
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/sendfile.h>

#define WEB_ROOT "www"   /* 静态文件根目录（相对运行目录） */

/* 根据文件扩展名返回对应的 Content-Type */
static const char *get_mime_type(const char *path)
{
    const char *dot = strrchr(path, '.');
    if (dot == NULL)
        return "application/octet-stream";

    if (strcmp(dot, ".html") == 0 || strcmp(dot, ".htm") == 0)
        return "text/html; charset=utf-8";
    if (strcmp(dot, ".css") == 0)
        return "text/css";
    if (strcmp(dot, ".js") == 0)
        return "application/javascript";
    if (strcmp(dot, ".jpg") == 0 || strcmp(dot, ".jpeg") == 0)
        return "image/jpeg";
    if (strcmp(dot, ".png") == 0)
        return "image/png";
    if (strcmp(dot, ".txt") == 0)
        return "text/plain; charset=utf-8";

    return "application/octet-stream";
}

/* 发送一个错误响应（404/403/400 等） */
static void send_error(int conn_fd, int code,
                       const char *reason, const char *msg)
{
    char body[256];
    int body_len = snprintf(body, sizeof(body),
        "<html><body><h1>%d %s</h1><p>%s</p></body></html>",
        code, reason, msg);

    char header[512];
    int header_len = snprintf(header, sizeof(header),
        "HTTP/1.1 %d %s\r\n"
        "Content-Type: text/html; charset=utf-8\r\n"
        "Content-Length: %d\r\n"
        "Connection: close\r\n"
        "\r\n",
        code, reason, body_len);

    write(conn_fd, header, header_len);
    write(conn_fd, body, body_len);
}

void handle_http_request(int conn_fd)
{
    /* 1. 读取请求（M3 假设请求头一次读完，M5 再处理半包） */
    char buf[BUF_SIZE];
    ssize_t n = read(conn_fd, buf, sizeof(buf) - 1);
    if (n <= 0) {
        if (n < 0)
            perror("read failed");
        return;
    }
    buf[n] = '\0';
    printf("收到请求：\n%s\n", buf);

    /* 2. 解析请求行：方法 + URL 路径 */
    char method[16], url[256];
    if (sscanf(buf, "%15s %255s", method, url) != 2) {
        send_error(conn_fd, 400, "Bad Request", "无法解析请求行");
        return;
    }

    if (strcmp(method, "GET") != 0) {
        send_error(conn_fd, 405, "Method Not Allowed", "仅支持 GET");
        return;
    }

    /* 3. 安全检查：拒绝路径穿越，防止 ../../etc/passwd */
    if (strstr(url, "..") != NULL) {
        send_error(conn_fd, 403, "Forbidden", "非法路径");
        return;
    }

    /* 4. 把 URL 映射到磁盘文件路径 */
    char file_path[512];
    if (strcmp(url, "/") == 0)
        snprintf(file_path, sizeof(file_path), "%s/index.html", WEB_ROOT);
    else
        snprintf(file_path, sizeof(file_path), "%s%s", WEB_ROOT, url);

    /* 5. 获取文件信息，不存在则 404 */
    struct stat st;
    if (stat(file_path, &st) < 0) {
        send_error(conn_fd, 404, "Not Found", "文件不存在");
        return;
    }
    /* 如果是目录，尝试返回其中的 index.html */
    if (S_ISDIR(st.st_mode)) {
        snprintf(file_path, sizeof(file_path), "%s/index.html", WEB_ROOT);
        if (stat(file_path, &st) < 0) {
            send_error(conn_fd, 404, "Not Found", "目录下没有 index.html");
            return;
        }
    }

    int file_fd = open(file_path, O_RDONLY);
    if (file_fd < 0) {
        send_error(conn_fd, 404, "Not Found", "无法打开文件");
        return;
    }

    /* 6. 发送响应头（Content-Type 与文件大小） */
    char header[512];
    int header_len = snprintf(header, sizeof(header),
        "HTTP/1.1 200 OK\r\n"
        "Content-Type: %s\r\n"
        "Content-Length: %ld\r\n"
        "Connection: close\r\n"
        "\r\n",
        get_mime_type(file_path), (long)st.st_size);
    write(conn_fd, header, header_len);

    /* 7. 用 sendfile 零拷贝发送文件正文：
     * 文件直接从内核送到 socket，不经过用户缓冲区。
     * offset 由系统调用自动更新，remaining 跟踪剩余字节。 */
    off_t offset = 0;
    size_t remaining = (size_t)st.st_size;
    ssize_t sent;
    while (remaining > 0 &&
           (sent = sendfile(conn_fd, file_fd, &offset, remaining)) > 0) {
        remaining -= (size_t)sent;
    }
    if (sent < 0)
        perror("sendfile failed");

    close(file_fd);
}
