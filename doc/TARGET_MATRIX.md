# Shared target matrix

ATUM and RAITH are independent reference products with the same five canonical
target names: null, ubuntu, windows, ipad, llm. The latter two are WASM profiles,
not native OS ports. Boot and runtime have different acceptance requirements.
PocketOS consumes contracts and pinned implementations; it does not depend on
an experimental port merely because a target is listed.

- [ATUM](https://github.com/vincentteuben/atum) — reference bootloader.
- [ATUM-Ports](https://github.com/vincentteuben/atum-ports) — independent additional boot platforms.
- [RAITH](https://github.com/vincentteuben/raith) — reference runtime.
- [RAITH-Ports](https://github.com/vincentteuben/raith-ports) — independent embedded runtime qualification.
- [PocketOS-Contracts](https://github.com/vincentteuben/PocketOS-Contracts) — shared interfaces.

## Reference targets

| Target | ATUM entry point | RAITH entry point | PocketOS |
| --- | --- | --- | --- |
| NULL | sh build.sh null | sh build.sh null | RAITH NULL acceptance |
| Ubuntu | sh build.sh ubuntu | sh build.sh ubuntu | RAITH Linux candidate |
| Windows | sh build.sh windows | sh build.sh windows | RAITH Windows candidate |
| iPad / WASM | sh build.sh ipad | sh build.sh ipad | Interactive WASM candidate |
| LLM / WASM | sh build.sh llm | sh build.sh llm --crown-micro | Interactive WASM route; host qualification separate |

For all 87 PVM1 operation IDs and verified sample dispatch results, see the dedicated [PVM1 capability matrix](VM_TARGET_CAPABILITIES.md).

These are routes, not an assertion of identical feature sets or real-device
acceptance. The historical RAITH no-argument build remains the iPad route.

## Additional platforms

| Target | ATUM / ATUM-Ports | RAITH-Ports | PocketOS |
| --- | --- | --- | --- |
| Linux console | Not required | Not required | Native headless Core + terminal, Registry and PVM1; [target notes](../src/platform/linux_console/README.md) |
| Cardputer ADV | Existing port; see acceptance record | Initial port compile PASS | CI candidate; physical qualification separate; [target guide](../src/platform/cardputer_adv/README.md) |
| Waveshare AMOLED 1.8 V1 | Pinned native loader | Pinned native runtime | CI candidate; physical qualification separate; [target guide](../src/platform/waveshare_amoled_18/README.md) |
| TAB5 / ESP32-P4 native | Not required | Not required | PlatformIO `tab5` / ESP-IDF 5.5.2; shared Core and SILK; [target notes](../src/platform/tab5_native/README.md) |
| CrowPanel / ESP32-S3 | Existing ATUM S3 reference compatibility | Initial port compile PASS | No claim of OS qualification |
| ATmega328P | Existing port | Initial port compile PASS | Not qualified |
| Arduino Due | No port verified here | Initial port compile PASS | Not qualified |
| Android native | Existing ATUM port | Not needed by native PocketOS APK | Native APK CI build and Android primitives; physical qualification separate; [target guide](../src/platform/android/README.md) |
| iPadOS native | Existing ATUM candidate | Planned | Not qualified |
| Switch 2 | Existing ATUM candidate | Planned | Not qualified |

Imported RAITH-Ports sources originate at
`0fb60831df176d2e57f39c3e7c7279b5a497ba0c`.
Initial port commit `d73862f0a63bd5ac64a924190bd5676aa2806eff` contains 17
hardware-specific source files verified byte-for-byte against upstream Git
blob IDs, five target directories, an independent PlatformIO config and CI.
RAITH reference dispatcher: `e74eb1bb0f2991e993a92414dff0fb367ec238c5`.

## Migration gates

1. Initial port qualification completed: [run 49434642984](https://github.com/vincentteuben/raith-ports/actions/runs/49434642984), provenance plus five compile jobs PASS.
2. Port-owned changes must update provenance and pass port-specific tests.
3. TAB5 DSI/rotation headers now resolve from pinned RAITH-Ports; common runtime remains pinned. Current downstream CI pending. Cardputer image builder now resolves from RAITH-Ports; its internal ATUM and RAITH kernel pins and BOOT v2 ABI are unchanged. Other consumers retain existing pins.
4. Only remove legacy embedded build entry points from reference main after the
   corresponding port and downstream acceptance are green.
5. Physical qualification requires device observations, not CI alone.

Next hardware task: native TAB5 SD support has host contract qualification and
requires physical mount, preview, fallback and restart acceptance.
No automatic flash or formatting. Other platforms remain unaffected.
