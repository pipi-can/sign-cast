/*
 * 协作块 3 的设备后台。
 * 按配置连上服务端，两边都可以发一行 JSON，并知道没有发出去。
 * 不做注册、心跳、素材下载和屏幕显示。连接、读套接字、读标准输入都在这一个线程里。
 */
#define _POSIX_C_SOURCE 200809L

#include "json_line.h"

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

/* 还没开始连、正在等连接结果、已经连上。CONNECTING 时套接字还不能拿来收发正文。 */
enum {
    LINK_DOWN = 0,
    LINK_CONNECTING = 1,
    LINK_UP = 2
};

/*
 * @brief: 打印一行并立刻刷出。人和测试程序看的就是这些句子。
 * @param: text 已经拼好的一行，不含换行
 */
static void say(const char *text) {
    printf("%s\n", text);
    fflush(stdout);
}

/*
 * @brief: 关掉到服务端的套接字，并清掉没读完的半行。
 * @param: fd 套接字。没有连接时是 -1，函数会改回 -1
 * @param: state 连接状态，函数会改成 LINK_DOWN
 * @param: ex 这台连接的收发状态
 * @param: quiet_fail 失败提示是否已经说过。断开后清成 0，下次重连再告诉用户
 * @param: announce_send_fail 1 表示如果自己还在等回复，要补一句发送失败
 */
static void close_link(int *fd, int *state, JsonExchange *ex, int *quiet_fail,
                       int announce_send_fail) {
    if (*fd >= 0) {
        close(*fd);
        *fd = -1;
    }
    *state = LINK_DOWN;
    if (announce_send_fail && json_exchange_peer_gone(ex)) {
        say("发送失败：没有连接");
    } else {
        json_exchange_peer_gone(ex);
    }
    *quiet_fail = 0;
    say("与服务端断开");
}

/*
 * @brief: 发起一次非阻塞连接。连上之前不能把进程卡住，否则用户输入的失败提示出不来。
 * @param: addr 启动时从配置解析好的 IPv4 地址
 * @param: host 配置里的地址原文，只用来打印
 * @param: port 配置里的端口，只用来打印
 * @param: state 输出新的连接状态
 * @param: quiet_fail 同一次连不上只打印一次。函数会按结果改它
 * @retval: 套接字；失败返回 -1，此时 state 为 LINK_DOWN
 */
static int start_connect(const struct sockaddr_in *addr, const char *host, int port,
                         int *state, int *quiet_fail) {
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    int flags;
    if (fd < 0) {
        *state = LINK_DOWN;
        return -1;
    }
    flags = fcntl(fd, F_GETFL, 0);
    if (flags < 0 || fcntl(fd, F_SETFL, flags | O_NONBLOCK) != 0) {
        close(fd);
        *state = LINK_DOWN;
        return -1;
    }
    if (!*quiet_fail) {
        printf("正在连接 %s:%d\n", host, port);
        fflush(stdout);
    }
    if (connect(fd, (const struct sockaddr *)addr, sizeof(*addr)) == 0) {
        /* 本地立刻连上时改回阻塞，后面按阻塞方式写完整行。 */
        fcntl(fd, F_SETFL, flags & ~O_NONBLOCK);
        *state = LINK_UP;
        *quiet_fail = 0;
        say("已连上服务端");
        return fd;
    }
    if (errno == EINPROGRESS) {
        *state = LINK_CONNECTING;
        return fd;
    }
    close(fd);
    *state = LINK_DOWN;
    if (!*quiet_fail) {
        say("连接失败：连不上");
    }
    *quiet_fail = 1;
    return -1;
}

/*
 * @brief: 非阻塞 connect 有结果了。成功就改成阻塞套接字，失败就关掉。
 * @param: fd 正在连接的套接字
 * @param: state 连接状态
 * @param: quiet_fail 同一次失败只提示一次
 */
static void finish_connect(int *fd, int *state, int *quiet_fail) {
    int soerr = 0;
    socklen_t sl = sizeof soerr;
    int flags;
    if (getsockopt(*fd, SOL_SOCKET, SO_ERROR, &soerr, &sl) != 0 || soerr != 0) {
        close(*fd);
        *fd = -1;
        *state = LINK_DOWN;
        if (!*quiet_fail) {
            say("连接失败：连不上");
        }
        *quiet_fail = 1;
        return;
    }
    flags = fcntl(*fd, F_GETFL, 0);
    if (flags >= 0) {
        fcntl(*fd, F_SETFL, flags & ~O_NONBLOCK);
    }
    *state = LINK_UP;
    *quiet_fail = 0;
    say("已连上服务端");
}

