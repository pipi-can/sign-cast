/* 协作块 3：按行切开 JSON，并区分正文和回复。规则以仓库根目录 protocol/json_line.md 为准。 */
#define _POSIX_C_SOURCE 200809L

#include "json_line.h"

#include <errno.h>
#include <json-c/json.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

struct JsonLineBuf {
    char *data;
    size_t len; /* 缓冲里现有的字节数 */
    size_t cap; /* data 分配了多大 */
    size_t cur; /* 末尾这截还没遇到换行的正文有多长。前面可能已经有完整行，不能用 len 判断超长 */
};

struct JsonExchange {
    JsonLineBuf *buf; /* 套接字方向的按行缓冲 */
    int waiting;      /* 1 表示自己有一行已经写出，还在等回复 */
};

/*
 * @brief: 复制一份字符串。json-c 和输入行的生命周期都不交给调用方，所以要自己留一份。
 * @param: s 要复制的以 0 结尾的字符串
 * @retval: 新字符串，调用方 free。内存不够时返回 NULL
 */
static char *xdup(const char *s) {
    size_t n = strlen(s);
    char *p = (char *)malloc(n + 1);
    if (!p) {
        return NULL;
    }
    memcpy(p, s, n + 1);
    return p;
}

/*
 * @brief: 丢掉末尾还没换行的那截，完整行保留。超长时调用，避免半行留在下一次连接里。
 * @param: b 缓冲
 */
static void buf_drop_incomplete(JsonLineBuf *b) {
    size_t i = b->len;
    while (i > 0 && b->data[i - 1] != '\n') {
        i--;
    }
    b->len = i;
    b->cur = 0;
}

/*
 * @brief: 保证缓冲还能再放 need 个字节。need 是新的总长度，不是增量。
 * @param: b 缓冲
 * @param: need 需要的总容量
 * @retval: 0 够用；-1 内存不够，或超过一行上限
 */
static int buf_reserve(JsonLineBuf *b, size_t need) {
    size_t cap;
    char *p;
    if (need <= b->cap) {
        return 0;
    }
    if (need > JSON_LINE_MAX + 1) {
        return -1;
    }
    cap = b->cap ? b->cap : 256;
    while (cap < need) {
        if (cap > (JSON_LINE_MAX + 1) / 2) {
            cap = JSON_LINE_MAX + 1;
            break;
        }
        cap *= 2;
    }
    if (cap < need) {
        return -1;
    }
    p = (char *)realloc(b->data, cap);
    if (!p) {
        return -1;
    }
    b->data = p;
    b->cap = cap;
    return 0;
}

/*
 * @brief: 判断一整行是不是 JSON，以及它是不是回复。
 *         json-c 解析 null 时对象指针是 NULL，但错误码仍是 success，不能靠指针判断。
 * @param: line 不含换行的一行
 * @param: is_reply 输出。1 表示这是带布尔 ok 的对象
 * @param: ok_value 输出。仅 is_reply 为 1 时有效
 * @param: err 回复失败时写入 error 字段。可以为 NULL
 * @param: err_len err 的容量
 * @retval: 0 合法 JSON；-1 不是
 */
static int look_line(const char *line, int *is_reply, int *ok_value, char *err, size_t err_len) {
    size_t len;
    size_t end;
    struct json_tokener *tok;
    json_object *obj;
    enum json_tokener_error jerr;
    json_object *ok;
    *is_reply = 0;
    *ok_value = 0;
    if (err && err_len > 0) {
        err[0] = '\0';
    }
    if (!line) {
        return -1;
    }
    len = strlen(line);
    if (len == 0 || len > JSON_LINE_MAX || len > 2147483647u) {
        return -1;
    }
    tok = json_tokener_new();
    if (!tok) {
        return -1;
    }
    obj = json_tokener_parse_ex(tok, line, (int)len);
    jerr = json_tokener_get_error(tok);
    end = json_tokener_get_parse_end(tok);
    while (end < len && (line[end] == ' ' || line[end] == '\t')) {
        end++;
    }
    if (jerr != json_tokener_success || end != len) {
        json_object_put(obj);
        json_tokener_free(tok);
        return -1;
    }
    if (obj && json_object_is_type(obj, json_type_object) &&
        json_object_object_get_ex(obj, "ok", &ok) &&
        json_object_is_type(ok, json_type_boolean)) {
        *is_reply = 1;
        *ok_value = json_object_get_boolean(ok) ? 1 : 0;
        if (!*ok_value && err && err_len > 0) {
            json_object *eo = NULL;
            const char *s = "未知原因";
            if (json_object_object_get_ex(obj, "error", &eo) &&
                json_object_is_type(eo, json_type_string)) {
                const char *gs = json_object_get_string(eo);
                if (gs && gs[0]) {
                    s = gs;
                }
            }
            snprintf(err, err_len, "%s", s);
        }
    }
    json_object_put(obj);
    json_tokener_free(tok);
    return 0;
}

