# 高并发 HTTP 静态文件服务器

基于 **epoll + 线程池 + sendfile** 的高并发静态文件服务器，纯 C99 实现，运行于 Linux。采用 Reactor 事件驱动模型，主线程负责 I/O 事件分发，工作线程负责请求处理，文件正文通过零拷贝发送。

## 功能特性

- **epoll I/O 多路复用**：水平触发（LT），单线程事件循环统一管理监听 fd 与连接 fd。
- **线程池**：预创建固定数量工作线程，环形任务队列缓冲连接；互斥锁 + 两个条件变量实现生产者-消费者同步，避免竞态与空转。
- **sendfile 零拷贝**：静态文件由内核直接发送到 socket，不经过用户态缓冲区，减少数据拷贝与上下文切换。
- **HTTP 静态资源服务**：
  - 解析 GET 请求行与 URL；
  - URL 到 `www` 目录的文件映射，访问目录时返回默认首页 `index.html`；
  - 按扩展名返回对应 `Content-Type`（html/css/js/jpg/png/txt 等）；
  - 返回 200 / 400 / 403 / 404 / 405 等状态码；
  - 拦截包含 `..` 的路径，防范路径穿越攻击。
- **网络健壮性**：`SO_REUSEADDR` 地址复用，避免重启时端口占用。

## 目录结构

```
http-server/
├── Makefile
├── include/
│   ├── common.h        # 公共常量与头文件
│   ├── network.h       # 监听 socket 接口
│   ├── http.h          # HTTP 处理接口
│   ├── thread_pool.h   # 线程池接口与任务结构
│   └── log.h
├── src/
│   ├── main.c          # epoll 事件循环与任务分发
│   ├── network.c       # socket/bind/listen
│   ├── http.c          # 请求解析、响应与 sendfile
│   ├── thread_pool.c   # 线程池、环形队列与同步原语
│   └── log.c
└── www/                # 静态文件根目录
    ├── index.html
    ├── page2.html
    └── test.txt
```

## 编译与运行

环境：Linux + gcc + make。

```bash
make            # 编译，生成可执行文件 server
./server        # 启动，默认监听 8080 端口
```

本机验证：

```bash
curl -v http://127.0.0.1:8080/
curl http://127.0.0.1:8080/test.txt
```

也可用浏览器访问 `http://<虚拟机IP>:8080/`。

## 压力测试

使用 ApacheBench（ab），在虚拟机本机回环地址测试 96 字节的 `test.txt`：

```bash
ab -n 10000 -c 100 http://127.0.0.1:8080/test.txt
```

结果（4 工作线程、100 并发、10000 请求）：

- Complete requests：10000，**Failed requests：0**
- Requests per second：约 **13394 QPS**
- 单请求平均耗时约 7.5 ms，最大约 19 ms

> 注：该数据为虚拟机回环、小文件场景下的结果，用于验证并发模型的正确性与处理能力。

## 技术要点

- 并发模型：epoll（Reactor）+ 线程池（生产者-消费者）。
- 同步机制：`pthread_mutex_t` 保护共享任务队列，`pthread_cond_t`（非空 / 非满）协调主线程与工作线程。
- 零拷贝：`sendfile` 在内核态完成文件到套接字的传输。
- 当前为短连接模型（响应头 `Connection: close`），每个请求处理完即关闭连接。
