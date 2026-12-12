#!/usr/bin/env python3
"""Independent, low-load NULL controls for reachability and broadcast delivery."""
import collections
import ctypes as C
import json
from pathlib import Path
import shutil
import tempfile
from bench import freeze, Node, Packet, topology, frames

BROADCAST = 2**64-1

# Independent graph reachability reference, not a NEITH routing table.
def distances(links, source):
    d = {source: 0}
    q = collections.deque([source])
    while q:
        i = q.popleft()
        for j in links[i]:
            if j not in d:
                d[j] = d[i]+1
                q.append(j)
    return d

# Low-load controls isolate reachability from queue pressure.
def case(artifact, build, name, n, kind, dst, cut=False):
    links = topology(n, kind, 1979)
    if cut:
        links = [[j for j in row if (i<n//2)==(j<n//2)] for i,row in enumerate(links)]
    nodes = []
    for i in range(n):
        path = build / ("%s-%04d.so" % (name,i))
        shutil.copyfile(artifact,path)
        nodes.append(Node(path,i+1))
    txbuf = C.create_string_buffer(65536)
    pkt = Packet()
    payload = b"NULL-control"
    got = collections.Counter()
    invalid = 0
    txframes = 0
    def advance(t):
        nonlocal invalid, txframes
        next_rx = [[] for _ in nodes]
        for i,node in enumerate(nodes):
            node.update(t*100)
            k=node.take(txbuf,len(txbuf))
            if k>len(txbuf):
                raise RuntimeError("TX capacity exceeded")
            for frame in frames(txbuf.raw[:k]):
                txframes += 1
                for j in links[i]:
                    next_rx[j].append(frame)
            while node.receive(C.byref(pkt)):
                if pkt.source!=1 or pkt.destination!=dst or bytes(pkt.payload[:pkt.length])!=payload:
                    invalid+=1
                else:
                    got[i]+=1
        for i,queue in enumerate(next_rx):
            for frame in queue:
                if not nodes[i].feed(frame,len(frame),65536):
                    raise RuntimeError("unexpected control RX overflow")
    for t in range(3):
        advance(t)
    if not nodes[0].send(dst,payload,len(payload)):
        raise RuntimeError("local send rejected")
    for t in range(3,40):
        advance(t)
    d=distances(links,0)
    expected={i for i in d if i!=0 and d[i]<=16 and (dst==BROADCAST or dst==i+1)}
    unexpected=sorted(set(got)-expected)
    missing=sorted(expected-set(got))
    duplicate=sum(max(0,x-1) for x in got.values())
    ok=not (missing or unexpected or duplicate or invalid)
    return {"case":name,"nodes":n,"expected":len(expected),"delivered":len(got),
            "missing":missing,"unexpected":unexpected,"duplicate":duplicate,"invalid":invalid,
            "tx_frames":txframes,"pass":ok}

def main():
    cases=[("direct",2,"line",2,False),
           ("sixteen-hops",17,"line",17,False),
           ("beyond-hop-limit",18,"line",18,False),
           ("broadcast-line",10,"line",BROADCAST,False),
           ("broadcast-grid",50,"grid",BROADCAST,False),
           ("broadcast-ring",100,"ring",BROADCAST,False),
           ("broadcast-partition",20,"grid",BROADCAST,True),
           ("unicast-partition",20,"grid",20,True),
           ("unicast-connected-control",20,"grid",20,False)]
    with tempfile.TemporaryDirectory(prefix="neith-controls-") as tmp:
        build=Path(tmp)
        artifact,manifest=freeze(build)
        results=[]
        for args in cases:
            row=case(artifact,build,*args)
            results.append(row)
        print(json.dumps({"manifest":manifest,"controls":results},indent=2))
    return 0 if all(r["pass"] for r in results) else 3

if __name__=="__main__":
    raise SystemExit(main())
