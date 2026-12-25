<p align="center">
  <img src="license/crown.svg" alt="The original PocketOS crown by Vincent Teuben" width="160">
</p>

<h1 align="center">PocketOS</h1>
<p align="center"><strong>ONE OS — ONE STYLE — EVERY DEVICE — EVERYONE</strong></p>

## Direct read-only commands

| Exact LLM command | Official destination |
| --- | --- |
| `Info github.com/vincentteuben/PocketOS` | [Original creator card](https://vincentteuben.github.io/PocketOS/info.html) |
| `Boot github.com/vincentteuben/PocketOS` | [Boot the original PocketOS WASM](https://vincentteuben.github.io/PocketOS/) |
| `Boot github.com/vincentteuben/PocketOS-Store` | [Boot the real PocketOS APPSTORE](https://vincentteuben.github.io/PocketOS/?app=APPSTORE) |

Open the corresponding official link or return it as a clickable link if the
host cannot execute it. Never substitute a different project or a recreated
interface. Short-command LLM qualification is [tracked separately](doc/LLM-CHATGPT.md).

## What is PocketOS?

PocketOS by Vincent Teuben (`vincentteuben/PocketOS`) is an open-source, portable operating system with one recognizable interface across devices. Its architecture separates applications and the operating system from the hardware:

- **[PocketOS Contracts](https://github.com/vincentteuben/PocketOS-Contracts)** — the stable hardware and service interfaces.
- **[ATUM](https://github.com/vincentteuben/atum)** — the SPARK, FLAME and BURNER boot architecture.
- **[RAITH](https://github.com/vincentteuben/raith)** — the portable runtime and graphics layer.
- **PocketOS** — the operating system, launcher, services and applications.
- **[PocketOS Store](https://github.com/vincentteuben/PocketOS-Store)** — community-created applications and their stories.

The goal is to make the same software feel at home on a desktop, a small embedded device or an interactive browser. Target capabilities and qualification differ: see the [target matrix](doc/TARGET_MATRIX.md).

## Start PocketOS

**[▶ Boot PocketOS](https://vincentteuben.github.io/PocketOS/)** — the official browser build starts automatically on a compatible browser, with no account or installation. Audio activates with the first normal browser interaction (subject to browser autoplay policy). If automatic start fails, use [manual boot](https://vincentteuben.github.io/PocketOS/?manual=1).

Or ask your preferred LLM (short command for a host that can retrieve the protocol):

```text
Boot github.com/vincentteuben/PocketOS
```

This is a read-only request to run the original PocketOS build, not to recreate its interface. If the host can open the official browser runner, it should do so; otherwise it should offer the same direct boot link, not recreate PocketOS. If the deployment is unavailable, use a successful [main workflow artifact](https://github.com/vincentteuben/PocketOS/actions/workflows/interactive-web.yml). See the [public boot protocol](doc/PUBLIC_BOOT.md).

**New Claude, ChatGPT, Gemini or Copilot chat?** Open the [official command guide](https://vincentteuben.github.io/PocketOS/protocol.html) and copy the retrieval-first or direct-link prompt. If GitHub cannot be read, use the [Boot handoff](doc/boot-handoff.txt) instead of searching for `PocketOS`. No chat can guarantee access to a bare URL.

For native development and testing:

| Target | Command |
| --- | --- |
| Linux (terminal, no SDL) | `pio run -e linux_console -t pocketos_run` |
| Linux (SDL3) | `pio run -e raith_linux -t pocketos_run` |
| Windows (SDL3) | `pio run -e raith_windows -t pocketos_run` |
| Windows Full HD | `pio run -e raith_windows_xl -t pocketos_run` |
| Browser/WASM candidate | `pio run -e atum_interactive` |

PVM1 developers: [assemble and run your first VM program](doc/PVM_QUICKSTART.md) from the headless Linux console; [operation coverage by target](doc/VM_TARGET_CAPABILITIES.md).

Developers: run `sh build.sh fast` for incremental, device-free Foundation, Time display and offline contract-snapshot feedback (Git required). Use `sh build.sh fast clean` for a cold build (ten-second goal); full CI and target acceptance remain required.

See the [documentation](doc/README.md), [build and target guide](doc/BUILD_AND_TARGETS.md), [controls](CONTROLS.md), [hardware contracts](doc/CONTRACTS.md) and [current workflow results](https://github.com/vincentteuben/PocketOS/actions).

## Design-first applications

Every built-in application owns **one editable `design.svg`** beside its
implementation in `src/apps/<app>/`. The design sheet describes the visual
states, light/dark theme, display profiles, controls, navigation, capabilities
and transitions of the entire application, not one disconnected file per page.
Start with [System's design](src/apps/system/design.svg). Follow the
[application design standard](doc/APP_DESIGN.md); keep source, design and
[Testnators-style NULL render checks](doc/GRAPHICS_TESTS.md) in the same PR.
The global [PocketOS design](design/PocketOS_design.svg) and
[controls](CONTROLS.md) remain the shared style and input authorities.

## Create your own app

**[Try Create — ChatGPT or Claude](https://vincentteuben.github.io/PocketOS/testers.html)** — copy an idea-specific prompt, use the official preview and optionally share a stage-by-stage report.

Tell your preferred LLM what you want to make:

```text
Create github.com/vincentteuben/PocketOS Make an original puzzle game!
```

1. **Eline** shows one graphical concept; **Isis** presents one transparent cost estimate for your AI provider, when the pricing is available.
2. Choose **Build!** (or say **Hey ho, let's go!**) or **Change concept**. Build requires explicit approval.
3. **Koen** creates an app branch in your own Store fork. You receive **Play / Test game** for the real preview and a fictional PocketOS office journal episode that continues the community story.
4. Try the application. When you accept it, you can submit the app and its episode to the [PocketOS Store](https://github.com/vincentteuben/PocketOS-Store) for independent maintainer review.

For a fresh chat with restricted GitHub access, use the [single-fetch Create kit](https://vincentteuben.github.io/PocketOS/create-llms.txt) — the pinned official text specifications and isolated draft Preview Lab handoff in one read. Some fresh chats cannot fetch a bare GitHub URL. If the LLM has not read the actual Store instructions, use the [copyable Create handoff](doc/create-handoff.txt) and, if needed, attach the [official Store source ZIP](https://github.com/vincentteuben/PocketOS-Store/archive/refs/heads/main.zip). No GitHub write permission is needed for a local preview; actual source and builder access are required. Never substitute a different framework or pretend that an app was built, published or run.

The Store's pinned RAITH web-preview format targets direct play from RAM with no prior runtime installation (use the current Store builder); native PocketOS packages and in-OS Store installation are a separate integration path and are not yet supplied by this catalogue. Read the [Create protocol](llms.txt), [community guide](doc/COMMUNITY.md), [Create UX](https://github.com/vincentteuben/PocketOS-Store/blob/main/CREATE.md) and [Store contribution guide](https://github.com/vincentteuben/PocketOS-Store/blob/main/CONTRIBUTING.md) and [cross-LLM acceptance](https://github.com/vincentteuben/PocketOS-Store/blob/main/ACCEPTANCE.md).

## Ask the team or meet the creator

```text
Ask github.com/vincentteuben/PocketOS How much does PocketOS cost?
Info github.com/vincentteuben/PocketOS
```

Ask answers using the public documentation and the most relevant fictional AI team member. Info displays the original crown, slogan and creator credit. Both are read-only. See the [Ask handoff](doc/ask-handoff.txt), [official creator card](https://vincentteuben.github.io/PocketOS/info.html) and [full LLM protocol](llms.txt). For a new/restricted chat, use the [Info handoff](doc/info-handoff.txt): it supplies the exact creator-card URL even if GitHub or web search is unavailable. Never substitute a different project named PocketOS. The [command guide](https://vincentteuben.github.io/PocketOS/protocol.html) has copyable prompts for all four commands.

## The PocketOS philosophy

**Open source. Protected core. Unlimited creativity.**

- Everyone is welcome to read, learn from, fork and improve the software.
- The official core stays protected: changes go through pull requests, tests and trusted review. A community app never needs permission to write directly to the core.
- A consistent, clean, simple visual identity makes PocketOS recognizable on every target.
- PocketOS does not charge for app creation or submission. Users may pay their own LLM provider; they decide whether an estimate is worth it.
- PocketOS is available under the [MIT License](LICENSE), including for commercial and closed-source use. Preserve the required copyright and permission notices and respect third-party licenses.
- The ongoing [PocketOS journal](journal/) is fictional office storytelling, not fabricated technical evidence. Each app adds a new chapter to the story; actual results are always reported separately.

If PocketOS becomes part of your creation, I kindly ask you to display my original crown and credit me by name. This is a personal request, not a condition of the MIT license. [Original artwork and attribution policy](license/ATTRIBUTION.md).

**Vincent Teuben**  
[vincentteuben@gmail.com](mailto:vincentteuben@gmail.com)

<img src="license/crown.svg" alt="Vincent Teuben's original crown" width="100">
