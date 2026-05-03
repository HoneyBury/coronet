#!/usr/bin/env python3
"""
Simple echo benchmark client for coronet examples.

Features:
- Multiple worker threads
- Fixed number of persistent TCP connections per thread
- Request/response loop over each connection
- End-to-end latency sampling (microseconds)
- Aggregated QPS + latency quantiles (p50/p90/p99/p99.9)
"""

from __future__ import annotations

import argparse
import socket
import statistics
import threading
import time
from dataclasses import dataclass, field
from typing import List


@dataclass
class WorkerStats:
    requests: int = 0
    failures: int = 0
    lat_us: List[float] = field(default_factory=list)


def percentile(values: List[float], p: float) -> float:
    if not values:
        return 0.0
    if len(values) == 1:
        return values[0]
    k = (len(values) - 1) * p
    f = int(k)
    c = min(f + 1, len(values) - 1)
    if f == c:
        return values[f]
    d0 = values[f] * (c - k)
    d1 = values[c] * (k - f)
    return d0 + d1


def recv_exact(sock: socket.socket, n: int) -> bytes:
    chunks = []
    left = n
    while left > 0:
        chunk = sock.recv(left)
        if not chunk:
            raise ConnectionError("peer closed")
        chunks.append(chunk)
        left -= len(chunk)
    return b"".join(chunks)


def worker(host: str, port: int, payload: bytes, conns: int, duration_s: float,
           sample_every: int, out: WorkerStats) -> None:
    sockets: List[socket.socket] = []
    try:
        for _ in range(conns):
            s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
            s.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
            s.connect((host, port))
            sockets.append(s)

        start = time.perf_counter()
        deadline = start + duration_s
        i = 0
        while time.perf_counter() < deadline:
            s = sockets[i % len(sockets)]
            t0 = time.perf_counter_ns()
            try:
                s.sendall(payload)
                back = recv_exact(s, len(payload))
                if back != payload:
                    out.failures += 1
                else:
                    out.requests += 1
                    if out.requests % sample_every == 0:
                        out.lat_us.append((time.perf_counter_ns() - t0) / 1000.0)
            except Exception:
                out.failures += 1
            i += 1
    finally:
        for s in sockets:
            try:
                s.close()
            except OSError:
                pass


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("--host", default="127.0.0.1")
    ap.add_argument("--port", type=int, required=True)
    ap.add_argument("--threads", type=int, default=8)
    ap.add_argument("--connections-per-thread", type=int, default=16)
    ap.add_argument("--payload-bytes", type=int, default=128)
    ap.add_argument("--duration", type=float, default=15.0)
    ap.add_argument("--sample-every", type=int, default=10)
    args = ap.parse_args()

    payload = b"X" * args.payload_bytes
    stats = [WorkerStats() for _ in range(args.threads)]
    ts = [
        threading.Thread(
            target=worker,
            args=(
                args.host,
                args.port,
                payload,
                args.connections_per_thread,
                args.duration,
                args.sample_every,
                stats[i],
            ),
            daemon=True,
        )
        for i in range(args.threads)
    ]

    t0 = time.perf_counter()
    for t in ts:
        t.start()
    for t in ts:
        t.join()
    elapsed = time.perf_counter() - t0

    req = sum(s.requests for s in stats)
    fail = sum(s.failures for s in stats)
    lats = []
    for s in stats:
        lats.extend(s.lat_us)
    lats.sort()

    qps = req / elapsed if elapsed > 0 else 0.0
    p50 = percentile(lats, 0.50)
    p90 = percentile(lats, 0.90)
    p99 = percentile(lats, 0.99)
    p999 = percentile(lats, 0.999)
    mean = statistics.fmean(lats) if lats else 0.0

    print(f"elapsed_s={elapsed:.3f}")
    print(f"requests={req}")
    print(f"failures={fail}")
    print(f"qps={qps:.2f}")
    print(f"lat_mean_us={mean:.2f}")
    print(f"lat_p50_us={p50:.2f}")
    print(f"lat_p90_us={p90:.2f}")
    print(f"lat_p99_us={p99:.2f}")
    print(f"lat_p999_us={p999:.2f}")
    print(f"samples={len(lats)}")


if __name__ == "__main__":
    main()
