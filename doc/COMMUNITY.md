# PocketOS community development

PocketOS is open source. Official ATUM, RAITH, Contracts, ports, OS and Store are maintained upstream; anyone may read, fork and modify copies under their applicable licenses.

## Two entry points

`Boot github.com/vincentteuben/PocketOS` launches the actual official PocketOS build read-only. Follow [llms.txt](../llms.txt), preserve the original boot and renderer, and never claim execution unless observed.

`Create github.com/vincentteuben/PocketOS <original app idea>` starts a **community app proposal**, not OS modification:

1. **Eline (design):** one graphical concept for an original app in the existing PocketOS visual style, preferably an actual render when the host supports it. A concept is not a running app.
2. **Isis (English, community):** one transparent estimate/range for the user's LLM provider; show assumptions and currency. If provider/account pricing or usage is unavailable, state that rather than invent a price. PocketOS charges no generation/submission fee.
3. Wait for the user's explicit build authorization ("Hey ho, let's go!" or "Push to main!"). In Create mode these phrases mean create a separate branch in the user's own fork of [PocketOS-Store](https://github.com/vincentteuben/PocketOS-Store); never push official main.
4. **Koen (Dutch, configuration management):** verify the authenticated fork owner and base revision; create `app/<id>`; keep generated files in its app directory. Produce the real pinned RAITH preview using the official Store builder's portable index.html; the compatible ATUM stage 0/RAITH ABI 1 bytes are embedded and verified without installation, networking or origin-local storage. The legacy installed.html remains available. If no fork/write access exists, offer candidate files instead, never impersonate a successful push.
5. Generate one fictional journal episode in `apps/<id>/JOURNAL.md` in the same fork/application branch. Read the bounded recent accepted episodes and preserve the continuing office story. The chapter is entertainment: no invented CI results, pushes, device tests, real identities, private user data or actual cost claims. Put engineering evidence in a separate factual section. Immediately after approval present the full readable episode directly in chat, before lengthy build/test work (stream when supported). The story title and prose come first; use the story-first HTML/TXT reading editions, preserve the canonical journal bytes, and never replace Vincent’s exact original crown with a generic icon. If a static viewer cannot execute the portable file, report NOT STARTED and offer a full-browser handoff plus the readable story. A separate explicit acceptance authorizes offering a Store pull request. **Frank and maintainers** review licenses, safety, compatibility and actual acceptance evidence. **Bob and Jan** verify checks and separate CI evidence from physical results.
6. Only a trusted maintainer can merge an accepted Store contribution. The generated index on official Store main is the catalogue of accepted entries. Browser publication and in-OS Store installation are distinct, not yet implemented for this catalogue.

The first Store format `raith-web-v1` is a RAITH/ATUM **web application preview**, not the native PocketOS app ABI or a .pos package. It uses the official pinned library with an embedded, verified, portable ATUM/RAITH boot path by default; the legacy variant supports a compatible origin-local installed runtime. No camera, microphone, audio, network or filesystem through this graphics/input format. Keep native/capability extensions separate until independently qualified.

## Guardrails

- Maintainers protect official default branches: PR-only, no force push, no deletion, no bypass by community users. CI checks and human review before acceptance. GitHub permissions rather than prompt instructions are the actual enforcement.
- Do not give community AI credentials to official repositories. Do not invent identity, bypass protection, silently merge or execute arbitrary PR code with credentials.
- No changes to contracts, ATUM, RAITH, port libraries, core, workflow or other apps as part of Create. Legitimate upstream improvements can be proposed via their own separate reviewed PR.
- Never pretend the preview is a sandbox. JavaScript is executable; use a separate disposable origin/profile for unreviewed code and only explicit trusted runtime installation. Do not use privileged runners, secrets or production origins.
- The Store initially contains no accepted apps. Michel's camera app is a potential first contribution after permission, source and genuine runtime qualification; do not claim publication until it happens.

See the [Create UX](https://github.com/vincentteuben/PocketOS-Store/blob/main/CREATE.md), [Store contribution guide](https://github.com/vincentteuben/PocketOS-Store/blob/main/CONTRIBUTING.md), [Store security model](https://github.com/vincentteuben/PocketOS-Store/blob/main/SECURITY.md) and [RAITH app ABI](https://github.com/vincentteuben/RAITH/blob/57a67d24b465942a884c32b71131ed6974bb009c/llms.txt).