JsonLineBuf *json_line_buf_new(void) {
    JsonLineBuf *b = (JsonLineBuf *)calloc(1, sizeof(*b));
    return b;
}

void json_line_buf_free(JsonLineBuf *b) {
    if (!b) {
        return;
    }
    free(b->data);
    free(b);
}

int json_line_buf_append(JsonLineBuf *b, const char *data, size_t n) {
    size_t i;
    if (!b || (!data && n > 0)) {
        return -1;
    }
    for (i = 0; i < n; i++) {
        /* 正文已经到上限还不是换行，这一行超长。换行本身允许落在第 MAX 个字符后面。 */
        if (b->cur >= JSON_LINE_MAX && data[i] != '\n') {
            buf_drop_incomplete(b);
            return -1;
        }
        if (buf_reserve(b, b->len + 1) != 0) {
            buf_drop_incomplete(b);
            return -1;
        }
        b->data[b->len++] = data[i];
        if (data[i] == '\n') {
            b->cur = 0;
        } else {
            b->cur++;
        }
    }
    return 0;
}

int json_line_buf_pop(JsonLineBuf *b, char **line) {
    size_t i;
    size_t linelen;
    char *out;
    if (!b || !line) {
        return 0;
    }
    *line = NULL;
    for (i = 0; i < b->len; i++) {
        if (b->data[i] == '\n') {
            break;
        }
    }
    if (i == b->len) {
        return 0;
    }
    linelen = i;
    if (linelen > 0 && b->data[linelen - 1] == '\r') {
        linelen--;
    }
    out = (char *)malloc(linelen + 1);
    if (!out) {
        return 0;
    }
    if (linelen > 0) {
        memcpy(out, b->data, linelen);
    }
    out[linelen] = '\0';
    {
        size_t rest = b->len - (i + 1);
        if (rest > 0) {
            memmove(b->data, b->data + i + 1, rest);
        }
        b->len = rest;
    }
    *line = out;
    return 1;
}

JsonExchange *json_exchange_new(void) {
    JsonExchange *ex = (JsonExchange *)calloc(1, sizeof(*ex));
    if (!ex) {
        return NULL;
    }
    ex->buf = json_line_buf_new();
    if (!ex->buf) {
        free(ex);
        return NULL;
    }
    return ex;
}

void json_exchange_free(JsonExchange *ex) {
    if (!ex) {
        return;
    }
    json_line_buf_free(ex->buf);
    free(ex);
}

int json_exchange_waiting(const JsonExchange *ex) {
    return ex && ex->waiting ? 1 : 0;
}

int json_exchange_check_send(JsonExchange *ex, int connected, const char *line,
                             const char **err) {
    int is_reply = 0;
    int ok_value = 0;
    size_t n;
    if (err) {
        *err = NULL;
    }
    if (!ex || !line) {
        if (err) {
            *err = "没有内容";
        }
        return -1;
    }
    n = strlen(line);
    if (n == 0) {
        return 1;
    }
    if (ex->waiting) {
        if (err) {
            *err = "上一条还没有回复";
        }
        return -1;
    }
    if (n > JSON_LINE_MAX) {
        if (err) {
            *err = "这一行太长";
        }
        return -1;
    }
    if (!connected) {
        if (err) {
            *err = "没有连接";
        }
        return -1;
    }
    /* 非法 JSON 也允许发出去，让对端回复失败，发送方才能从回复里知道。 */
    if (look_line(line, &is_reply, &ok_value, NULL, 0) == 0 && is_reply) {
        if (err) {
            *err = "这行带有 ok 字段，会被当成回复";
        }
        return -1;
    }
    return 0;
}

void json_exchange_mark_waiting(JsonExchange *ex) {
    if (ex) {
        ex->waiting = 1;
    }
}

int json_exchange_peer_gone(JsonExchange *ex) {
    int was;
    if (!ex) {
        return 0;
    }
    was = ex->waiting ? 1 : 0;
    ex->waiting = 0;
    if (ex->buf) {
        ex->buf->len = 0;
        ex->buf->cur = 0;
    }
    return was;
}

int json_exchange_feed(JsonExchange *ex, const char *data, size_t n, const char **err) {
    if (err) {
        *err = NULL;
    }
    if (!ex) {
        return -1;
    }
    if (json_line_buf_append(ex->buf, data, n) != 0) {
        if (err) {
            *err = "收到超长行，连接已断开";
        }
        return -1;
    }
    return 0;
}

