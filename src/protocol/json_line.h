/*
 * 协作块 3 的一行 JSON。服务端和设备后台都调用这里，不要各自再写一套收发规则。
 * 线上长什么样见仓库根目录的 protocol/json_line.md。这些函数只给一个线程用，里面没有锁。
 */
#ifndef SIGNCAST_JSON_LINE_H
#define SIGNCAST_JSON_LINE_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* 一行正文最长 1 MiB，不含结尾的换行。超过就丢掉这一行并让调用方断开。 */
#define JSON_LINE_MAX (1024u * 1024u)

typedef struct JsonLineBuf JsonLineBuf;
typedef struct JsonExchange JsonExchange;

typedef enum JsonExKind {
    JSON_EX_NONE = 0,
    JSON_EX_INCOMING = 1,    /* 对端发来的正文 */
    JSON_EX_BAD_LINE = 2,    /* 对端这行不是合法 JSON */
    JSON_EX_SEND_OK = 3,     /* 自己发出的那行，对端已确认 */
    JSON_EX_SEND_FAIL = 4,   /* 自己发出的那行没有成功 */
    JSON_EX_STRAY_REPLY = 5  /* 收到回复，但自己没有在等 */
} JsonExKind;

typedef struct JsonExEvent {
    JsonExKind kind;
    char *text; /* 收到的正文或失败原因。用完交给 json_ex_event_clear */
} JsonExEvent;

/*
 * @brief: 做一个空的按行缓冲，用来切 stdin 里用户输入的行。
 * @retval: 新的缓冲。内存不够时返回 NULL
 */
JsonLineBuf *json_line_buf_new(void);

/*
 * @brief: 释放 json_line_buf_new 得到的缓冲。
 * @param: b 缓冲。NULL 也可以传，函数什么都不做
 */
void json_line_buf_free(JsonLineBuf *b);

/*
 * @brief: 把新读到的字节接进缓冲。完整行留在里面，等 json_line_buf_pop 取出。
 * @param: b 已创建的缓冲
 * @param: data 新字节，来自 read
 * @param: n data 的字节数
 * @retval: 0 接上了；-1 当前这行超过 1 MiB，不完整的那截已丢掉，前面的完整行还在
 */
int json_line_buf_append(JsonLineBuf *b, const char *data, size_t n);

/*
 * @brief: 取出一行。行尾的换行和回车不会留在结果里。
 * @param: b 缓冲
 * @param: line 成功时指向新分配的字符串，调用方 free
 * @retval: 1 取到一行；0 还没有完整的一行
 */
int json_line_buf_pop(JsonLineBuf *b, char **line);

/*
 * @brief: 做一套套接字上的收发状态。一台连接用一个。
 * @retval: 新的状态。内存不够时返回 NULL
 */
JsonExchange *json_exchange_new(void);

/*
 * @brief: 释放 json_exchange_new 得到的状态。
 * @param: ex 状态。NULL 也可以传
 */
void json_exchange_free(JsonExchange *ex);

/*
 * @brief: 自己是不是还在等对端的回复。
 * @param: ex 这台连接的状态
 * @retval: 1 正在等；0 没有在等
 */
int json_exchange_waiting(const JsonExchange *ex);

/*
 * @brief: 用户想发一行之前先问能不能发。不会真的写套接字。
 * @param: ex 这台连接的状态
 * @param: connected 现在有没有对端。1 有，0 没有。来自调用方自己的连接标记
 * @param: line 用户输入的一行，不含换行
 * @param: err 失败时指向一句中文原因。字面量，不要 free。失败时才有意义
 * @retval: 0 可以发送；1 空行，忽略；-1 不能发送
 */
int json_exchange_check_send(JsonExchange *ex, int connected, const char *line,
                             const char **err);

/*
 * @brief: 调用方已经把这一行写进套接字之后，标记成正在等回复。
 * @param: ex 这台连接的状态。必须是 check_send 刚返回 0 的那一个
 */
void json_exchange_mark_waiting(JsonExchange *ex);

/*
 * @brief: 对端断开了。清掉半行和“正在等回复”。
 * @param: ex 这台连接的状态
 * @retval: 1 断开时还有一条在等回复，调用方要告诉用户发送失败；0 没有
 */
int json_exchange_peer_gone(JsonExchange *ex);

/*
 * @brief: 把套接字上新读到的字节送进这台连接。
 * @param: ex 这台连接的状态
 * @param: data 新字节
 * @param: n 字节数
 * @param: err 超长时指向原因。字面量，不要 free
 * @retval: 0 正常；-1 超长，调用方应断开。超长前已经到齐的完整行仍可用 pop 取出
 */
int json_exchange_feed(JsonExchange *ex, const char *data, size_t n, const char **err);

/*
 * @brief: 取出一条已经到齐的事件。
 * @param: ex 这台连接的状态
 * @param: ev 调用方提供的事件槽。返回 1 时 kind 和 text 已填好
 * @retval: 1 有事件；0 没有
 */
int json_exchange_pop(JsonExchange *ex, JsonExEvent *ev);

/*
 * @brief: 释放事件里的 text。
 * @param: ev pop 得到的事件
 */
void json_ex_event_clear(JsonExEvent *ev);

/*
 * @brief: 按事件写回复，并做出要打印给用户的那一句。
 * @param: fd 已经连上的阻塞套接字。不需要写回复时可以是 -1
 * @param: ev pop 得到的事件。函数返回后 text 已被释放
 * @param: shown 成功分配时指向要打印的一行，调用方 free。没有句子时为 NULL
 * @retval: 0 处理完；-1 回复没写出去，调用方应断开
 */
int json_exchange_act(int fd, JsonExEvent *ev, char **shown);

/*
 * @brief: 把一块字节写完。调用方要先忽略 SIGPIPE，否则对端断开时进程会被杀掉。
 * @param: fd 阻塞套接字或管道
 * @param: data 要写的字节
 * @param: n 字节数
 * @retval: 0 写完；-1 写失败
 */
int json_line_write_all(int fd, const char *data, size_t n);

/*
 * @brief: 从配置文件里读一项。格式是一行一个 key=value，# 开头是注释。
 * @param: path 配置文件路径，来自命令行；用户没写时来自当前目录的默认文件
 * @param: key 键名，例如 port。不含等号
 * @param: out 调用方分配的缓冲区，用来接收值
 * @param: out_len out 的字节数，含结尾的 0
 * @retval: 0 找到了；-1 打不开、没有这个键，或值太长
 */
int signcast_conf_get(const char *path, const char *key, char *out, size_t out_len);

#ifdef __cplusplus
}
#endif

#endif
