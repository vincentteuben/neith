# NEITH IDENTITY / proposal 0.1

Fictional review inspired by Kevin Mitnick; no claim of his authorship or endorsement.
Status: experimental, local-only, not an accepted protocol or production security feature.

## Findings

A 64-bit NEITH address is a locator, not a credential. CRC detects accidental errors, not identity. HELLO, DATA, routing and sequence numbers are currently unauthenticated. A successful send is not delivery. A reboot can reuse a sequence. Finite caches cannot promise exactly-once behavior. No confidentiality, command authorization, secure enrollment, key lifecycle or resource policy exists in the mesh core.

## Design

Keep the five NEITH functions and two Radio functions unchanged. IDENTITY is an optional application-layer exchange over existing unicast DATA; no automatic replies or forwarding changes. No public traffic in this experiment.

Separate three things:
- Claim: locator and public-key fingerprint.
- Proof: possession of the private key for an explicitly enrolled public key.
- Trust: local policy; identity proof grants no operation, including OTA or commands.

Use standard Ed25519 (RFC 8032), SHA-256 of raw 32-byte public key, and a 32-byte unpredictable challenge from a platform CSPRNG. No custom cryptography. Each deployment supplies a fixed 32-byte context identifier, included in the signed transcript. Keys are enrolled through an authenticated out-of-band mechanism; no trust-on-first-use, default credentials or remote enrollment. No central authority is required for bilateral enrollment.

All integer fields big endian. Application payload type values are experimental and require an application namespace/dispatcher before integration.

    CHALLENGE: 0x01 | verifier locator (8) | prover locator (8) | fingerprint (32) | nonce (32)
    PROOF:     0x02 | same 80 bytes | Ed25519 signature (64)

Challenge is 81 bytes, proof 145 bytes, both below NEITH's 224-byte application limit. Sign ASCII NEITH-IDENTITY-v1 followed by NUL, 32-byte deployment context, and the complete 81-byte CHALLENGE. The proof does not disclose private keys. Reject reserved broadcast locators, incorrect lengths/types, wrong endpoint metadata, unknown or mismatched enrolled key, incorrect transcript/signature and expired/consumed challenges. A prover checks the expected fingerprint and locally configured locator before signing; response is an explicit application action, not an automatic radio service.

Verifier has at most four pending challenges, no silent eviction; local issuance only, lifetime 10 seconds, four failed signature checks per challenge. Successful verification consumes the challenge. Expiration uses local monotonic time, not remote timestamps. Restart discards pending challenges, fresh challenges use a CSPRNG. A production implementation must handle entropy failure, timer wrap, storage faults, key replacement/revocation, resource budgets and enrollment securely. Never log private keys or production challenge secrets.

Proof establishes key possession for one challenge, not ownership of a human name, physical node proximity, a secure route, confidentiality or subsequent DATA authenticity. A relay may forward a proof. Never use a cached identity success as permission to execute arbitrary later packets. Future authenticated application messages must bind operation, recipient, freshness and authorization; use a reviewed secure-channel protocol rather than inventing encryption. OTA needs independent signed image verification and rollback policy.

## Implementation boundary

The host reference model is a protocol experiment using a vetted crypto library, not embedded firmware. No dependency is introduced into src. A later freestanding implementation should use a platform crypto/entropy provider with explicit failure reporting, bounded state, target RAM/stack measurements and interoperability tests. No changes to NEITH or Radio, no enabling live forwarding, no shell or OTA integration.

## Acceptance gates

Before a merge: run the local model tests; review transcript encoding and enrollment semantics; verify crypto provider against standard vectors; measure target memory/time; test both endpoints through isolated NULL mesh; review rate limits and reset/revocation behavior; define authenticated application data independently. A passing model is not a security certification.
