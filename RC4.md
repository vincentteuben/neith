# NEITH 1.0.0-rc.4 — managed profile candidate

## Decision: HOLD

This is an implementation candidate, not qualified or signed acceptance. RC3
results remain historical. CI must report actual outcomes. The team perspectives
are simulated; no claim of independent human review.

## 1. Cold restart

The existing init is retained only for legacy experimental interoperability;
it still discards volatile replay state. The new managed init requires a
storage provider. Slot zero is the TX sequence high-water mark; the other
slots are permanent per-source 64-sequence replay windows. The provider
commits before sending, local delivery or forwarding. A failure stops the
node and clears the inbox. Power loss after commit may lose a packet, but
must not replay a delivered packet if storage meets its contract.

Records are bound to deployment, address, profile and slot. The adapter must
distinguish initial provisioning from lost state, guarantee atomic ordered
durable writes and prevent rollback. No silent erase/reprovision, no automatic
eviction and no sequence wrap. Full tables refuse new sources. Changing
identity, key, storage format or resource profile requires a reviewed migration.
The laboratory retains records outside the core across simulated cold init;
this does not prove real NVM atomicity, endurance, corruption recovery or
protection against snapshot rollback. Self-unicast is local only.

## 2. Overload

Managed mode has separate origin and forwarding token buckets, charged before
TX, with caller-configured burst and frames/second. No dynamic allocations,
unbounded retries or automatic queue growth. Existing bounded decoder, inbox
and source tables remain. HELLO has its existing periodic budget; a reboot
resets credits. Byte budget is per update and requires a responsible scheduler.
The NULL test profile chooses origin 8 burst / 10 frames/s; forward 32 burst /
64 frames/s. These are engineering starting values, not an accepted SLA.
Counters expose origin/forward limiting, auth rejections, storage faults and
source saturation; they reset on cold init. A frame dropped for forwarding
pressure is not retried. A managed sender can reject a local send; local
acceptance never implies delivery. Re-run every original matrix workload;
report offered/accepted/delivered, loss and integrity, not just passes.

## 3. Security and wire profile

The managed profile uses the RC3 frame header and a distinct kind (0x90 HELLO,
0x91 DATA), then application payload, then a 16-byte HMAC-SHA-256 tag, then
the existing CRC. The MAC length includes the tag. The 39 unescaped header
bytes and application bytes are authenticated, including the link addresses,
network addresses, sequence, hop budget, kind and length. Prefix the transcript
with a deployment-unique fixed domain/context agreed by all members.
Forwarders verify before updating protocol state and recompute the tag after
changing link/hops. Maximum managed application payload is 217 bytes. No
plaintext fallback, no built-in credentials, crypto library or heap in src.
The provider is trusted, single-threaded and non-reentrant. The NULL adapter
uses OpenSSL and an intentionally public fixture key; never deploy that key.

Threats addressed by the managed design: unauthenticated outsiders changing or
injecting DATA, CRC-only forgery, recorded DATA replay under the persistent
state assumptions, and unbounded origin/forward frame production. Still
outside guarantees: group-member impersonation, compromised keys or peers,
jamming, traffic analysis, confidentiality, HELLO freshness, rollback of
storage, authenticated per-device identity, end-to-end command authorization
and signed OTA. Shared-key authentication is group membership only. The
existing Ed25519 identity proposal remains a separate experiment.

## Acceptance

- Preserve the original independent RC3 protocol oracle as a legacy regression
  suite; add independent Python HMAC/wire, restart, replay, provider-failure,
  rate limit and payload tests for the managed profile.
- Run unchanged NULL smoke/full workload definitions and nine controls with
  the new managed adapter. No gate weakened. Record exact source and binary
  hashes. Compare RC4 with RC3, noting the extra wire bytes and new budgets.
- Define a measured capacity envelope after runs, not before.
- Qualify actual durable-storage and crypto providers, power-cut boundaries,
  target stack/RAM and storage wear, enrollment/key lifecycle and revocation.
- Run 24 actual wall-clock hours on a dedicated authorized host (not the
  previous accelerated virtual duration or a hosted runner with a shorter
  job limit). Example: python3 test/lab/bench.py --nodes 10 --rate .1
  --tick-ms 1000 --ticks 86400 --pace --max-messages 1000000
  with output archived and actual wall time checked.
- Independent security review and production acceptance remain mandatory.

No live RF or Cybernet traffic, commands, OTA, or stable 1.0.0 release authorized.
