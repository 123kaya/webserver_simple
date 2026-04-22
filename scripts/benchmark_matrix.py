#!/usr/bin/env python3
import argparse
import json
import os
import re
import socket
import signal
import subprocess
import sys
import tempfile
import time
import shutil
from pathlib import Path
from typing import Dict, List, Tuple


ROOT = Path(__file__).resolve().parents[1]
DEFAULT_BENCH_CONFIG = ROOT / "config" / "bench.json"
DEFAULT_WEBBENCH_DIR = ROOT / "TCP" / "test_pressure" / "webbench-1.5"
DEFAULT_WEBBENCH_BIN = DEFAULT_WEBBENCH_DIR / "webbench"

LISTEN_PATTERN = "HTTP server listening on"
SPEED_RE = re.compile(r"Speed=(\d+)\s+pages/min,\s+(\d+)\s+bytes/sec\.")
REQ_RE = re.compile(r"Requests:\s+(\d+)\s+susceed,\s+(\d+)\s+failed\.")
WRK_REQ_RATE_RE = re.compile(r"Requests/sec:\s+([\d.]+)")
WRK_SUMMARY_RE = re.compile(r"(\d+)\s+requests in\s+([\d.]+)s")
WRK_SOCKET_ERRORS_RE = re.compile(r"Socket errors:\s+connect\s+(\d+),\s+read\s+(\d+),\s+write\s+(\d+),\s+timeout\s+(\d+)")


def run_cmd(cmd: List[str], cwd: Path, env: Dict[str, str] = None) -> subprocess.CompletedProcess:
    return subprocess.run(cmd, cwd=str(cwd), env=env, capture_output=True, text=True, check=False)


def detect_bench_tool(explicit_webbench: str = "", explicit_wrk: str = "") -> Tuple[str, Path]:
    if explicit_webbench:
        p = Path(explicit_webbench)
        return "webbench", p
    if explicit_wrk:
        p = Path(explicit_wrk)
        return "wrk", p
    if DEFAULT_WEBBENCH_BIN.exists():
        return "webbench", DEFAULT_WEBBENCH_BIN
    wb = shutil.which("webbench")
    if wb:
        return "webbench", Path(wb)
    w = shutil.which("wrk")
    if w:
        return "wrk", Path(w)
    raise RuntimeError(
        "no benchmark tool found.\n"
        "- option A (recommended): install webbench and ensure `webbench` is in PATH\n"
        "- option B: install wrk and ensure `wrk` is in PATH\n"
        "- or specify --webbench-bin / --wrk-bin explicitly"
    )


def ensure_webbench(webbench_bin: Path) -> None:
    if webbench_bin.exists():
        try:
            inside_repo = webbench_bin.resolve().is_relative_to(ROOT.resolve())
        except AttributeError:
            inside_repo = str(webbench_bin.resolve()).startswith(str(ROOT.resolve()))
        if inside_repo:
            webbench_dir = webbench_bin.parent
            makefile = webbench_dir / "Makefile"
            if makefile.exists():
                result = run_cmd(["make"], webbench_dir)
                if result.returncode != 0:
                    raise RuntimeError(f"webbench make failed:\n{result.stdout}\n{result.stderr}")
        return
    raise RuntimeError(f"webbench not found: {webbench_bin}")


def ensure_build(build_dir: Path, build_type: str, toolchain: str = "") -> None:
    cache = build_dir / "CMakeCache.txt"
    if not cache.exists():
        configure = ["cmake", "-S", str(ROOT), "-B", str(build_dir), f"-DCMAKE_BUILD_TYPE={build_type}"]
        if toolchain:
            configure.append(f"-DCMAKE_TOOLCHAIN_FILE={toolchain}")
        result = run_cmd(configure, ROOT)
        if result.returncode != 0:
            raise RuntimeError(f"cmake configure failed for {build_type}:\n{result.stdout}\n{result.stderr}")

    build = run_cmd(["cmake", "--build", str(build_dir), "-j"], ROOT)
    if build.returncode != 0:
        raise RuntimeError(f"cmake build failed for {build_type}:\n{build.stdout}\n{build.stderr}")


