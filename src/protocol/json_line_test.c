/* 协作块 3：检查按行切开、超长、回复和配置读取。不连真实服务端。 */
#define _POSIX_C_SOURCE 200809L

#include "json_line.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

/*
 * @brief: 断言失败时打印原因并退出。测试用，正式程序不调用。
 * @param: cond 非 0 才算通过
 * @param: what 这句在检查什么，写在测试里
 */
static void need(int cond, const char *what) {
    if (!cond) {
        fprintf(stderr, "失败：%s\n", what);
        exit(1);
    }
}

/*
 * @brief: 取出下一条事件，并核对种类。
 * @param: ex 被测的收发状态
 * @param: kind 期望的事件种类
 * @param: part 期望 text 里包含的片段。不关心时传 NULL
 */
static void pop_kind(JsonExchange *ex, JsonExKind kind, const char *part) {
    JsonExEvent ev;
    need(json_exchange_pop(ex, &ev) == 1, "应该有一条事件");
    need(ev.kind == kind, "事件种类不对");
    if (part) {
        need(ev.text && strstr(ev.text, part), "事件正文不对");
    }
    json_ex_event_clear(&ev);
    need(json_exchange_pop(ex, &ev) == 0, "不应该还有事件");
}

/*
 * @brief: 半行、两行粘在一起、回车换行，都要切对。
 */
static void test_split(void) {
    JsonExchange *ex = json_exchange_new();
    const char *err = NULL;
    JsonExEvent ev;
    need(ex != NULL, "创建收发状态");
    need(json_exchange_feed(ex, "{\"a\":", 5, &err) == 0, "半行不应失败");
    need(json_exchange_pop(ex, &ev) == 0, "半行不能当成一条消息");
    need(json_exchange_feed(ex, "1}\r\n{\"b\":2}\n", 13, &err) == 0, "补齐并再来一行");
    need(json_exchange_pop(ex, &ev) == 1, "第一行");
    need(ev.kind == JSON_EX_INCOMING, "第一行是正文");
    need(ev.text && strcmp(ev.text, "{\"a\":1}") == 0, "回车应被去掉");
    json_ex_event_clear(&ev);
    pop_kind(ex, JSON_EX_INCOMING, "{\"b\":2}");
    json_exchange_free(ex);
}

/*
 * @brief: 前面有一条正常消息时，后面的超长行不能把正常消息一起丢掉。
 */
static void test_too_long(void) {
    JsonExchange *ex = json_exchange_new();
    const char *err = NULL;
    char *big;
    size_t i;
    JsonExEvent ev;
    const char *head = "{\"a\":1}\n";
    need(ex != NULL, "创建收发状态");
    big = (char *)malloc(JSON_LINE_MAX + 8);
    need(big != NULL, "分配超长缓冲");
    memcpy(big, head, strlen(head));
    for (i = 0; i < JSON_LINE_MAX + 1; i++) {
        big[strlen(head) + i] = 'b';
    }
    need(json_exchange_feed(ex, big, strlen(head) + JSON_LINE_MAX + 1, &err) == -1, "超长应失败");
    need(err && strstr(err, "超长"), "超长要有原因");
    need(json_exchange_pop(ex, &ev) == 1, "超长前的完整行还要能取出");
    need(ev.kind == JSON_EX_INCOMING && ev.text && strcmp(ev.text, "{\"a\":1}") == 0, "完整行内容");
    json_ex_event_clear(&ev);
    need(json_exchange_feed(ex, "{\"c\":3}\n", 8, &err) == 0, "超长之后还能继续收");
    pop_kind(ex, JSON_EX_INCOMING, "{\"c\":3}");
    free(big);
    json_exchange_free(ex);
}

/*
 * @brief: 没连上、空行、回复形状、对端拒绝，发送方都要能分辨。
 */
