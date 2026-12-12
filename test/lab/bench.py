#!/usr/bin/env python3
"""Deterministic, process-local qualification of the pinned RC4 core."""
import argparse
import collections
import ctypes as C
import hashlib
import heapq
import json
import math
import os
from pathlib import Path
import random
import resource
import shutil
import struct
import subprocess
import tempfile
import time

ROOT = Path(__file__).resolve().parents[2]
PIN = {
    "neith.cpp": "5bd66ec50fffc6edf72f72e3a9dc8fa2c9fa0ddc",
    "neith.h": "c21fc7bf4d3bf60f9eb64a74d1fb57d240c6efdb",
    "radio.h": "d9a1116035f40e4df6fc6007081b7438aea0c197",
}

def git_blob(data):
    return hashlib.sha1(("blob %d\0" % len(data)).encode() + data).hexdigest()

# Verify exact source blobs before building; the manifest identifies what ran.
def freeze(build):
    for name, expected in PIN.items():
        data = (ROOT / "src" / name).read_bytes()
        if git_blob(data) != expected:
            raise RuntimeError("RC4 freeze violation: " + name)
        (build / name).write_bytes(data)
    artifact = build / "rc4.so"
    compiler = os.environ.get("CXX", "g++")
    flags = ["-std=c++11", "-O2", "-fPIC", "-Wall", "-Wextra"]
    core_flags = [*flags, "-ffreestanding", "-DNEITH_SOURCES=2048", "-DNEITH_INBOX=16", "-DNEITH_RX_BUDGET=4096", "-DNEITH_NEIGHBORS=128"]
    subprocess.run([compiler, *core_flags, "-I", str(build), "-c", str(build / "neith.cpp"),
                    "-o", str(build / "core.o")], check=True)
    subprocess.run([compiler, *flags, "-I", str(build), "-c",
                    str(Path(__file__).with_name("adapter.cpp")), "-o", str(build / "adapter.o")], check=True)
    subprocess.run([compiler, "-shared", "-Wl,-Bsymbolic", str(build / "core.o"),
                    str(build / "adapter.o"), "-lcrypto", "-o", str(artifact)], check=True)
    return artifact, {"core_blobs": PIN, "binary_sha256": hashlib.sha256(artifact.read_bytes()).hexdigest(),
                      "compiler": subprocess.check_output([compiler, "--version"], text=True).splitlines()[0],
                      "flags": flags, "core_flags": core_flags, "link_flags": ["-shared","-Wl,-Bsymbolic","-lcrypto"], "host": os.uname().sysname + " " + os.uname().machine}

# C ABI boundary: the host structure must match NeithPacket, including padding.
class Packet(C.Structure):
    _fields_ = [("source", C.c_uint64), ("destination", C.c_uint64),
                ("length", C.c_uint8), ("payload", C.c_uint8 * 224)]

# Each copied shared library owns independent static node state.
class Stats(C.Structure):
    _fields_ = [(name,C.c_uint32) for name in
                ("origin_limited","forward_limited","auth_rejected","storage_faults","source_full")]

class Node:
    def __init__(self, path, address):
        self.lib = C.CDLL(str(path), mode=C.RTLD_LOCAL)
        signatures = {
            "init": ([C.c_uint64], C.c_int),
            "fault": ([C.c_int,C.c_int,C.c_int], None),
            "stats": ([C.POINTER(Stats)], None),
            "update": ([C.c_uint32], None),
            "restart": ([C.c_uint64, C.c_uint32], C.c_int),
            "send": ([C.c_uint64, C.c_void_p, C.c_size_t], C.c_int),
            "receive": ([C.POINTER(Packet)], C.c_int),
            "pending": ([], C.c_size_t),
            "take": ([C.c_void_p, C.c_size_t], C.c_size_t),
            "feed": ([C.c_void_p, C.c_size_t, C.c_size_t], C.c_int),
        }
        for name, (args, ret) in signatures.items():
            f = getattr(self.lib, "lab_" + name)
            f.argtypes, f.restype = args, ret
            setattr(self, name, f)
        if not self.init(address):
            raise RuntimeError("node init failed")
        self.address = address

def topology(n, kind, seed):
    links = [set() for _ in range(n)]
    def edge(a, b):
        if a != b:
            links[a].add(b)
            links[b].add(a)
    if kind == "star":
        for i in range(1, n):
            edge(0, i)
    elif kind == "grid":
        width = math.ceil(math.sqrt(n))
        for i in range(n):
            if i % width and i > 0:
                edge(i-1, i)
            if i >= width:
                edge(i-width, i)
    else:
        for i in range(1, n):
            edge(i-1, i)
        if kind in ("ring", "random"):
            edge(0, n-1)
        if kind == "random":
            rng = random.Random(seed)
            for i in range(n):
                edge(i, rng.randrange(n))
    return [sorted(x) for x in links]