def create_case_config(base_cfg: Dict, log_enabled: bool, metrics_enabled: bool, port: int) -> Path:
    cfg = dict(base_cfg)
    cfg["log"] = dict(base_cfg.get("log", {}))
    cfg["metrics"] = dict(base_cfg.get("metrics", {}))
    cfg["server"] = dict(base_cfg.get("server", {}))
    cfg["database"] = dict(base_cfg.get("database", {}))
    cfg["worker_pool"] = dict(base_cfg.get("worker_pool", {}))

    cfg["log"]["enabled"] = log_enabled
    cfg["metrics"]["enabled"] = metrics_enabled
    cfg["server"]["port"] = port
    if log_enabled:
        # "/dev/null" is fine when logging is disabled, but with enabled logging
        # the logger rotates to "<base>_timestamp", which may fail under /dev.
        file_path = str(cfg["log"].get("file_path", "")).strip()
        if not file_path or file_path == "/dev/null":
            cfg["log"]["file_path"] = "./logs/bench.log"

    fd, path = tempfile.mkstemp(prefix="ws_bench_", suffix=".json")
    os.close(fd)
    p = Path(path)
    p.write_text(json.dumps(cfg, ensure_ascii=True, indent=2), encoding="utf-8")
    return p


def start_server(binary: Path, cfg_path: Path, port: int, startup_timeout_sec: float = 10.0) -> subprocess.Popen:
    proc = subprocess.Popen(
        [str(binary), "--config", str(cfg_path), "--port", str(port)],
        cwd=str(ROOT),
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
    )

    deadline = time.time() + startup_timeout_sec
    while time.time() < deadline:
        if proc.poll() is not None:
            out, err = proc.communicate(timeout=1)
            raise RuntimeError(
                "server exited before listening.\n"
                f"binary={binary}\nconfig={cfg_path}\nport={port}\n"
                f"exit={proc.returncode}\nstdout:\n{out}\nstderr:\n{err}"
            )
        s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        s.settimeout(0.2)
        try:
            if s.connect_ex(("127.0.0.1", port)) == 0:
                s.close()
                return proc
        finally:
            s.close()
        time.sleep(0.1)

    try:
        proc.terminate()
        out, err = proc.communicate(timeout=1)
    except Exception:
        proc.kill()
        out, err = proc.communicate(timeout=1)
    raise RuntimeError(
        "server did not start normally (timeout waiting listen).\n"
        f"binary={binary}\nconfig={cfg_path}\nport={port}\n"
        f"stdout:\n{out}\nstderr:\n{err}"
    )


def stop_server(proc: subprocess.Popen) -> None:
    if proc.poll() is not None:
        return
    try:
        proc.send_signal(signal.SIGINT)
        proc.wait(timeout=3)
    except Exception:
        proc.terminate()
        try:
            proc.wait(timeout=3)
        except Exception:
            proc.kill()


def run_webbench(webbench_bin: Path, clients: int, seconds: int, url: str) -> str:
    cmd = [str(webbench_bin), "-c", str(clients), "-t", str(seconds), url]
    result = run_cmd(cmd, webbench_bin.parent)
    # Some webbench builds may return non-zero while still printing valid metrics.
    return (result.stdout or "") + ("\n" + result.stderr if result.stderr else "")


def run_wrk(wrk_bin: Path, clients: int, seconds: int, url: str) -> str:
    cmd = [str(wrk_bin), "-t", "8", "-c", str(clients), "-d", f"{seconds}s", url]
    result = run_cmd(cmd, ROOT)
    return (result.stdout or "") + ("\n" + result.stderr if result.stderr else "")


def parse_webbench(output: str) -> Tuple[int, int, int, float]:
    speed_m = SPEED_RE.search(output)
    req_m = REQ_RE.search(output)
    if not speed_m or not req_m:
        raise RuntimeError("cannot parse webbench output:\n" + output)
    pages_per_min = int(speed_m.group(1))
    succeed = int(req_m.group(1))
    failed = int(req_m.group(2))
    qps = pages_per_min / 60.0
    return pages_per_min, succeed, failed, qps


def parse_wrk(output: str) -> Tuple[int, int, int, float]:
    summary_m = WRK_SUMMARY_RE.search(output)
    rate_m = WRK_REQ_RATE_RE.search(output)
    if not summary_m:
        raise RuntimeError("cannot parse wrk output:\n" + output)
    total = int(summary_m.group(1))
    dur = float(summary_m.group(2))
    qps = (total / dur) if dur > 0 else 0.0
    if rate_m:
        qps = float(rate_m.group(1))
    failed = 0
    err_m = WRK_SOCKET_ERRORS_RE.search(output)
    if err_m:
        failed = sum(int(err_m.group(i)) for i in range(1, 5))
    succeed = max(0, total - failed)
    pages_per_min = int(qps * 60.0)
    return pages_per_min, succeed, failed, qps


def print_table(rows: List[Dict]) -> None:
    print("\n=== Benchmark Matrix ===")
    print("| tool | build | log | metrics | pages/min | qps | succeed | failed |")
    print("|---|---|---|---:|---:|---:|---:|")
    for r in rows:
        print(
            f"| {r['tool']} | {r['build']} | {str(r['log']).lower()} | {str(r['metrics']).lower()} | "
            f"{r['ppm']} | {r['qps']:.1f} | {r['succeed']} | {r['failed']} |"
        )