int json_exchange_pop(JsonExchange *ex, JsonExEvent *ev) {
    char *line = NULL;
    int is_reply = 0;
    int ok_value = 0;
    char why[80];
    if (!ex || !ev) {
        return 0;
    }
    ev->kind = JSON_EX_NONE;
    ev->text = NULL;
    if (!json_line_buf_pop(ex->buf, &line)) {
        return 0;
    }
    why[0] = '\0';
    if (look_line(line, &is_reply, &ok_value, why, sizeof why) != 0) {
        ev->kind = JSON_EX_BAD_LINE;
        free(line);
        return 1;
    }
    if (is_reply) {
        if (!ex->waiting) {
            ev->kind = JSON_EX_STRAY_REPLY;
            free(line);
            return 1;
        }
        ex->waiting = 0;
        if (ok_value) {
            ev->kind = JSON_EX_SEND_OK;
            free(line);
            return 1;
        }
        {
            char tmp[128];
            snprintf(tmp, sizeof tmp, "对方返回失败：%s", why[0] ? why : "未知原因");
            ev->kind = JSON_EX_SEND_FAIL;
            ev->text = xdup(tmp);
            free(line);
            return 1;
        }
    }
    ev->kind = JSON_EX_INCOMING;
    ev->text = line;
    return 1;
}

void json_ex_event_clear(JsonExEvent *ev) {
    if (!ev) {
        return;
    }
    free(ev->text);
    ev->text = NULL;
    ev->kind = JSON_EX_NONE;
}

int json_exchange_act(int fd, JsonExEvent *ev, char **shown) {
    int need_write = 0;
    const char *reply = NULL;
    char *msg = NULL;
    size_t n;
    if (shown) {
        *shown = NULL;
    }
    if (!ev || !shown) {
        return -1;
    }
    if (ev->kind == JSON_EX_INCOMING) {
        n = ev->text ? strlen(ev->text) : 0;
        msg = (char *)malloc(n + 32);
        if (!msg) {
            json_ex_event_clear(ev);
            return -1;
        }
        snprintf(msg, n + 32, "收到消息：%s", ev->text ? ev->text : "");
        need_write = 1;
        reply = "{\"ok\":true}\n";
    } else if (ev->kind == JSON_EX_BAD_LINE) {
        msg = xdup("收到无效内容，已回复失败");
        need_write = 1;
        reply = "{\"ok\":false,\"error\":\"invalid json\"}\n";
    } else if (ev->kind == JSON_EX_SEND_OK) {
        msg = xdup("发送成功");
    } else if (ev->kind == JSON_EX_SEND_FAIL) {
        n = ev->text ? strlen(ev->text) : 0;
        msg = (char *)malloc(n + 32);
        if (msg) {
            snprintf(msg, n + 32, "发送失败：%s", ev->text ? ev->text : "未知原因");
        }
    } else if (ev->kind == JSON_EX_STRAY_REPLY) {
        msg = xdup("收到一条没有对应发送的回复");
    }
    json_ex_event_clear(ev);
    /* 需要回复却没做出提示句，多半是内存不够。不要假装已经回复过。 */
    if (!msg && need_write) {
        return -1;
    }
    *shown = msg;
    if (need_write) {
        if (fd < 0 || !reply || json_line_write_all(fd, reply, strlen(reply)) != 0) {
            return -1;
        }
    }
    return 0;
}

int json_line_write_all(int fd, const char *data, size_t n) {
    size_t off = 0;
    if (!data && n > 0) {
        return -1;
    }
    while (off < n) {
        ssize_t w = write(fd, data + off, n - off);
        if (w < 0) {
            if (errno == EINTR) {
                continue;
            }
            return -1;
        }
        if (w == 0) {
            return -1;
        }
        off += (size_t)w;
    }
    return 0;
}

int signcast_conf_get(const char *path, const char *key, char *out, size_t out_len) {
    FILE *fp;
    char line[512];
    size_t key_len;
    /* shortcut: 只认 key=value，一行不超过 511 字节，等号两边不能有空格。配置项变多时再换解析。 */
    if (!path || !key || !out || out_len == 0) {
        return -1;
    }
    key_len = strlen(key);
    fp = fopen(path, "r");
    if (!fp) {
        return -1;
    }
    while (fgets(line, (int)sizeof line, fp)) {
        char *s = line;
        size_t n;
        while (*s == ' ' || *s == '\t') {
            s++;
        }
        if (*s == '#' || *s == '\0' || *s == '\n' || *s == '\r') {
            continue;
        }
        if (strncmp(s, key, key_len) != 0 || s[key_len] != '=') {
            continue;
        }
        s += key_len + 1;
        n = strlen(s);
        while (n > 0 && (s[n - 1] == '\n' || s[n - 1] == '\r' || s[n - 1] == ' ' || s[n - 1] == '\t')) {
            s[--n] = '\0';
        }
        if (n == 0 || n + 1 > out_len) {
            fclose(fp);
            return -1;
        }
        memcpy(out, s, n + 1);
        fclose(fp);
        return 0;
    }
    fclose(fp);
    return -1;
}
