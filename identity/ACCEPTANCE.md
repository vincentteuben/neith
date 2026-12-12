# IDENTITY acceptance report

Local host execution: Python 3, cryptography 46.0.4, no network I/O. Run from repository root with a local environment containing cryptography:

    python3 identity/test_model.py

Actual result: 15 tests, 0 failures, 0 errors (0.013 s in one local run; not a benchmark).

- valid signature and wire lengths
- replay rejection
- wrong enrolled key
- modified signature
- deployment context isolation
- endpoint binding
- expiration at the deadline
- restart invalidates pending state
- unknown and reserved peer
- bounded pending capacity and expiry
- failed-verification budget
- malformed lengths and types
- entropy failure (exception; no pending state)
- clock regression (exception)
- reserved enrollment configuration

Git blobs verified against the files actually executed:
model.py 2cda6f9b33fe69590d852f75b777914ce7db53d7
test_model.py e89a81c5c1b9195ed57c3a438ed9df617ad505bf

The reference model also bounds enrolled keys at 16; this is a laboratory policy, not a standardized NEITH limit. No embedded crypto provider, mesh adapter, authorization, encrypted application channel, mutual authentication, revocation workflow or hardware measurements are delivered. The model tests are not exhaustive or independent cryptographic validation. Entropy failure and backwards clock are explicit exceptions in this host reference. Real entropy quality and restart nonce uniqueness depend on the target CSPRNG. Pending state can be lost on restart; successful proofs do not grant any privileges. The design has not undergone independent security review. Do not deploy on public transport or attach a command/OTA service.
