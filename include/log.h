#ifndef LOG_H
#define LOG_H

/* 日志模块（M8 里程碑实现） */

/* 初始化日志，path 为日志文件路径 */
void log_init(const char *path);

/* 输出一条 info 级日志，用法同 printf */
void log_info(const char *fmt, ...);

#endif /* LOG_H */
