# NEITH source readability review

12 December 2026.

## Scope

- Core and public interface: protocol framing, CRC and escaping, replay windows, receive backpressure, clock wrap, cold versus retained restart; diagrams and functional whitespace.
- Current and historical C++ tests: separate statements, scenarios, fixtures and helper functions; explanatory comments.
- Python qualification and identity reference: comments and spacing; unchanged executable lines except the mandatory active core source pins.
- Radio contract remains byte-for-byte identical. Historical result files, test gates and workload thresholds remain unchanged.

C++ lexical token sequences (excluding comments and whitespace) were compared before and after the edit for all changed C++ files. Preprocessor macro lines were retained. This is a static check, not a compiler or independent human review.

## Qualification pins

| Core file | Previous tested blob | Readability blob |
| --- | --- | --- |
| neith.cpp | df7c1528d93e3a6eedab60013224e6354f80f3fd | 9e20e75fc63c07a1638fb2c08f359d62973ad1c1 |
| neith.h | 7611b30da6d85b531e1b88c8a3f5ca4b2443096f | 7d8061d4b2c0248c63cf66c5b87b8526c29f0de4 |
| radio.h | d9a1116035f40e4df6fc6007081b7438aea0c197 | unchanged |

The active bench must pin the new source blobs: a formatting change still changes Git IDs. The new build is not the previously measured binary; historical RC3 results remain associated with the previous tested commit. CI must rerun before claiming equivalence or updated measurements. No compiler execution was available in the editing environment.

## Review perspectives

Frank/Bob: clarify wire format and state invariants. Charaf: keep presentation and source pins consistent. Nightshift: static token checks and CI follow-up. These are simulated team perspectives, not separate human sign-offs.

Current acceptance: `sh test/rc3.sh`, isolated controls, smoke and full NULL matrix. Cold churn remains a known failed integrity gate until measured otherwise. Older RC1/TDD and RC2 scripts, mutation patterns and Defqon fixtures require their matching historical core; the old four-node run script predates the restart symbol. No historical results overwritten. No production qualification or public traffic authorized.
