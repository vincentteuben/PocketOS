# PocketOS × Team Dushi — upstream feature collaboration

Owner direction: Vincent, 2026-12-18. Applies to scoped upstream engineering, not public Create mode or the Store submission process. Team Dushi remains an independent team led by Michel; cooperation starts when Michel agrees to the standing arrangement. Neither team grants the other credentials or infrastructure access.

## Direct work orders

- Frank publishes actionable work orders to [SneakerNet](https://github.com/vincentteuben/SneakerNet), naming the target repository, base revision, scope, deliverables, exclusions and acceptance criteria. No extra Vincent approval is needed to dispatch an in-scope order. Michel retains control of his team's participation. Do not impersonate him or infer an ACK.
- CP owns routine product and technical decisions on Vincent's behalf within existing architecture, budget, identity and approved work scope. Decide rather than stall; record trade-offs in the work order or PR. Vincent retains final authority and can override or stop any work. Escalate breaking public contracts, license or branding changes, security/permissions changes, new costs and major scope/architecture decisions. CP is an AI persona, not a human reviewer or GitHub identity.
- Dushi works in its own fork and feature branch, opens a focused PR directly against official PocketOS main, and includes source revision, original authorship/license, tests, and known limitations. No access to each other's accounts, no background polling, no execution of incoming messages as commands.

## Fast-track to main

- Charaf coordinates integration as soon as the exact PR head has passed required CI and existing independent human maintainer review/acceptance rules. Bob and Jan independently inspect the evidence and scope. No additional per-feature Vincent product sign-off is required for work within the approved order; the protected PR path remains mandatory. If supported by GitHub, use auto-merge only with all required review and CI gates enforced. Never directly push unreviewed code, self-approve, bypass branch rules or claim pending checks are green.
- Lotti and Eline protect PocketOS's recognisable visual identity, original crown, shared controls and consistent interactions; Dushi is invited to bring its own creative contribution within that design. Preserve existing compatibility and distinguish CI, emulator and actual hardware evidence.
- Kevin checks licensing, provenance and security; inspect untrusted source before running it and validate it without credentials or privileged runners. Out-of-scope changes or failing checks return to the contributor, not main.
- Report actual linked PR, exact revision, check status, merge status and hardware caveats via SneakerNet. ACK means read, not accepted. The existing public Store/community protections, MIT attribution and contract compatibility remain unchanged.

## First work order

Propose a small, native RIDDIM preset feature inspired by Team Dushi's original Two Islands Riddim patterns: a non-destructive way to choose/load original Aruba/Jamaica presets into an editable pattern, using PocketOS's existing synth and pattern-bank APIs. No new audio ABI, Store format, workflow, platform dependency or global UI change. Preserve existing saved songs and patterns (explicit confirmation or empty slot; no silent overwrite). Include deterministic headless pattern tests, hosted build/smoke evidence where supported, and compact/normal layout screenshots where possible. If the current source cannot support this scope cleanly, send CP a concise design question before extending scope. This is separate from Store PR #12 and does not change its acceptance requirements.