/*
 * @brief: 把用户刚输入的一行写给服务端。还在连接中算没有连接。
 * @param: fd 套接字
 * @param: state 连接状态。只有 LINK_UP 才算连上
 * @param: ex 收发状态
 * @param: quiet_fail 写失败断开时交给 close_link
 * @param: line 不含换行的一行，来自标准输入
 */
static void on_user_line(int *fd, int *state, JsonExchange *ex, int *quiet_fail,
                         const char *line) {
    const char *err = NULL;
    int connected = (*state == LINK_UP && *fd >= 0);
    int rc = json_exchange_check_send(ex, connected, line, &err);
    if (rc == 1) {
        return;
    }
    if (rc < 0) {
        printf("发送失败：%s\n", err ? err : "没有发出去");
        fflush(stdout);
        return;
    }
    if (json_line_write_all(*fd, line, strlen(line)) != 0 ||
        json_line_write_all(*fd, "\n", 1) != 0) {
        say("发送失败：没有连接");
        close_link(fd, state, ex, quiet_fail, 0);
        return;
    }
    json_exchange_mark_waiting(ex);
}

/*
 * @brief: 读服务端套接字，按行处理正文和回复。
 * @param: fd 已连上的套接字
 * @param: state 连接状态
 * @param: ex 收发状态
 * @param: quiet_fail 断开时交给 close_link
 */
static void pump_socket(int *fd, int *state, JsonExchange *ex, int *quiet_fail) {
    char tmp[4096];
    ssize_t n = read(*fd, tmp, sizeof tmp);
    const char *err = NULL;
    int rc;
    if (n < 0) {
        if (errno == EINTR) {
            return;
        }
        close_link(fd, state, ex, quiet_fail, 1);
        return;
    }
    if (n == 0) {
        close_link(fd, state, ex, quiet_fail, 1);
        return;
    }
    rc = json_exchange_feed(ex, tmp, (size_t)n, &err);
    while (*state == LINK_UP && *fd >= 0) {
        JsonExEvent ev;
        char *shown = NULL;
        int arc;
        if (!json_exchange_pop(ex, &ev)) {
            break;
        }
        arc = json_exchange_act(*fd, &ev, &shown);
        if (shown) {
            say(shown);
            free(shown);
        }
        if (arc != 0) {
            close_link(fd, state, ex, quiet_fail, 1);
            break;
        }
    }
    if (rc != 0 && *state == LINK_UP) {
        if (json_exchange_waiting(ex)) {
            printf("发送失败：%s\n", err ? err : "收到超长行，连接已断开");
            fflush(stdout);
        } else if (err) {
            say(err);
        }
        close_link(fd, state, ex, quiet_fail, 0);
    }
}

/*
 * @brief: 读标准输入。每完整的一行都尝试发给服务端。
 * @param: fd 套接字
 * @param: state 连接状态
 * @param: ex 收发状态
 * @param: quiet_fail 交给 on_user_line
 * @param: in 标准输入的按行缓冲
 * @param: stdin_on 读到结尾时改成 0，避免 poll 空转
 */
static void pump_stdin(int *fd, int *state, JsonExchange *ex, int *quiet_fail,
                       JsonLineBuf *in, int *stdin_on) {
    char tmp[4096];
    ssize_t n = read(STDIN_FILENO, tmp, sizeof tmp);
    int rc;
    if (n < 0) {
        if (errno == EINTR) {
            return;
        }
        n = 0;
    }
    if (n == 0) {
        *stdin_on = 0;
        return;
    }
    rc = json_line_buf_append(in, tmp, (size_t)n);
    for (;;) {
        char *one = NULL;
        if (!json_line_buf_pop(in, &one)) {
            break;
        }
        on_user_line(fd, state, ex, quiet_fail, one);
        free(one);
    }
    if (rc != 0) {
        say("发送失败：这一行太长");
    }
}

/*
 * @brief: 读出 host 和 port，并做成 IPv4 地址。只支持点分 IPv4，不解析域名。
 * @param: path 配置文件路径，来自 argv 或默认的 agent.conf
 * @param: host 调用方分配的缓冲区，用来留一份地址原文
 * @param: host_len host 的字节数
 * @param: port 输出端口
 * @param: addr 输出套接字地址，后面重连都用它
 * @retval: 0 成功；-1 配置不对
 */