def pick_build_dir(candidates: List[Path]) -> Path:
    for d in candidates:
        if (d / "bin" / "webserver").exists():
            return d
    for d in candidates:
        if d.exists():
            return d
    return candidates[0]


def main() -> int:
    parser = argparse.ArgumentParser(description="公平对标脚本：构建并运行 Debug/Release 与 log/metrics 组合压测")
    parser.add_argument("--clients", type=int, default=10500, help="并发连接数")
    parser.add_argument("--seconds", type=int, default=5, help="压测时长（秒）")
    parser.add_argument("--host", default="127.0.0.1", help="压测目标主机")
    parser.add_argument("--path", default="/simple_index.html", help="压测路径")
    parser.add_argument("--start-port", type=int, default=18080, help="起始端口（每组+1）")
    parser.add_argument("--toolchain", default="", help="vcpkg toolchain 文件路径（可选）")
    parser.add_argument("--skip-build", action="store_true", help="跳过 CMake 构建")
    parser.add_argument("--startup-timeout", type=float, default=10.0, help="服务启动等待秒数")
    parser.add_argument("--webbench-bin", default="", help="webbench 可执行文件路径（可选）")
    parser.add_argument("--wrk-bin", default="", help="wrk 可执行文件路径（可选）")
    parser.add_argument(
        "--modes",
        default="debug,release",
        help="构建模式组合，逗号分隔：debug,release",
    )
    parser.add_argument(
        "--cases",
        default="log0_metrics0",
        help="用例组合，逗号分隔：log0_metrics0,log0_metrics1,log1_metrics0,log1_metrics1（默认只跑 log0_metrics0）",
    )
    args = parser.parse_args()

    modes = [m.strip().lower() for m in args.modes.split(",") if m.strip()]
    valid = {"debug", "release"}
    if any(m not in valid for m in modes):
        raise ValueError("modes 仅支持 debug,release")
    case_map = {
        "log0_metrics0": (False, False),
        "log0_metrics1": (False, True),
        "log1_metrics0": (True, False),
        "log1_metrics1": (True, True),
    }
    selected_case_names = [c.strip().lower() for c in args.cases.split(",") if c.strip()]
    if any(c not in case_map for c in selected_case_names):
        raise ValueError("cases 仅支持 log0_metrics0,log0_metrics1,log1_metrics0,log1_metrics1")

    with DEFAULT_BENCH_CONFIG.open("r", encoding="utf-8") as f:
        base_cfg = json.load(f)

    build_map = {
        "debug": pick_build_dir([ROOT / "build_threadpool", ROOT / "build"]),
        "release": pick_build_dir([ROOT / "build_release_perf", ROOT / "build_release", ROOT / "build"]),
    }

    tool_name, tool_bin = detect_bench_tool(args.webbench_bin, args.wrk_bin)
    if tool_name == "webbench":
        ensure_webbench(tool_bin)
    if not args.skip_build:
        for mode in modes:
            ensure_build(build_map[mode], "Debug" if mode == "debug" else "Release", args.toolchain)

    rows = []
    port = args.start_port
    cases = [case_map[name] for name in selected_case_names]

    for mode in modes:
        binary = build_map[mode] / "bin" / "webserver"
        if not binary.exists():
            raise RuntimeError(f"binary not found: {binary}")

        for log_enabled, metrics_enabled in cases:
            cfg_path = create_case_config(base_cfg, log_enabled, metrics_enabled, port)
            proc = None
            try:
                proc = start_server(binary, cfg_path, port, args.startup_timeout)
                url = f"http://{args.host}:{port}{args.path}"
                if tool_name == "webbench":
                    output = run_webbench(tool_bin, args.clients, args.seconds, url)
                    ppm, succeed, failed, qps = parse_webbench(output)
                else:
                    output = run_wrk(tool_bin, args.clients, args.seconds, url)
                    ppm, succeed, failed, qps = parse_wrk(output)
                rows.append(
                    {
                        "tool": tool_name,
                        "build": mode,
                        "log": log_enabled,
                        "metrics": metrics_enabled,
                        "ppm": ppm,
                        "qps": qps,
                        "succeed": succeed,
                        "failed": failed,
                    }
                )
            finally:
                if proc:
                    stop_server(proc)
                try:
                    cfg_path.unlink(missing_ok=True)
                except Exception:
                    pass
            port += 1

    print_table(rows)
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except Exception as ex:
        print(f"[benchmark_matrix] ERROR: {ex}", file=sys.stderr)
        raise SystemExit(1)
