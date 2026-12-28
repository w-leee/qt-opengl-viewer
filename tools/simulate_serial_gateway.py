#!/usr/bin/env python3
"""在 Linux/WSL 用伪终端模拟 ESP32，并启动现有网关的本地可执行文件。"""
import argparse
import math
import os
from pathlib import Path
import pty
import re
import signal
import socket
import subprocess
import tempfile
import time


def main():
    parser = argparse.ArgumentParser(description="用模拟串口验证网关；不修改网关配置")
    parser.add_argument("--gateway", default=str(Path.home() / "workspace/Edge-Gateway-System/edge_gateway/build/gateway"), help="已编译的 Linux 网关可执行文件")
    parser.add_argument("--config", default=str(Path.home() / "workspace/Edge-Gateway-System/edge_gateway/config.yaml"), help="网关原始 config.yaml")
    args = parser.parse_args()
    executable = Path(args.gateway).expanduser().resolve()
    config_path = Path(args.config).expanduser().resolve()
    if not executable.is_file() or not os.access(executable, os.X_OK):
        parser.error(f"找不到可执行网关: {executable}；请先在 edge_gateway 目录执行 cmake -S . -B build && cmake --build build")
    if not config_path.is_file():
        parser.error(f"找不到配置: {config_path}")
    # 网关固定监听 8080；先排除已有进程，以免误以为连接的是本次模拟。
    with socket.socket() as probe:
        probe.settimeout(0.5)
        if probe.connect_ex(("127.0.0.1", 8080)) == 0:
            parser.error("本机 8080 已有服务，请先确认并停止占用该端口的服务")
    master, slave = pty.openpty()
    serial_path = os.ttyname(slave)
    config = config_path.read_text(encoding="utf-8")
    config, serial_count = re.subn(r'(?m)^(\s*serial_port\s*:)\s*[^\n]*$', lambda m: m.group(1) + ' "' + serial_path + '"', config)
    # 仅临时配置：未启动 MQTT 时快速失败，HTTP/串口联调仍可继续。
    config, broker_count = re.subn(r'(?m)^(\s*broker_ip\s*:)\s*[^\n]*$', r'\1 "127.0.0.1"', config)
    if serial_count != 1 or broker_count != 1:
        os.close(master); os.close(slave)
        parser.error("配置格式与预期不同，未启动网关，也未修改原文件")
    with tempfile.TemporaryDirectory(prefix="wind-gateway-") as tmp:
        Path(tmp, "config.yaml").write_text(config, encoding="utf-8")
        child = subprocess.Popen([str(executable)], cwd=tmp)
        print(f"模拟串口 {serial_path}，数据为模拟值。网关 PID={child.pid}；Ctrl+C 结束。", flush=True)
        try:
            tick = 0
            while child.poll() is None:
                temp = 23.0 + 2.0 * math.sin(tick / 8.0)
                humidity = 55.0 + 5.0 * math.sin(tick / 11.0)
                os.write(master, f"temp: {temp:.1f}, hum: {humidity:.1f}\n".encode("ascii"))
                tick += 1
                time.sleep(1)
            print(f"网关已退出，退出码 {child.returncode}", flush=True)
        except KeyboardInterrupt:
            print("\n正在停止模拟...", flush=True)
        finally:
            if child.poll() is None:
                child.send_signal(signal.SIGTERM)
                try:
                    child.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    child.kill()
                    child.wait()
            os.close(master)
            os.close(slave)
    return 0 if child.returncode == 0 else 1


if __name__ == "__main__":
    raise SystemExit(main())
