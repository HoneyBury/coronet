#!/usr/bin/env python3
"""
Open-and-hold connection storm benchmark.

Reports:
- successful connections
- failures
- connect rate (conn/s)
- hold duration stability
"""

from __future__ import annotations

import argparse
import socket
import time


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("--host", default="127.0.0.1")
    ap.add_argument("--port", type=int, required=True)
    ap.add_argument("--target-connections", type=int, default=20000)
    ap.add_argument("--connect-timeout", type=float, default=1.0)
    ap.add_argument("--hold-seconds", type=float, default=5.0)
    args = ap.parse_args()

    socks = []
    ok = 0
    fail = 0
    t0 = time.perf_counter()
    for _ in range(args.target_connections):
        s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        s.settimeout(args.connect_timeout)
        try:
            s.connect((args.host, args.port))
            socks.append(s)
            ok += 1
        except Exception:
            fail += 1
            s.close()
    elapsed = time.perf_counter() - t0

    print(f"target={args.target_connections}")
    print(f"connected={ok}")
    print(f"failed={fail}")
    print(f"connect_elapsed_s={elapsed:.3f}")
    print(f"connect_rate={ok/elapsed:.2f}")

    time.sleep(args.hold_seconds)

    for s in socks:
        try:
            s.close()
        except OSError:
            pass


if __name__ == "__main__":
    main()
