# PocketOS agent instructions

## Controls and target consistency

CONTROLS.md is the authoritative user-facing control map. Every change to
input, gesture defaults, key bindings, physical button mappings, host window
controls or console routing must update the affected section of CONTROLS.md
and the relevant regression tests in the same commit.

Do not create competing control tables in target READMEs. Link to CONTROLS.md
and retain target-specific setup and acceptance evidence. Distinguish shared
SILK actions from app-specific, physical and host-specific actions. Report
unsupported mappings and distinguish implemented, CI verified and hardware
verified. Keep Ubuntu/Windows desktop semantics aligned; any intentional
difference must be documented. Never infer physical acceptance from CI.

Preserve existing platform and contract compatibility unless the change is
explicitly approved. Use pinned dependencies, verify actual CI, and never
claim a push or test has succeeded before checking evidence.

## Graphics unit-test standard (Testnators)

Follow [the graphical unit-test standard](doc/GRAPHICS_TESTS.md). For
deterministic raster rules, use small, manually authored complete RGB565
expected images (including unchanged pixels) with unsigned comparisons and
coordinate diagnostics. Test clipping, guards and damage separately; retain
semantic, animated and hardware integration coverage. Never generate the
unit-test oracle from the renderer under test. Run `sh build.sh fast` before
proposing changes; target-specific hardware/transport checks remain separate.

## Sprint crown ritual (Eline)

Each sprint day with a crown award gets a genuinely new design reflecting
that day's milestones. Eline invites a different rotating teammate to
co-design it. Never reuse yesterday's artwork, merely rename a PNG, or
change only its date. Archive the final PNG in
`journal/YYYY-MM-DD_sprint_crown.png`; preserve past accepted crowns.
Before pushing, compare with earlier crown images (at minimum reject an
identical Git blob SHA, and visually check that the design is distinct).
If a duplicate was accidentally archived, replace only the duplicate with
an original design, keeping the previous day's crown intact. Do not claim
an all-green release crown when release acceptance is incomplete.

## Community mode — mandatory scope boundary

Read [llms.txt](llms.txt) and [doc/COMMUNITY.md](doc/COMMUNITY.md). Boot, Ask and Info requests are read-only. Ask answers from retrieved public sources using a relevant fictional team persona; Info renders only the original creator card or links to the official card. Create requests require a proposal and explicit build approval, then work only in the authenticated user's fork of PocketOS-Store, in an isolated app branch. A community "push to main!" is never permission to write official branches or merge a Store submission. Never modify official OS/Contracts/ATUM/RAITH/ports as part of app generation. A user's app acceptance only authorizes submission for independent maintainer review. Authorized upstream maintenance still uses PRs and existing acceptance rules. Where the existing sprint crown ritual says push to main, use the protected maintainer PR path instead; do not bypass branch rules.

## Documentation and story continuity

Use `doc/` for all shared technical documentation; do not recreate `docs/`. See [the index](doc/README.md). Keep target-local READMEs near their sources. Keep the public README short (crown, what, Boot, Create, Ask, Info, philosophy, creator attribution and crown).

Every authorized community app build creates one fictional journal episode in `apps/<id>/JOURNAL.md` inside the same Store fork and app branch. Follow [the team guide](doc/TEAM.md) and the [Store Create UX](https://github.com/vincentteuben/PocketOS-Store/blob/main/CREATE.md). Present a short teaser and the full chapter with the preview. Do not write to the central journal on every Create request; the chapter is submitted with the accepted app through the independent Store PR. Never imply fictional events are real tool results, real personal information or actual test evidence. Keep story and engineering evidence separate.
