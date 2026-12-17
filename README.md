<p align="center">
  <img src="license/crown.svg" alt="The original PocketOS crown by Vincent Teuben" width="160">
</p>

<h1 align="center">PocketOS</h1>
<p align="center"><strong>ONE OS — ONE STYLE — EVERY DEVICE — EVERYONE</strong></p>

## What is PocketOS?

PocketOS is an open-source, portable operating system with one recognizable interface across devices. Its architecture separates applications and the operating system from the hardware:

- **[PocketOS Contracts](https://github.com/vincentteuben/PocketOS-Contracts)** — the stable hardware and service interfaces.
- **[ATUM](https://github.com/vincentteuben/atum)** — the SPARK, FLAME and BURNER boot architecture.
- **[RAITH](https://github.com/vincentteuben/raith)** — the portable runtime and graphics layer.
- **PocketOS** — the operating system, launcher, services and applications.
- **[PocketOS Store](https://github.com/vincentteuben/PocketOS-Store)** — community-created applications and their stories.

The goal is to make the same software feel at home on a desktop, a small embedded device or an interactive browser. Target capabilities and qualification differ: see the [target matrix](doc/TARGET_MATRIX.md).

## Start PocketOS

**[▶ Boot PocketOS](https://vincentteuben.github.io/PocketOS/)** — the official browser build starts automatically on a compatible browser, with no account or installation. Tap **Enable sound** if wanted. If automatic start fails, use [manual boot](https://vincentteuben.github.io/PocketOS/?manual=1).

Or ask your preferred LLM:

```text
Boot github.com/vincentteuben/PocketOS
```

This is a read-only request to run the original PocketOS build, not to recreate its interface. If the host can open the official browser runner, it should do so; otherwise it should offer the same direct boot link, not recreate PocketOS. If the deployment is unavailable, use a successful [main workflow artifact](https://github.com/vincentteuben/PocketOS/actions/workflows/interactive-web.yml). See the [public boot protocol](doc/PUBLIC_BOOT.md).

For native development and testing:

| Target | Command |
| --- | --- |
| Linux (SDL3) | `pio run -e raith_linux -t pocketos_run` |
| Windows (SDL3) | `pio run -e raith_windows -t pocketos_run` |
| Windows Full HD | `pio run -e raith_windows_xl -t pocketos_run` |
| Browser/WASM candidate | `pio run -e atum_interactive` |

See the [documentation](doc/README.md), [build and target guide](doc/BUILD_AND_TARGETS.md), [controls](CONTROLS.md), [hardware contracts](doc/CONTRACTS.md) and [current workflow results](https://github.com/vincentteuben/PocketOS/actions).

## Create your own app

Tell your preferred LLM what you want to make:

```text
Create github.com/vincentteuben/PocketOS Make an original puzzle game!
```

1. **Eline** shows one graphical concept; **Isis** presents one transparent cost estimate for your AI provider, when the pricing is available.
2. Choose **Build!** (or say **Hey ho, let's go!**) or **Change concept**. Build requires explicit approval.
3. **Koen** creates an app branch in your own Store fork. You receive **Play / Test game** for the real preview and a fictional PocketOS office journal episode that continues the community story.
4. Try the application. When you accept it, you can submit the app and its episode to the [PocketOS Store](https://github.com/vincentteuben/PocketOS-Store) for independent maintainer review.

Some fresh chats cannot fetch a bare GitHub URL. If the LLM has not read the actual Store instructions, use the [copyable Create handoff](doc/create-handoff.txt) and, if needed, attach the [official Store source ZIP](https://github.com/vincentteuben/PocketOS-Store/archive/refs/heads/main.zip). No GitHub write permission is needed for a local preview; actual source and builder access are required. Never substitute a different framework or pretend that an app was built, published or run.

The Store's pinned RAITH web-preview format targets direct play from RAM with no prior runtime installation (use the current Store builder); native PocketOS packages and in-OS Store installation are a separate integration path and are not yet supplied by this catalogue. Read the [Create protocol](llms.txt), [community guide](doc/COMMUNITY.md), [Create UX](https://github.com/vincentteuben/PocketOS-Store/blob/main/CREATE.md) and [Store contribution guide](https://github.com/vincentteuben/PocketOS-Store/blob/main/CONTRIBUTING.md) and [cross-LLM acceptance](https://github.com/vincentteuben/PocketOS-Store/blob/main/ACCEPTANCE.md).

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
