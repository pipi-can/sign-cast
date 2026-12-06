#!/usr/bin/env python3
# 协作块 3：拉起真实的服务端和设备后台，检查两边都能发一行 JSON，并且知道失败。
# 这不是设备模拟器。模拟器以后另做。

import socket
import subprocess
import sys
import tempfile
import threading
import time
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
SERVER = ROOT / "src" / "server" / "build" / "signcast-server"
AGENT = ROOT / "src" / "device" / "agent" / "build" / "signcast-agent"


def fail(message, server_lines, agent_lines, server_lock, agent_lock):
    """
    作用: 打印失败原因和两边已经输出的句子，然后退出。
    参数 message: 哪一步不对，由测试步骤传入
    参数 server_lines: 服务端标准输出，由读线程追加
    参数 agent_lines: 设备后台标准输出，由读线程追加
    参数 server_lock: 保护 server_lines 的锁
    参数 agent_lock: 保护 agent_lines 的锁
    """
    print("失败：" + message)
    with server_lock:
        print("--- 服务端 ---")
        print("".join(server_lines))
    with agent_lock:
        print("--- 设备后台 ---")
        print("".join(agent_lines))
    sys.exit(1)


def read_output(proc, lines, lock):
    """
    作用: 把子进程的标准输出逐行收进列表，避免管道写满后把程序堵住。
    参数 proc: 已经启动的服务端或设备后台
    参数 lines: 收到的文本行。调用方事先建好空列表
    参数 lock: 和主线程共用的锁
    """
    while True:
        raw = proc.stdout.readline()
        if not raw:
            break
        with lock:
            lines.append(raw.decode("utf-8", "replace"))


def wait_new(lines, lock, start, needle, timeout):
    """
    作用: 只在 start 之后新出现的输出里找一句话。
    参数 lines: 输出列表
    参数 lock: 保护这个列表的锁
    参数 start: 从哪一条之后开始看。调用前先记下 len(lines)
    参数 needle: 要出现的文字
    参数 timeout: 最多等多少秒
    返回: 找到返回 True，超时返回 False
    """
    end = time.time() + timeout
    while time.time() < end:
        with lock:
            text = "".join(lines[start:])
        if needle in text:
            return True
        time.sleep(0.05)
    return False


def mark(lines, lock):
    """
    作用: 记下当前已经有多少行输出，后面的等待从这里往后看。
    参数 lines: 输出列表
    参数 lock: 保护这个列表的锁
    返回: 当前行数
    """
    with lock:
        return len(lines)


def stop(proc):
    """
    作用: 结束子进程。先礼貌停止，停不掉再杀掉。
    参数 proc: 子进程。可以是 None
    """
    if proc is None or proc.poll() is not None:
        return
    proc.terminate()
    try:
        proc.wait(timeout=2)
    except subprocess.TimeoutExpired:
        proc.kill()
        proc.wait(timeout=2)


def free_port():
    """
    作用: 找一个本机现在没用的 TCP 端口，写进临时配置。
    返回: 端口号
    """
    sock = socket.socket()
    sock.bind(("127.0.0.1", 0))
    port = sock.getsockname()[1]
    sock.close()
    return port


def main():
    """
    作用: 按协作块 3 的完成标准跑一遍收发。
    返回: 进程退出码。0 是通过
    """
    if not SERVER.is_file() or not AGENT.is_file():
        print("先在 Linux 上执行 make -C src/server 和 make -C src/device/agent，程序在各自的 build 目录里")
        return 1

    port = free_port()
    tmp = tempfile.TemporaryDirectory()
    server_conf = Path(tmp.name) / "server.conf"
    agent_conf = Path(tmp.name) / "agent.conf"
    server_conf.write_text("port=%d\n" % port, encoding="utf-8")
    agent_conf.write_text("host=127.0.0.1\nport=%d\n" % port, encoding="utf-8")

    server_lines = []
    agent_lines = []
    server_lock = threading.Lock()
    agent_lock = threading.Lock()
    server = None
    agent = None
    try:
        server = subprocess.Popen(
            [str(SERVER), str(server_conf)],
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
        )
        threading.Thread(target=read_output, args=(server, server_lines, server_lock), daemon=True).start()
        if not wait_new(server_lines, server_lock, 0, "正在等待设备连接", 5):
            fail("服务端没有开始等待", server_lines, agent_lines, server_lock, agent_lock)

        before = mark(server_lines, server_lock)
        server.stdin.write(b'{"alone":1}\n')
        server.stdin.flush()
        if not wait_new(server_lines, server_lock, before, "发送失败：没有连接", 5):
            fail("设备还没连上时，服务端应知道发送失败", server_lines, agent_lines, server_lock, agent_lock)

        agent = subprocess.Popen(
            [str(AGENT), str(agent_conf)],
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
        )
        threading.Thread(target=read_output, args=(agent, agent_lines, agent_lock), daemon=True).start()
        if not wait_new(agent_lines, agent_lock, 0, "已连上服务端", 5):
            fail("设备后台没有连上", server_lines, agent_lines, server_lock, agent_lock)
        if not wait_new(server_lines, server_lock, 0, "设备已连接", 5):
            fail("服务端没有看到设备", server_lines, agent_lines, server_lock, agent_lock)

        server_at = mark(server_lines, server_lock)
        agent_at = mark(agent_lines, agent_lock)
        agent.stdin.write(b'{"from":"device"}\n')
        agent.stdin.flush()
        if not wait_new(agent_lines, agent_lock, agent_at, "发送成功", 5):
            fail("设备发一行后应收到成功回复", server_lines, agent_lines, server_lock, agent_lock)
        if not wait_new(server_lines, server_lock, server_at, '收到消息：{"from":"device"}', 5):
            fail("服务端应收到设备发来的 JSON", server_lines, agent_lines, server_lock, agent_lock)

        server_at = mark(server_lines, server_lock)
        agent_at = mark(agent_lines, agent_lock)
        server.stdin.write(b'{"from":"server"}\n')
        server.stdin.flush()
        if not wait_new(server_lines, server_lock, server_at, "发送成功", 5):
            fail("服务端发一行后应收到成功回复", server_lines, agent_lines, server_lock, agent_lock)
        if not wait_new(agent_lines, agent_lock, agent_at, '收到消息：{"from":"server"}', 5):
            fail("设备应收到服务端发来的 JSON", server_lines, agent_lines, server_lock, agent_lock)

        agent_at = mark(agent_lines, agent_lock)
        agent.stdin.write(b"not-json\n")
        agent.stdin.flush()
        if not wait_new(agent_lines, agent_lock, agent_at, "发送失败", 5):
            fail("非法 JSON 时设备应知道发送失败", server_lines, agent_lines, server_lock, agent_lock)

        stop(agent)
        agent = None
        if not wait_new(server_lines, server_lock, server_at, "设备已断开", 5):
            fail("设备退出后服务端应看到断开", server_lines, agent_lines, server_lock, agent_lock)
        server_at = mark(server_lines, server_lock)
        server.stdin.write(b'{"again":1}\n')
        server.stdin.flush()
        if not wait_new(server_lines, server_lock, server_at, "发送失败：没有连接", 5):
            fail("设备断开后，服务端再发应知道失败", server_lines, agent_lines, server_lock, agent_lock)
    finally:
        stop(agent)
        stop(server)
        tmp.cleanup()

    print("json_line_exchange_test 通过")
    return 0


if __name__ == "__main__":
    sys.exit(main())
