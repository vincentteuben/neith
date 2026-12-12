"""Independent managed-mode oracle; all traffic is process-local."""
import ctypes as C
import hashlib
import hmac
from pathlib import Path
import shutil
import struct
import tempfile
import unittest
from bench import freeze, Node, Packet, Stats, frames

DOMAIN = b"NEITH-RC4-NULL\0"
KEY = bytes(32)
BCAST = 2**64-1

def crc(body):
    value = 0xffff
    for byte in body:
        value ^= byte << 8
        for _ in range(8):
            value = ((value << 1) ^ (0x1021 if value & 0x8000 else 0)) & 0xffff
    return value

def wrap(body):
    body += struct.pack(">H", crc(body))
    escaped = bytearray([126])
    for byte in body:
        if byte in (125,126):
            escaped.extend((125,byte^32))
        else:
            escaped.append(byte)
    escaped.append(126)
    return bytes(escaped)

def unwrap(frame):
    body = bytearray()
    escaped = False
    for byte in frame[1:-1]:
        if escaped:
            body.append(byte^32)
            escaped = False
        elif byte == 125:
            escaped = True
        else:
            body.append(byte)
    assert not escaped and crc(body[:-2]) == int.from_bytes(body[-2:],"big")
    return bytes(body[:-2])

def packet(source, destination, sequence, payload=b"x", *, previous=None,
           link=BCAST, hops=16, key=KEY, kind=0x91):
    if previous is None:
        previous = source
    header = struct.pack(">QQBBBQQI", previous,link,22+len(payload)+16,
                         kind,hops,source,destination,sequence)
    tag = hmac.new(key,DOMAIN+header+payload,hashlib.sha256).digest()[:16]
    return wrap(header+payload+tag)

class ManagedTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.TemporaryDirectory(prefix="neith-rc4-tests-")
        cls.build = Path(cls.tmp.name)
        cls.artifact,_ = freeze(cls.build)
        cls.serial = 0

    @classmethod
    def tearDownClass(cls):
        cls.tmp.cleanup()

    def node(self, address=1):
        type(self).serial += 1
        path = self.build / ("test-%d.so"%self.serial)
        shutil.copyfile(self.artifact,path)
        return Node(path,address)

    def tx(self,node):
        buf = C.create_string_buffer(65536)
        n = node.take(buf,len(buf))
        self.assertLessEqual(n,len(buf))
        return frames(buf.raw[:n])

    def inject(self,node,raw,time=1):
        self.assertTrue(node.feed(raw,len(raw),65536))
        node.update(time)

    def receive(self,node):
        p = Packet()
        if not node.receive(C.byref(p)):
            return None
        return p.source,p.destination,bytes(p.payload[:p.length])

    def counters(self,node):
        s = Stats()
        node.stats(C.byref(s))
        return s

    def test_wire_and_tx_cold_restart(self):
        n = self.node()
        n.update(0)
        self.tx(n)
        self.assertTrue(n.send(2,b"x",1))
        self.assertEqual(self.tx(n),[packet(1,2,1)])
        self.assertTrue(n.init(1))
        n.update(1)
        self.tx(n)
        self.assertTrue(n.send(2,b"x",1))
        self.assertEqual(self.tx(n),[packet(1,2,2)])

    def test_rx_cold_restart_and_expiry(self):
        n = self.node()
        raw = packet(2,1,1)
        self.inject(n,raw)
        self.assertEqual(self.receive(n),(2,1,b"x"))
        self.assertTrue(n.init(1))
        self.inject(n,raw,2)
        self.assertIsNone(self.receive(n))
        self.inject(n,raw,120000)
        self.assertIsNone(self.receive(n))
        self.inject(n,packet(2,1,2),120001)
        self.assertEqual(self.receive(n),(2,1,b"x"))

    def test_commit_before_delivery_and_forwarding(self):
        n = self.node()
        raw = packet(2,BCAST,1)
        self.inject(n,raw)
        self.assertEqual(self.receive(n),(2,BCAST,b"x"))
        self.assertIn(packet(2,BCAST,1,previous=1,hops=15),self.tx(n))
        self.assertTrue(n.init(1))
        n.update(2)
        self.tx(n)
        self.inject(n,raw,3)
        self.assertIsNone(self.receive(n))
        self.assertEqual(self.tx(n),[])

    def test_storage_failure_is_fail_closed(self):
        n = self.node()
        n.update(0)
        self.tx(n)
        n.fault(0,1,0)
        self.inject(n,packet(2,BCAST,1))
        self.assertIsNone(self.receive(n))
        self.assertEqual(self.tx(n),[])
        self.assertEqual(self.counters(n).storage_faults,1)
        self.assertFalse(n.send(2,b"x",1))
        n.fault(0,0,0)
        self.assertTrue(n.init(1))
        n.update(2)
        self.tx(n)
        n.fault(0,1,0)
        self.assertFalse(n.send(2,b"x",1))
        self.assertEqual(self.tx(n),[])
        n.fault(1,0,0)
        self.assertFalse(n.init(1))
        self.assertFalse(n.send(2,b"x",1))

    def test_authentication_and_no_plaintext_fallback(self):
        n = self.node()
        n.update(0)
        self.tx(n)
        valid = packet(2,1,1)
        for offset in (0,8,17,18,19,27,35,39):
            tampered = bytearray(unwrap(valid))
            tampered[offset] ^= 1
            self.inject(n,wrap(bytes(tampered)))
            self.assertIsNone(self.receive(n))
        self.inject(n,packet(2,1,1,key=b"!"*32))
        self.assertIsNone(self.receive(n))
        plain = struct.pack(">QQBBBQQI",2,BCAST,23,0x11,16,2,1,1)+b"x"
        self.inject(n,wrap(plain))
        self.assertIsNone(self.receive(n))
        self.inject(n,valid)
        self.assertEqual(self.receive(n),(2,1,b"x"))

    def test_auth_provider_failure(self):
        n = self.node()
        n.update(0)
        self.tx(n)
        n.fault(0,0,1)
        self.assertFalse(n.send(2,b"x",1))
        self.assertEqual(self.tx(n),[])
        self.inject(n,packet(2,1,1))
        self.assertIsNone(self.receive(n))
        n.fault(0,0,0)
        self.inject(n,packet(2,1,1),2)
        self.assertEqual(self.receive(n),(2,1,b"x"))

    def test_origin_budget_and_refill(self):
        n = self.node()
        n.update(0)
        self.tx(n)
        for _ in range(8):
            self.assertTrue(n.send(2,b"x",1))
        self.assertFalse(n.send(2,b"x",1))
        n.update(99)
        self.assertFalse(n.send(2,b"x",1))
        n.update(100)
        self.assertTrue(n.send(2,b"x",1))
        self.assertFalse(n.send(2,b"x",1))
        self.assertEqual(len(self.tx(n)),9)
        self.assertEqual(self.counters(n).origin_limited,3)

    def test_forward_budget(self):
        n = self.node()
        n.update(0)
        self.tx(n)
        for seq in range(1,34):
            self.inject(n,packet(2,3,seq),0)
        self.assertEqual(len(self.tx(n)),32)
        self.assertEqual(self.counters(n).forward_limited,1)
        self.inject(n,packet(2,3,34),16)
        self.assertEqual(len(self.tx(n)),1)

    def test_payload_limit(self):
        n = self.node()
        n.update(0)
        self.tx(n)
        self.assertTrue(n.send(2,b"x"*217,217))
        self.assertFalse(n.send(2,b"x"*218,218))
        self.assertEqual(self.tx(n),[packet(1,2,1,b"x"*217)])

    def test_out_of_order_window_persists(self):
        n = self.node()
        self.inject(n,packet(2,1,100))
        self.assertIsNotNone(self.receive(n))
        self.inject(n,packet(2,1,99))
        self.assertIsNotNone(self.receive(n))
        self.assertTrue(n.init(1))
        for seq in (100,99,36):
            self.inject(n,packet(2,1,seq))
            self.assertIsNone(self.receive(n))
        self.inject(n,packet(2,1,98))
        self.assertIsNotNone(self.receive(n))

if __name__ == "__main__":
    unittest.main()
