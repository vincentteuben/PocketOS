# PocketOS documentation

`doc/` is the canonical documentation directory. The old `docs/` tree was moved here without dropping any existing pages; links to old frozen documentation remain available at [the previous revision](https://github.com/vincentteuben/PocketOS/tree/074e1ac1022765f977539e13808bf346a65b9585/docs). Use the new paths for current links.

## Start and contribute

- [Public README](../README.md) — what PocketOS is, Boot, Create, Ask, Info, philosophy.
- [Public auto-boot and deployment](PUBLIC_BOOT.md) — one-click browser entry, fallbacks and acceptance.
- [LLM entry protocol](../llms.txt) — the authoritative Boot/Create/Ask/Info commands.
- [Portable Ask handoff](ask-handoff.txt) — source-grounded questions and read-only team routing.
- [Official creator card](https://vincentteuben.github.io/PocketOS/info.html) — original crown and creator credit.
- [Portable Create handoff](create-handoff.txt) — restricted-chat source attachment fallback.
- [Create tester sprint and feedback](CREATE_TESTER_SPRINT.md) — priorities, test guide and voluntary reporting.
- [Community workflow](COMMUNITY.md) — design, cost, forks, preview, story, submission and acceptance.
- [Store Create UX](https://github.com/vincentteuben/PocketOS-Store/blob/main/CREATE.md) and [contribution guide](https://github.com/vincentteuben/PocketOS-Store/blob/main/CONTRIBUTING.md).
- [Team and journal style](TEAM.md).
- [Team Dushi upstream feature collaboration](DUSHI_COLLABORATION.md).

## Develop and test

- [Vincent coding style and zZz review](CODING_STYLE.md).
- [Build and targets (former technical README, historical)](BUILD_AND_TARGETS.md).
- [Linux console — headless kernel, Registry and PVM1](../src/platform/linux_console/README.md).
- [Target matrix](TARGET_MATRIX.md), [controls](../CONTROLS.md), [display](Display.md).
- [PocketGUI reusable components](PocketGUI.md).
- [Application design sheets and review workflow](APP_DESIGN.md).
- [Native Store and Chronicles](STORE_NATIVE.md) — offline snapshot, compatibility and update procedure.
- [Graphical unit-test standard (Testnators)](GRAPHICS_TESTS.md).
- [Render pipeline profiler and TAB5 performance acceptance](RENDER_PROFILER.md).
- [Display and design standard](PocketOS_Dispay_and_Design_Standard.md) (legacy filename retained).
- [Hardware contracts (all interfaces)](CONTRACTS.md).
- [PVM1 quickstart and assembler](PVM_QUICKSTART.md), [target-by-operation capability matrix](VM_TARGET_CAPABILITIES.md).
- [PVM1 bytecode instruction set](VM_INSTRUCTIONS.md) and [native VM lifecycle bridge](VM_RUNTIME.md), [87 Contract-call operation wire reference and examples](VM_CONTRACT_OPERATIONS.md).
- [PVM1 defensive security audit and defect log](PVM_SECURITY_AUDIT.md).
- [RC1 readiness and maintainer acceptance](RC1_READINESS.md).
- [Filesystem and resource contracts](FILESYSTEM_RESOURCES.md).
- [Foundation API](foundation/PUBLIC_API.md) and [subsystems](foundation/SUBSYSTEMS.md).
- [Registry architecture and typed controls](REGISTRY.md) · [Key inventory](REGISTRY_KEYS.md).
- [Qualification ledger](qualification-ledger-2026-12-13.md), [integration review](integration-review-2026-12-13.md), [Tab5 SD acceptance](TAB5_SD_ACCEPTANCE.md).
- [Riddim](riddim.md), [RIDDIM V2 contracts and architecture](riddim-v2-architecture.md), [Silk gestures](silk-gestures.md).
- [LLM-ChatGPT runner](LLM-CHATGPT.md) — automatic SPARK, FLAME and BURNER.
- [Actual CI jobs](https://github.com/vincentteuben/PocketOS/actions).

Technical documentation should be added here, not in a second root-level documentation directory. Target-local READMEs remain next to their source; link to these shared contracts rather than duplicate them.


- [Waveshare ESP32-S3-Touch-AMOLED-1.8 V1 native port](../src/platform/waveshare_amoled_18/README.md)

- [Native graphics engines and FENIX demo](NATIVE_GRAPHICS.md)