def frames(raw):
    if not raw:
        return []
    if raw[0] != 126 or raw[-1] != 126:
        raise RuntimeError("adapter produced incomplete frame")
    return [b"\x7e" + part + b"\x7e" for part in raw.split(b"\x7e") if part]

def percentile(hist, p):
    total = sum(hist.values())
    if not total:
        return None
    rank = max(1, math.ceil(total * p))
    for value, count in sorted(hist.items()):
        rank -= count
        if rank <= 0:
            return value

# Discrete-time model: workload, link queues and application oracle.
def run(a, artifact, build):
    if a.nodes < 2 or a.nodes > 1000 or a.ticks < 3 or a.tick_ms < 1:
        raise ValueError("invalid nodes/ticks/tick-ms")
    if not 0 <= a.loss <= 1 or a.delay_ms < 0 or a.rate < 0 or a.queue < 512:
        raise ValueError("invalid link or load parameters")
    if not 8 <= a.payload <= 217 or a.max_messages < 1 or a.drain_ticks < 0:
        raise ValueError("invalid payload/message/drain limit")
    if a.ticks * a.tick_ms + a.drain_ticks * a.tick_ms >= 2**32:
        raise ValueError("virtual clock wrap not covered by this lab")
    n = a.nodes
    nodes = []
    for i in range(n):
        path = build / ("node-%04d.so" % i)
        shutil.copyfile(artifact, path)
        nodes.append(Node(path, i+1))
    links = topology(n, a.topology, a.seed)
    traffic_rng, link_rng = random.Random(a.seed), random.Random(a.seed ^ 0x4e454954)
    stats = collections.Counter()
    phase_stats = collections.defaultdict(collections.Counter)
    history = collections.Counter()
    pending, reserved = [], [0] * n
    records = {}
    serial = 0
    buf = C.create_string_buffer(65536)
    packet = Packet()
    delay = max(1, math.ceil(a.delay_ms / a.tick_ms))
    start_cpu, start_wall = time.process_time(), time.monotonic()
    stop_offers = False

    def phase(t):
        if a.scenario != "partition":
            return "normal"
        return "before" if t < a.ticks//3 else "partition" if t < 2*a.ticks//3 else "recovery"

    def connected(i, j, t):
        return phase(t) != "partition" or (i < n//2) == (j < n//2)

    def collect(i, t):
        nonlocal serial
        k = nodes[i].take(buf, len(buf))
        if k > len(buf):
            raise RuntimeError("adapter TX capacity exceeded")
        stats["tx_bytes"] += k
        for frame in frames(buf.raw[:k]):
            stats["tx_frames"] += 1
            for j in links[i]:
                if not connected(i, j, t):
                    stats["partition_filtered_frames"] += 1
                    continue
                if link_rng.random() < a.loss:
                    stats["link_loss_frames"] += 1
                    continue
                occupancy = nodes[j].pending() + reserved[j]
                if occupancy + len(frame) > a.queue:
                    stats["queue_dropped_frames"] += 1
                    stats["queue_dropped_bytes"] += len(frame)
                    continue
                serial += 1
                reserved[j] += len(frame)
                stats["peak_queue_bytes"] = max(stats["peak_queue_bytes"], occupancy+len(frame))
                heapq.heappush(pending, (t+delay, serial, i, j, frame))

    def receive(i, t):
        while nodes[i].receive(C.byref(packet)):
            payload = bytes(packet.payload[:packet.length])
            if len(payload) != a.payload:
                stats["invalid"] += 1
                continue
            ident = struct.unpack(">Q", payload[:8])[0]
            r = records.get(ident)
            if r is None or packet.source != r[0]+1 or packet.destination != r[1]+1 or i != r[1] or payload != r[4]:
                stats["invalid"] += 1
                continue
            if r[5]:
                stats["duplicate"] += 1
                continue
            r[5] = True
            stats["delivered"] += 1
            stats["delivered_payload_bytes"] += len(payload)
            phase_stats[r[3]]["delivered"] += 1
            if r[3] == "partition" and phase(t) == "partition" and not connected(r[0], i, t):
                stats["partition_violations"] += 1
            history[(t-r[2])*a.tick_ms] += 1

    for t in range(a.ticks + a.drain_ticks):
        if a.pace:
            remaining = start_wall + t*a.tick_ms/1000 - time.monotonic()
            if remaining > 0:
                time.sleep(remaining)
        while pending and pending[0][0] <= t:
            _, _, i, j, frame = heapq.heappop(pending)
            reserved[j] -= len(frame)
            if not connected(i, j, t):
                stats["partition_inflight_drops"] += 1
            elif not nodes[j].feed(frame, len(frame), a.queue):
                raise RuntimeError("RX reservation invariant broken")
        if a.scenario in ("churn", "retained-churn") and t < a.ticks and t and t % max(1, a.ticks//10) == 0:
            i = traffic_rng.randrange(n)
            if a.scenario == "retained-churn":
                if not nodes[i].restart(i+1, t*a.tick_ms):
                    raise RuntimeError("retained restart rejected")
            else:
                if not nodes[i].init(i+1):
                    raise RuntimeError("managed cold restart rejected")
            stats["restarts"] += 1
        # Rotate scheduling order, but all frames have at least one tick of delay.
        for offset in range(n):
            i = (offset+t) % n
            nodes[i].update(t*a.tick_ms)
            collect(i, t)
            receive(i, t)
        if t < a.ticks and not stop_offers:
            expected = a.rate * a.tick_ms / 1000
            for i in range(n):
                offers = int(expected) + (traffic_rng.random() < expected % 1)
                for _ in range(offers):
                    if len(records) >= a.max_messages:
                        stats["record_limit_reached"] = 1
                        stop_offers = True
                        break
                    j = (i+1+traffic_rng.randrange(n-1)) % n
                    ident = len(records)+1
                    payload = struct.pack(">Q", ident) + bytes([ident & 255])*(a.payload-8)
                    records[ident] = [i, j, t, phase(t), payload, False]
                    stats["offered"] += 1
                    phase_stats[phase(t)]["offered"] += 1
                    if nodes[i].send(j+1, payload, len(payload)):
                        stats["accepted"] += 1
                    collect(i, t)
                if stop_offers:
                    break
    if a.pace:
        remaining = start_wall + (a.ticks+a.drain_ticks)*a.tick_ms/1000 - time.monotonic()
        if remaining > 0:
            time.sleep(remaining)
    wall = time.monotonic()-start_wall
    cpu = time.process_time()-start_cpu
    for key in ("offered","accepted","delivered","invalid","duplicate","partition_violations",
                "tx_frames","tx_bytes","queue_dropped_frames","link_loss_frames","record_limit_reached",
                "peak_queue_bytes","delivered_payload_bytes"):
        stats[key] += 0
    # Counter snapshots cover the interval since the last cold boot per node.
    # Workload counters above cover the complete run.
    for node in nodes:
        counters = Stats()
        node.stats(C.byref(counters))
        for name,_ in Stats._fields_:
            stats["node_" + name] += getattr(counters,name)
    stats["not_delivered"] = stats["offered"]-stats["delivered"]
    stats["pending_frames_at_end"] = len(pending)
    stats["rx_bytes_at_end"] = sum(node.pending() for node in nodes)
    duration = a.ticks*a.tick_ms/1000
    return {"config": vars(a), "counts": dict(stats), "phases": {k:dict(v) for k,v in phase_stats.items()},
            "latency_ms": {"p50": percentile(history,.5), "p95": percentile(history,.95),
                           "p99": percentile(history,.99), "max": max(history, default=None)},
            "latency_histogram_ms": dict(history),
            "virtual_offer_seconds": duration, "virtual_total_seconds": (a.ticks+a.drain_ticks)*a.tick_ms/1000,
            "offered_msg_per_virtual_s": stats["offered"]/duration,
            "delivered_msg_per_virtual_offer_s": stats["delivered"]/duration,
            "delivered_payload_bytes_per_virtual_offer_s": stats["delivered_payload_bytes"]/duration,
            "simulation_wall_seconds": wall, "simulation_cpu_seconds": cpu,
            "delivered_msg_per_wall_s": stats["delivered"]/max(wall,1e-9),
            "host_peak_rss_kib": resource.getrusage(resource.RUSAGE_SELF).ru_maxrss,
            "delivery_ratio": stats["delivered"]/stats["offered"] if stats["offered"] else None,
            "integrity_ok": not any(stats[x] for x in ("invalid","duplicate","partition_violations","record_limit_reached"))}

def parser():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--nodes", type=int, default=10)
    p.add_argument("--topology", choices=["line","ring","grid","random","star"], default="grid")
    p.add_argument("--scenario", choices=["normal","partition","churn","retained-churn"], default="normal")
    p.add_argument("--ticks", type=int, default=100)
    p.add_argument("--tick-ms", type=int, default=100)
    p.add_argument("--drain-ticks", type=int, default=100)
    p.add_argument("--rate", type=float, default=1)
    p.add_argument("--loss", type=float, default=0)
    p.add_argument("--delay-ms", type=int, default=0)
    p.add_argument("--queue", type=int, default=4096)
    p.add_argument("--payload", type=int, default=16)
    p.add_argument("--max-messages", type=int, default=500000)
    p.add_argument("--seed", type=int, default=1979)
    p.add_argument("--pace", action="store_true", help="pace simulated ticks against monotonic wall clock")
    return p

def main():
    a = parser().parse_args()
    with tempfile.TemporaryDirectory(prefix="neith-null-") as tmp:
        build = Path(tmp)
        artifact, manifest = freeze(build)
        result = run(a, artifact, build)
        result["manifest"] = manifest
        print(json.dumps(result, sort_keys=True))
        return 0 if result["integrity_ok"] else 3

if __name__ == "__main__":
    raise SystemExit(main())
