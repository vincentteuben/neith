"""Local protocol reference, never a network service."""
import hashlib
import secrets
import struct
from cryptography.exceptions import InvalidSignature
from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PrivateKey, Ed25519PublicKey
from cryptography.hazmat.primitives.serialization import Encoding, PublicFormat

DOMAIN = b'NEITH-IDENTITY-v1\0'
BROADCAST = (1 << 64) - 1
BODY = struct.Struct('>BQQ32s32s')


def locator(a):
    return isinstance(a, int) and 0 <= a < BROADCAST


def fingerprint(key):
    return hashlib.sha256(key.public_bytes(Encoding.Raw, PublicFormat.Raw)).digest()


# Bind the proof to a protocol domain and explicit context.
def transcript(context, challenge):
    if len(context) != 32:
        raise ValueError('context must be 32 bytes')
    return DOMAIN + context + challenge


def prove(key: Ed25519PrivateKey, context, own, source, challenge):
    if len(challenge) != BODY.size or not locator(own) or not locator(source):
        return None
    kind, verifier, prover, fp, _ = BODY.unpack(challenge)
    if kind != 1 or verifier != source or prover != own or fp != fingerprint(key.public_key()):
        return None
    return b'\x02' + challenge[1:] + key.sign(transcript(context, challenge))


# Local reference model only; not integrated into the NEITH core.
class Verifier:
    def __init__(self, own, context, enrolled):
        if not locator(own) or len(context) != 32 or len(enrolled) > 16:
            raise ValueError('invalid configuration')
        if any(not locator(a) or not isinstance(k, Ed25519PublicKey) for a, k in enrolled.items()):
            raise ValueError('invalid enrollment')
        self.own = own
        self.context = bytes(context)
        self.enrolled = dict(enrolled)
        self.pending = {}
        self.last = 0

    # The caller supplies monotonic time; reject backward movement.
    def expire(self, now):
        if now < self.last:
            raise ValueError('clock moved backwards')
        self.last = now
        for token, (deadline, _) in list(self.pending.items()):
            if now >= deadline:
                del self.pending[token]

    # Create a bounded outstanding challenge for an enrolled peer.
    def issue(self, peer, now):
        self.expire(now)
        if peer not in self.enrolled or len(self.pending) >= 4:
            return None
        nonce = secrets.token_bytes(32)
        challenge = BODY.pack(1, self.own, peer, fingerprint(self.enrolled[peer]), nonce)
        if challenge in self.pending:
            return None
        self.pending[challenge] = (now + 10000, 0)
        return challenge

    # Verify a proof in the context of outstanding local state.
    def verify(self, source, destination, proof, now):
        self.expire(now)
        if len(proof) != BODY.size + 64 or proof[0] != 2:
            return False
        challenge = b'\x01' + proof[1:BODY.size]
        if challenge not in self.pending:
            return False
        _, verifier, prover, fp, _ = BODY.unpack(challenge)
        key = self.enrolled.get(prover)
        if source != prover or destination != verifier or verifier != self.own or key is None or fp != fingerprint(key):
            return False
        deadline, attempts = self.pending[challenge]
        try:
            key.verify(proof[BODY.size:], transcript(self.context, challenge))
        except InvalidSignature:
            if attempts + 1 >= 4:
                del self.pending[challenge]
            else:
                self.pending[challenge] = (deadline, attempts + 1)
            return False
        del self.pending[challenge]
        return True  # key possession only; never grants permission