static int load_target(const char *path, char *host, size_t host_len, int *port,
                       struct sockaddr_in *addr) {
    char port_buf[16];
    char *end = NULL;
    long value;
    memset(addr, 0, sizeof(*addr));
    if (signcast_conf_get(path, "host", host, host_len) != 0 ||
        signcast_conf_get(path, "port", port_buf, sizeof port_buf) != 0) {
        return -1;
    }
    value = strtol(port_buf, &end, 10);
    if (!end || end == port_buf || *end != '\0' || value < 1 || value > 65535) {
        return -1;
    }
    *port = (int)value;
    addr->sin_family = AF_INET;
    addr->sin_port = htons((unsigned short)*port);
    /* shortcut: 只支持 IPv4 数字地址。要域名时再加解析，不要在这里写死某个 IP。 */
    if (inet_pton(AF_INET, host, &addr->sin_addr) != 1) {
        return -1;
    }
    return 0;
}

/*
 * @brief: 连上服务端并一直运行，断线后大约每秒再试一次。
 * @param: argc 命令行参数个数
 * @param: argv argv[1] 可选，是配置文件路径。不写就用当前目录的 agent.conf
 * @retval: 0 正常离开；1 配置不对；2 用法不对
 */
int main(int argc, char **argv) {
    const char *path;
    char host[256];
    int port = 0;
    struct sockaddr_in addr;
    int fd = -1;
    int state = LINK_DOWN;
    int quiet_fail = 0;
    int stdin_on = 1;
    time_t last_try = 0;
    JsonExchange *ex;
    JsonLineBuf *inbuf;
    if (argc > 2) {
        fprintf(stderr, "用法：signcast-agent [配置文件]\n默认读取当前目录的 agent.conf，里面写 host=127.0.0.1 和 port=8000\n");
        return 2;
    }
    path = (argc == 2) ? argv[1] : "agent.conf";
    if (load_target(path, host, sizeof host, &port, &addr) != 0) {
        fprintf(stderr, "读不到 %s 里的 host 和 port，或 host 不是 IPv4。格式是 host=127.0.0.1 和 port=8000。\n", path);
        return 1;
    }
    signal(SIGPIPE, SIG_IGN);
    ex = json_exchange_new();
    inbuf = json_line_buf_new();
    if (!ex || !inbuf) {
        fprintf(stderr, "准备连接失败。\n");
        return 1;
    }
    for (;;) {
        struct pollfd pf[2];
        int stdin_slot = -1;
        int sock_slot = -1;
        int np = 0;
        int pr;
        time_t now;
        if (state == LINK_DOWN) {
            now = time(NULL);
            if (now != last_try) {
                last_try = now;
                fd = start_connect(&addr, host, port, &state, &quiet_fail);
            }
        }
        /* 标准输入关掉之后不能再占第 0 槽，否则会把套接字事件看成键盘输入。 */
        if (stdin_on) {
            pf[np].fd = STDIN_FILENO;
            pf[np].events = POLLIN;
            pf[np].revents = 0;
            stdin_slot = np;
            np++;
        }
        if (fd >= 0) {
            pf[np].fd = fd;
            pf[np].events = (state == LINK_CONNECTING) ? POLLOUT : POLLIN;
            pf[np].revents = 0;
            sock_slot = np;
            np++;
        }
        pr = poll(pf, (nfds_t)np, 200);
        if (pr < 0) {
            if (errno == EINTR) {
                continue;
            }
            break;
        }
        if (stdin_slot >= 0 && (pf[stdin_slot].revents & (POLLIN | POLLHUP | POLLERR))) {
            pump_stdin(&fd, &state, ex, &quiet_fail, inbuf, &stdin_on);
        }
        if (sock_slot >= 0 && fd >= 0) {
            short rev = pf[sock_slot].revents;
            if (state == LINK_CONNECTING && (rev & (POLLOUT | POLLERR | POLLHUP))) {
                finish_connect(&fd, &state, &quiet_fail);
            } else if (state == LINK_UP && (rev & (POLLIN | POLLHUP | POLLERR))) {
                pump_socket(&fd, &state, ex, &quiet_fail);
            }
        }
    }
    if (fd >= 0) {
        close_link(&fd, &state, ex, &quiet_fail, 1);
    }
    json_exchange_free(ex);
    json_line_buf_free(inbuf);
    return 0;
}
