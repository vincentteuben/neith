import unittest
from unittest.mock import patch
from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PrivateKey
from model import Verifier, prove, BROADCAST


# Acceptance of the standalone reference model, not of mesh authentication.
class IdentityTests(unittest.TestCase):
    def setUp(self):
        self.key = Ed25519PrivateKey.generate()
        self.other = Ed25519PrivateKey.generate()
        self.ctx = b'A' * 32
        self.v = Verifier(1, self.ctx, {2: self.key.public_key()})

    def exchange(self):
        c = self.v.issue(2, 0)
        return c, prove(self.key, self.ctx, 2, 1, c)

    def test_valid_and_wire_size(self):
        c, p = self.exchange()
        self.assertEqual((len(c), len(p)), (81, 145))
        self.assertTrue(self.v.verify(2, 1, p, 1))

    def test_replay(self):
        _, p = self.exchange()
        self.assertTrue(self.v.verify(2, 1, p, 1))
        self.assertFalse(self.v.verify(2, 1, p, 2))

    def test_wrong_key(self):
        c, _ = self.exchange()
        self.assertIsNone(prove(self.other, self.ctx, 2, 1, c))

    def test_tamper(self):
        _, p = self.exchange()
        self.assertFalse(self.v.verify(2, 1, p[:-1] + bytes([p[-1] ^ 1]), 1))
        self.assertTrue(self.v.verify(2, 1, p, 2))

    def test_wrong_context(self):
        c, _ = self.exchange()
        p = prove(self.key, b'B' * 32, 2, 1, c)
        self.assertFalse(self.v.verify(2, 1, p, 1))

    def test_wrong_endpoint(self):
        c, p = self.exchange()
        self.assertIsNone(prove(self.key, self.ctx, 3, 1, c))
        self.assertIsNone(prove(self.key, self.ctx, 2, 3, c))
        self.assertFalse(self.v.verify(3, 1, p, 1))
        self.assertFalse(self.v.verify(2, 3, p, 1))

    def test_expiry(self):
        _, p = self.exchange()
        self.assertFalse(self.v.verify(2, 1, p, 10000))

    def test_restart(self):
        _, p = self.exchange()
        v = Verifier(1, self.ctx, {2: self.key.public_key()})
        v.issue(2, 0)
        self.assertFalse(v.verify(2, 1, p, 1))

    def test_unknown_peer(self):
        self.assertIsNone(self.v.issue(3, 0))
        self.assertIsNone(self.v.issue(BROADCAST, 0))

    def test_capacity(self):
        for _ in range(4):
            self.assertIsNotNone(self.v.issue(2, 0))
        self.assertIsNone(self.v.issue(2, 0))
        self.assertIsNotNone(self.v.issue(2, 10000))

    def test_failed_attempt_budget(self):
        _, p = self.exchange()
        bad = p[:-1] + bytes([p[-1] ^ 1])
        for _ in range(4):
            self.assertFalse(self.v.verify(2, 1, bad, 1))
        self.assertFalse(self.v.verify(2, 1, p, 2))

    def test_bad_lengths_and_types(self):
        c, p = self.exchange()
        for bad in (b'', p[:-1], p + b'0', b'\x03' + p[1:]):
            self.assertFalse(self.v.verify(2, 1, bad, 1))
        self.assertIsNone(prove(self.key, self.ctx, 2, 1, c[:-1]))
        self.assertIsNone(prove(self.key, self.ctx, 2, 1, b'\x03' + c[1:]))

    def test_entropy_failure(self):
        with patch('model.secrets.token_bytes', side_effect=OSError):
            with self.assertRaises(OSError):
                self.v.issue(2, 0)
        self.assertFalse(self.v.pending)

    def test_clock_regression(self):
        self.v.issue(2, 10)
        with self.assertRaises(ValueError):
            self.v.issue(2, 9)

    def test_reserved_configuration(self):
        with self.assertRaises(ValueError):
            Verifier(BROADCAST, self.ctx, {})
        with self.assertRaises(ValueError):
            Verifier(1, self.ctx, {BROADCAST: self.key.public_key()})


if __name__ == '__main__':
    unittest.main(verbosity=2)