static void test_send_result(void) {
    JsonExchange *ex = json_exchange_new();
    const char *err = NULL;
    JsonExEvent ev;
    need(ex != NULL, "创建收发状态");
    need(json_exchange_check_send(ex, 0, "{\"a\":1}", &err) == -1, "没连上不能发");
    need(err && strstr(err, "没有连接"), "没连上的原因");
    need(json_exchange_check_send(ex, 1, "", &err) == 1, "空行忽略");
    need(json_exchange_check_send(ex, 1, "{\"ok\":true}", &err) == -1, "ok 字段不能当正文");
    need(json_exchange_check_send(ex, 1, "not-json", &err) == 0, "非法 JSON 仍要发给对端判断");
    json_exchange_mark_waiting(ex);
    need(json_exchange_check_send(ex, 1, "{\"a\":1}", &err) == -1, "上一条没回复不能再发");
    need(json_exchange_feed(ex, "not-json\n", 9, &err) == 0, "对端的非法行");
    need(json_exchange_pop(ex, &ev) == 1 && ev.kind == JSON_EX_BAD_LINE, "非法行不是自己的回复");
    json_ex_event_clear(&ev);
    need(json_exchange_waiting(ex) == 1, "非法行不能把等待清掉");
    need(json_exchange_feed(ex, "{\"peer\":1}\n", 11, &err) == 0, "等待期间对端仍可发正文");
    need(json_exchange_pop(ex, &ev) == 1 && ev.kind == JSON_EX_INCOMING, "同时发来的正文");
    json_ex_event_clear(&ev);
    need(json_exchange_waiting(ex) == 1, "对端正文不能当成自己的回复");
    need(json_exchange_feed(ex, "{\"ok\":false,\"error\":\"invalid json\"}\n", 36, &err) == 0, "失败回复");
    pop_kind(ex, JSON_EX_SEND_FAIL, "对方返回失败：invalid json");
    need(json_exchange_waiting(ex) == 0, "失败回复之后不再等待");
    need(json_exchange_feed(ex, "{\"ok\":true}\n", 12, &err) == 0, "没有在等时的回复");
    pop_kind(ex, JSON_EX_STRAY_REPLY, NULL);
    need(json_exchange_check_send(ex, 1, "{\"from\":1}", &err) == 0, "可以再发");
    json_exchange_mark_waiting(ex);
    need(json_exchange_peer_gone(ex) == 1, "断开时要把等待中的发送标成失败");
    need(json_exchange_waiting(ex) == 0, "断开后不再等待");
    json_exchange_free(ex);
}

/*
 * @brief: 收到正文要回 ok，收到非法行要回失败。用一对本地套接字，不经过网卡。
 */
static void test_act_reply(void) {
    int sv[2];
    JsonExEvent ev;
    char *shown = NULL;
    char buf[128];
    ssize_t n;
    need(socketpair(AF_UNIX, SOCK_STREAM, 0, sv) == 0, "建立套接字对");
    ev.kind = JSON_EX_INCOMING;
    ev.text = (char *)malloc(8);
    need(ev.text != NULL, "分配正文");
    memcpy(ev.text, "{\"a\":1}", 8);
    need(json_exchange_act(sv[0], &ev, &shown) == 0, "回复正文");
    need(shown && strstr(shown, "收到消息") && strstr(shown, "{\"a\":1}"), "提示里要有正文");
    free(shown);
    n = read(sv[1], buf, sizeof buf - 1);
    need(n > 0, "要读到回复");
    buf[n] = '\0';
    need(strcmp(buf, "{\"ok\":true}\n") == 0, "正文的回复应是 ok true");
    ev.kind = JSON_EX_BAD_LINE;
    ev.text = NULL;
    need(json_exchange_act(sv[0], &ev, &shown) == 0, "回复非法行");
    need(shown && strstr(shown, "无效"), "非法行要有提示");
    free(shown);
    n = read(sv[1], buf, sizeof buf - 1);
    need(n > 0, "要读到失败回复");
    buf[n] = '\0';
    need(strcmp(buf, "{\"ok\":false,\"error\":\"invalid json\"}\n") == 0, "非法行的回复");
    close(sv[0]);
    close(sv[1]);
}

/*
 * @brief: 配置文件能读出 host 和 port，注释行跳过。
 */
static void test_conf(void) {
    const char *path = "json_line_test.conf";
    FILE *fp = fopen(path, "w");
    char buf[64];
    need(fp != NULL, "写临时配置");
    fputs("# 注释\nport=18080\nhost=127.0.0.1\n", fp);
    fclose(fp);
    need(signcast_conf_get(path, "port", buf, sizeof buf) == 0, "读端口");
    need(strcmp(buf, "18080") == 0, "端口值");
    need(signcast_conf_get(path, "host", buf, sizeof buf) == 0, "读地址");
    need(strcmp(buf, "127.0.0.1") == 0, "地址值");
    need(signcast_conf_get(path, "missing", buf, sizeof buf) != 0, "没有的键应失败");
    remove(path);
}

/*
 * @brief: 跑完全部检查。失败时进程以非 0 退出。
 * @param: argc 未使用。测试不读命令行
 * @param: argv 未使用
 * @retval: 0 全部通过
 */
int main(int argc, char **argv) {
    (void)argc;
    (void)argv;
    test_split();
    test_too_long();
    test_send_result();
    test_act_reply();
    test_conf();
    printf("json_line_test 通过\n");
    return 0;
}
