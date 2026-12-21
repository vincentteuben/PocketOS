# Foundation — public callable surface v0.1

Baseline: 4a2baca344637eb8440f875be75e8f6603292f1c. Manual header inventory; 211 explicitly named callable declarations/slots across the inspected runtime API surfaces. Not an exhaustive C++ ABI or coverage claim. Constructors/destructors explicitly declared are included; implicit special members, inherited duplicates, private/internal-only methods, test-only hooks, data fields and callback typedefs are not counted. Virtual overrides and C ABI slots are counted per declaring type. Rows are acceptance work items, not pass results.

Rows without direct evidence remain UNMAPPED. Selected mapped cases link exact regression names; coverage is limited to the named assertions, not a full API PASS. Grouped acceptance notes are a starting point, not verified behavior specifications.

| ID | Callable | Header | Acceptance focus | Evidence |
|---|---|---|---|---|
| API-001 (C01) | `PocketOS::PocketOS` | [header](../../src/pocketos/pocket_os.h) | Lifecycle, mode, invalidation, bounds; deleted copy operations excluded. | UNMAPPED |
| API-002 (C01) | `PocketOS::~PocketOS` | [header](../../src/pocketos/pocket_os.h) | Lifecycle, mode, invalidation, bounds; deleted copy operations excluded. | UNMAPPED |
| API-003 (C01) | `PocketOS::init` | [header](../../src/pocketos/pocket_os.h) | Lifecycle, mode, invalidation, bounds; deleted copy operations excluded. | UNMAPPED |
| API-004 (C01) | `PocketOS::loop` | [header](../../src/pocketos/pocket_os.h) | Lifecycle, mode, invalidation, bounds; deleted copy operations excluded. | UNMAPPED |
| API-005 (C01) | `PocketOS::invalidate` | [header](../../src/pocketos/pocket_os.h) | Lifecycle, mode, invalidation, bounds; deleted copy operations excluded. | UNMAPPED |
| API-006 (C01) | `PocketOS::log_info` | [header](../../src/pocketos/pocket_os.h) | Lifecycle, mode, invalidation, bounds; deleted copy operations excluded. | UNMAPPED |
| API-007 (C01) | `PocketOS::set_target_fps` | [header](../../src/pocketos/pocket_os.h) | Lifecycle, mode, invalidation, bounds; deleted copy operations excluded. | MAPPED: CoreQuickActions_ControlKernelTelemetrySettings ([suite](../../tests/foundation/unit.cpp)) |
| API-008 (C01) | `PocketOS::core_mode` | [header](../../src/pocketos/pocket_os.h) | Lifecycle, mode, invalidation, bounds; deleted copy operations excluded. | MAPPED: Release_CoreModesIdentityAndIPC ([suite](../../tests/foundation/unit.cpp)) |
| API-009 (C01) | `PocketOS::set_core_mode` | [header](../../src/pocketos/pocket_os.h) | Lifecycle, mode, invalidation, bounds; deleted copy operations excluded. | MAPPED: Release_CoreModesIdentityAndIPC ([suite](../../tests/foundation/unit.cpp)) |
| API-010 (C01) | `PocketOS::set_animations_enabled` | [header](../../src/pocketos/pocket_os.h) | Lifecycle, mode, invalidation, bounds; deleted copy operations excluded. | UNMAPPED |
| API-011 (C01) | `PocketOS::target_fps` | [header](../../src/pocketos/pocket_os.h) | Lifecycle, mode, invalidation, bounds; deleted copy operations excluded. | UNMAPPED |
| API-012 (C01) | `PocketOS::animations_enabled` | [header](../../src/pocketos/pocket_os.h) | Lifecycle, mode, invalidation, bounds; deleted copy operations excluded. | UNMAPPED |
| API-013 (C03) | `PocketOSValue::boolean` | [header](../../src/pocketos/app.h) | Typed values and string truncation. | UNMAPPED |
| API-014 (C03) | `PocketOSValue::integer` | [header](../../src/pocketos/app.h) | Typed values and string truncation. | UNMAPPED |
| API-015 (C03) | `PocketOSValue::real` | [header](../../src/pocketos/app.h) | Typed values and string truncation. | UNMAPPED |
| API-016 (C03) | `PocketOSValue::string` | [header](../../src/pocketos/app.h) | Typed values and string truncation. | UNMAPPED |
| API-017 (C05) | `pocket_os_target_capabilities` | [header](../../src/pocketos/app.h) | Required versus optional capabilities, version and catalogue capacity. | UNMAPPED |
| API-018 (C05) | `pocket_os_app_compatibility` | [header](../../src/pocketos/app.h) | Required versus optional capabilities, version and catalogue capacity. | UNMAPPED |
| API-019 (C05) | `pocket_os_default_apps` | [header](../../src/pocketos/app.h) | Required versus optional capabilities, version and catalogue capacity. | MAPPED: DefaultApps_ContainsAndRendersCompleteCatalogue ([suite](../../tests/foundation/unit.cpp)) |
| API-020 (C02) | `PocketOSAppContext::PocketOSAppContext` | [header](../../src/pocketos/app.h) | Typed read/write, fallback, missing key and context lifetime. | MAPPED: AppContext_ServiceTypesBoundsAndInstanceStrings ([suite](../../tests/foundation/unit.cpp)) |
| API-021 (C02) | `PocketOSAppContext::service_bool` | [header](../../src/pocketos/app.h) | Typed read/write, fallback, missing key and context lifetime. | MAPPED: AppContext_ServiceTypesBoundsAndInstanceStrings ([suite](../../tests/foundation/unit.cpp)) |
| API-022 (C02) | `PocketOSAppContext::service_int` | [header](../../src/pocketos/app.h) | Typed read/write, fallback, missing key and context lifetime. | MAPPED: AppContext_ServiceTypesBoundsAndInstanceStrings ([suite](../../tests/foundation/unit.cpp)) |
| API-023 (C02) | `PocketOSAppContext::service_float` | [header](../../src/pocketos/app.h) | Typed read/write, fallback, missing key and context lifetime. | MAPPED: AppContext_ServiceTypesBoundsAndInstanceStrings ([suite](../../tests/foundation/unit.cpp)) |
| API-024 (C02) | `PocketOSAppContext::service_string` | [header](../../src/pocketos/app.h) | Typed read/write, fallback, missing key and context lifetime. | MAPPED: AppContext_ServiceTypesBoundsAndInstanceStrings ([suite](../../tests/foundation/unit.cpp)) |
| API-025 (C02) | `PocketOSAppContext::service_set_bool` | [header](../../src/pocketos/app.h) | Typed read/write, fallback, missing key and context lifetime. | MAPPED: AppContext_ServiceTypesBoundsAndInstanceStrings ([suite](../../tests/foundation/unit.cpp)) |
| API-026 (C02) | `PocketOSAppContext::service_set_int` | [header](../../src/pocketos/app.h) | Typed read/write, fallback, missing key and context lifetime. | MAPPED: AppContext_ServiceTypesBoundsAndInstanceStrings ([suite](../../tests/foundation/unit.cpp)) |
| API-027 (C02) | `PocketOSAppContext::service_set_float` | [header](../../src/pocketos/app.h) | Typed read/write, fallback, missing key and context lifetime. | MAPPED: AppContext_ServiceTypesBoundsAndInstanceStrings ([suite](../../tests/foundation/unit.cpp)) |
| API-028 (C02) | `PocketOSAppContext::service_set_string` | [header](../../src/pocketos/app.h) | Typed read/write, fallback, missing key and context lifetime. | MAPPED: AppContext_ServiceTypesBoundsAndInstanceStrings ([suite](../../tests/foundation/unit.cpp)) |
| API-029 (C04) | `PocketOSAppContext::millis` | [header](../../src/pocketos/app.h) | Clock wrap and display/font metrics. | UNMAPPED |
| API-030 (C04) | `PocketOSAppContext::micros` | [header](../../src/pocketos/app.h) | Clock wrap and display/font metrics. | UNMAPPED |
| API-031 (C04) | `PocketOSAppContext::width` | [header](../../src/pocketos/app.h) | Clock wrap and display/font metrics. | UNMAPPED |
| API-032 (C04) | `PocketOSAppContext::height` | [header](../../src/pocketos/app.h) | Clock wrap and display/font metrics. | UNMAPPED |
| API-033 (C04) | `PocketOSAppContext::text_width` | [header](../../src/pocketos/app.h) | Clock wrap and display/font metrics. | UNMAPPED |
| API-034 (C04) | `PocketOSAppContext::text_height` | [header](../../src/pocketos/app.h) | Clock wrap and display/font metrics. | UNMAPPED |
| API-035 (C12) | `PocketOSAppContext::gui_page` | [header](../../src/pocketos/app.h) | Golden render, clipping, limits and events. | UNMAPPED |
| API-036 (C12) | `PocketOSAppContext::gui_panel` | [header](../../src/pocketos/app.h) | Golden render, clipping, limits and events. | UNMAPPED |
| API-037 (C12) | `PocketOSAppContext::gui_button` | [header](../../src/pocketos/app.h) | Golden render, clipping, limits and events. | UNMAPPED |
| API-038 (C12) | `PocketOSAppContext::gui_toggle` | [header](../../src/pocketos/app.h) | Golden render, clipping, limits and events. | UNMAPPED |
| API-039 (C12) | `PocketOSAppContext::gui_progress` | [header](../../src/pocketos/app.h) | Golden render, clipping, limits and events. | UNMAPPED |
| API-040 (C12) | `PocketOSAppContext::gui_metric` | [header](../../src/pocketos/app.h) | Golden render, clipping, limits and events. | UNMAPPED |
| API-041 (C12) | `PocketOSAppContext::gui_list_row` | [header](../../src/pocketos/app.h) | Golden render, clipping, limits and events. | UNMAPPED |
| API-042 (C12) | `PocketOSAppContext::gui_status_chip` | [header](../../src/pocketos/app.h) | Golden render, clipping, limits and events. | UNMAPPED |
| API-043 (C12) | `PocketOSAppContext::gui_sparkline` | [header](../../src/pocketos/app.h) | Golden render, clipping, limits and events. | UNMAPPED |
| API-044 (C12) | `PocketOSAppContext::gui_line_graph` | [header](../../src/pocketos/app.h) | Golden render, clipping, limits and events. | UNMAPPED |
| API-045 (C12) | `PocketOSAppContext::gui_gauge` | [header](../../src/pocketos/app.h) | Golden render, clipping, limits and events. | UNMAPPED |
| API-046 (C12) | `PocketOSAppContext::gui_list_begin` | [header](../../src/pocketos/app.h) | Golden render, clipping, limits and events. | MAPPED: AppContext_ListCallsAndEmptySelectionAreBounded ([suite](../../tests/foundation/unit.cpp)) |
| API-047 (C12) | `PocketOSAppContext::gui_list_item` | [header](../../src/pocketos/app.h) | Golden render, clipping, limits and events. | MAPPED: AppContext_ListCallsAndEmptySelectionAreBounded ([suite](../../tests/foundation/unit.cpp)) |
| API-048 (C12) | `PocketOSAppContext::gui_list_end` | [header](../../src/pocketos/app.h) | Golden render, clipping, limits and events. | MAPPED: AppContext_ListCallsAndEmptySelectionAreBounded ([suite](../../tests/foundation/unit.cpp)) |
| API-049 (C12) | `PocketOSAppContext::gui_list_event` | [header](../../src/pocketos/app.h) | Golden render, clipping, limits and events. | MAPPED: AppContext_ListCallsAndEmptySelectionAreBounded; LauncherAndDiagnosticLists_KeepPerInstanceState ([suite](../../tests/foundation/unit.cpp)) |
| API-050 (C11) | `PocketOSAppContext::clear` | [header](../../src/pocketos/app.h) | Exact pixels, clipping, invalid dimensions, borrowed pointer lifetime and failed renderer. | UNMAPPED |
| API-051 (C11) | `PocketOSAppContext::pixel` | [header](../../src/pocketos/app.h) | Exact pixels, clipping, invalid dimensions, borrowed pointer lifetime and failed renderer. | UNMAPPED |
| API-052 (C11) | `PocketOSAppContext::line` | [header](../../src/pocketos/app.h) | Exact pixels, clipping, invalid dimensions, borrowed pointer lifetime and failed renderer. | UNMAPPED |
| API-053 (C11) | `PocketOSAppContext::rect` | [header](../../src/pocketos/app.h) | Exact pixels, clipping, invalid dimensions, borrowed pointer lifetime and failed renderer. | UNMAPPED |
| API-054 (C11) | `PocketOSAppContext::fill_rect` | [header](../../src/pocketos/app.h) | Exact pixels, clipping, invalid dimensions, borrowed pointer lifetime and failed renderer. | UNMAPPED |
| API-055 (C11) | `PocketOSAppContext::circle` | [header](../../src/pocketos/app.h) | Exact pixels, clipping, invalid dimensions, borrowed pointer lifetime and failed renderer. | UNMAPPED |
| API-056 (C11) | `PocketOSAppContext::fill_circle` | [header](../../src/pocketos/app.h) | Exact pixels, clipping, invalid dimensions, borrowed pointer lifetime and failed renderer. | UNMAPPED |
| API-057 (C11) | `PocketOSAppContext::triangle` | [header](../../src/pocketos/app.h) | Exact pixels, clipping, invalid dimensions, borrowed pointer lifetime and failed renderer. | UNMAPPED |
| API-058 (C11) | `PocketOSAppContext::fill_triangle` | [header](../../src/pocketos/app.h) | Exact pixels, clipping, invalid dimensions, borrowed pointer lifetime and failed renderer. | UNMAPPED |
| API-059 (C11) | `PocketOSAppContext::text` | [header](../../src/pocketos/app.h) | Exact pixels, clipping, invalid dimensions, borrowed pointer lifetime and failed renderer. | UNMAPPED |
| API-060 (C11) | `PocketOSAppContext::center_text` | [header](../../src/pocketos/app.h) | Exact pixels, clipping, invalid dimensions, borrowed pointer lifetime and failed renderer. | UNMAPPED |
| API-061 (C11) | `PocketOSAppContext::draw_icon_chip` | [header](../../src/pocketos/app.h) | Exact pixels, clipping, invalid dimensions, borrowed pointer lifetime and failed renderer. | UNMAPPED |
| API-062 (C11) | `PocketOSAppContext::draw_image` | [header](../../src/pocketos/app.h) | Exact pixels, clipping, invalid dimensions, borrowed pointer lifetime and failed renderer. | UNMAPPED |
| API-063 (C11) | `PocketOSAppContext::draw_image_scaled` | [header](../../src/pocketos/app.h) | Exact pixels, clipping, invalid dimensions, borrowed pointer lifetime and failed renderer. | UNMAPPED |
| API-064 (C11) | `PocketOSAppContext::draw_rgb565_frame` | [header](../../src/pocketos/app.h) | Exact pixels, clipping, invalid dimensions, borrowed pointer lifetime and failed renderer. | UNMAPPED |
| API-065 (C11) | `PocketOSAppContext::draw_sprite` | [header](../../src/pocketos/app.h) | Exact pixels, clipping, invalid dimensions, borrowed pointer lifetime and failed renderer. | UNMAPPED |
| API-066 (C11) | `PocketOSAppContext::rgb565` | [header](../../src/pocketos/app.h) | Exact pixels, clipping, invalid dimensions, borrowed pointer lifetime and failed renderer. | UNMAPPED |
| API-067 (C13) | `PocketOSAppContext::theme_color` | [header](../../src/pocketos/app.h) | Lifecycle, notification, animation capacity, sound and missing app. | UNMAPPED |
| API-068 (C13) | `PocketOSAppContext::beep` | [header](../../src/pocketos/app.h) | Lifecycle, notification, animation capacity, sound and missing app. | UNMAPPED |
| API-069 (C13) | `PocketOSAppContext::alert` | [header](../../src/pocketos/app.h) | Lifecycle, notification, animation capacity, sound and missing app. | UNMAPPED |
| API-070 (C13) | `PocketOSAppContext::animate` | [header](../../src/pocketos/app.h) | Lifecycle, notification, animation capacity, sound and missing app. | UNMAPPED |
| API-071 (C13) | `PocketOSAppContext::launch_app` | [header](../../src/pocketos/app.h) | Lifecycle, notification, animation capacity, sound and missing app. | UNMAPPED |
| API-072 (C13) | `PocketOSAppContext::restart` | [header](../../src/pocketos/app.h) | Lifecycle, notification, animation capacity, sound and missing app. | UNMAPPED |
| API-073 (C13) | `PocketOSAppContext::target_fps` | [header](../../src/pocketos/app.h) | Lifecycle, notification, animation capacity, sound and missing app. | UNMAPPED |
| API-074 (C13) | `PocketOSAppContext::set_target_fps` | [header](../../src/pocketos/app.h) | Lifecycle, notification, animation capacity, sound and missing app. | UNMAPPED |
| API-075 (C13) | `PocketOSAppContext::core_mode` | [header](../../src/pocketos/app.h) | Lifecycle, notification, animation capacity, sound and missing app. | UNMAPPED |
| API-076 (C13) | `PocketOSAppContext::set_core_mode` | [header](../../src/pocketos/app.h) | Lifecycle, notification, animation capacity, sound and missing app. | UNMAPPED |
| API-077 (C13) | `PocketOSAppContext::animations_enabled` | [header](../../src/pocketos/app.h) | Lifecycle, notification, animation capacity, sound and missing app. | UNMAPPED |
| API-078 (C13) | `PocketOSAppContext::set_animations_enabled` | [header](../../src/pocketos/app.h) | Lifecycle, notification, animation capacity, sound and missing app. | UNMAPPED |
| API-079 (C13) | `PocketOSAppContext::invalidate` | [header](../../src/pocketos/app.h) | Lifecycle, notification, animation capacity, sound and missing app. | UNMAPPED |
| API-080 (C08) | `PocketOSAppContext::http_request` | [header](../../src/pocketos/app.h) | Permissions, buffer limits, unsupported backend, IPC ordering and private memory. | UNMAPPED |
| API-081 (C08) | `PocketOSAppContext::http_get` | [header](../../src/pocketos/app.h) | Permissions, buffer limits, unsupported backend, IPC ordering and private memory. | UNMAPPED |
| API-082 (C08) | `PocketOSAppContext::read_file` | [header](../../src/pocketos/app.h) | Permissions, buffer limits, unsupported backend, IPC ordering and private memory. | MAPPED: Bounds_StorageAndHTTPRespectExactCallerCapacity ([suite](../../tests/foundation/unit.cpp)) |
| API-083 (C08) | `PocketOSAppContext::write_file` | [header](../../src/pocketos/app.h) | Permissions, buffer limits, unsupported backend, IPC ordering and private memory. | UNMAPPED |
| API-084 (C08) | `PocketOSAppContext::publish` | [header](../../src/pocketos/app.h) | Permissions, buffer limits, unsupported backend, IPC ordering and private memory. | MAPPED: Bounds_IPCPrivateMemoryStringsAndRingWrap; EventDemoApps_KeepCountersAndCursorPerInstance ([suite](../../tests/foundation/unit.cpp)) |
| API-085 (C08) | `PocketOSAppContext::read_message` | [header](../../src/pocketos/app.h) | Permissions, buffer limits, unsupported backend, IPC ordering and private memory. | MAPPED: Bounds_IPCPrivateMemoryStringsAndRingWrap; IPC_SequenceWrapIsBounded (Core); EventDemoApps_KeepCountersAndCursorPerInstance ([suite](../../tests/foundation/unit.cpp)) |
| API-086 (C08) | `PocketOSAppContext::private_memory` | [header](../../src/pocketos/app.h) | Permissions, buffer limits, unsupported backend, IPC ordering and private memory. | MAPPED: Bounds_IPCPrivateMemoryStringsAndRingWrap; LauncherAndDiagnosticLists_KeepPerInstanceState; EventDemoApps_KeepCountersAndCursorPerInstance; DiagnosticApps_IsolateScanCalibrationAndThemePicker ([suite](../../tests/foundation/unit.cpp)) |
| API-087 (C08) | `PocketOSAppContext::private_memory_capacity` | [header](../../src/pocketos/app.h) | Permissions, buffer limits, unsupported backend, IPC ordering and private memory. | MAPPED: LauncherAndDiagnosticLists_KeepPerInstanceState ([suite](../../tests/foundation/unit.cpp)) |
| API-088 (C09) | `PocketOSAppContext::console_execute` | [header](../../src/pocketos/app.h) | Grammar, malformed input, bounded history, restricted package. | UNMAPPED |
| API-089 (C09) | `PocketOSAppContext::console_execute_script` | [header](../../src/pocketos/app.h) | Grammar, malformed input, bounded history, restricted package. | UNMAPPED |
| API-090 (C09) | `PocketOSAppContext::run_package` | [header](../../src/pocketos/app.h) | Grammar, malformed input, bounded history, restricted package. | UNMAPPED |
| API-091 (C09) | `PocketOSAppContext::console_write` | [header](../../src/pocketos/app.h) | Grammar, malformed input, bounded history, restricted package. | UNMAPPED |
| API-092 (C09) | `PocketOSAppContext::console_output_count` | [header](../../src/pocketos/app.h) | Grammar, malformed input, bounded history, restricted package. | UNMAPPED |
| API-093 (C09) | `PocketOSAppContext::console_output_line` | [header](../../src/pocketos/app.h) | Grammar, malformed input, bounded history, restricted package. | UNMAPPED |
| API-094 (C09) | `PocketOSAppContext::console_input` | [header](../../src/pocketos/app.h) | Grammar, malformed input, bounded history, restricted package. | UNMAPPED |
| API-095 (C09) | `PocketOSAppContext::console_clear` | [header](../../src/pocketos/app.h) | Grammar, malformed input, bounded history, restricted package. | UNMAPPED |
| API-096 (C09) | `pocket_os_version` | [header](../../src/pocketos/console.h) | Command enumeration per profile, syntax, capacity and package rules. | UNMAPPED |
| API-097 (C09) | `pocket_os_console_command_count` | [header](../../src/pocketos/console.h) | Command enumeration per profile, syntax, capacity and package rules. | UNMAPPED |
| API-098 (C09) | `pocket_os_console_command` | [header](../../src/pocketos/console.h) | Command enumeration per profile, syntax, capacity and package rules. | UNMAPPED |
| API-099 (C09) | `pocket_os_console_execute` | [header](../../src/pocketos/console.h) | Command enumeration per profile, syntax, capacity and package rules. | UNMAPPED |
| API-100 (C09) | `pocket_os_console_execute_script` | [header](../../src/pocketos/console.h) | Command enumeration per profile, syntax, capacity and package rules. | UNMAPPED |
| API-101 (C09) | `pocket_os_console_execute_package` | [header](../../src/pocketos/console.h) | Command enumeration per profile, syntax, capacity and package rules. | UNMAPPED |
| API-102 (C09) | `pocket_os_console_write` | [header](../../src/pocketos/console.h) | Command enumeration per profile, syntax, capacity and package rules. | UNMAPPED |
| API-103 (C09) | `pocket_os_console_clear` | [header](../../src/pocketos/console.h) | Command enumeration per profile, syntax, capacity and package rules. | UNMAPPED |
| API-104 (C09) | `pocket_os_console_output_count` | [header](../../src/pocketos/console.h) | Command enumeration per profile, syntax, capacity and package rules. | UNMAPPED |
| API-105 (C09) | `pocket_os_console_output_line` | [header](../../src/pocketos/console.h) | Command enumeration per profile, syntax, capacity and package rules. | UNMAPPED |
| API-106 (C09) | `pocket_os_console_input` | [header](../../src/pocketos/console.h) | Command enumeration per profile, syntax, capacity and package rules. | UNMAPPED |
| API-107 (C12) | `PocketGUIRect::contains` | [header](../../src/pocketos/gui.h) | Edges and invalid extents. | UNMAPPED |
| API-108 (C12) | `PocketGUIObject::PocketGUIObject` | [header](../../src/pocketos/gui.h) | Visibility, bounds and virtual dispatch. | UNMAPPED |
| API-109 (C12) | `PocketGUIObject::~PocketGUIObject` | [header](../../src/pocketos/gui.h) | Visibility, bounds and virtual dispatch. | UNMAPPED |
| API-110 (C12) | `PocketGUIObject::render` | [header](../../src/pocketos/gui.h) | Visibility, bounds and virtual dispatch. | UNMAPPED |
| API-111 (C12) | `PocketGUIObject::event` | [header](../../src/pocketos/gui.h) | Visibility, bounds and virtual dispatch. | UNMAPPED |
| API-112 (C12) | `PocketGUIObject::set_bounds` | [header](../../src/pocketos/gui.h) | Visibility, bounds and virtual dispatch. | UNMAPPED |
| API-113 (C12) | `PocketGUIObject::bounds` | [header](../../src/pocketos/gui.h) | Visibility, bounds and virtual dispatch. | UNMAPPED |
| API-114 (C12) | `PocketGUIObject::set_visible` | [header](../../src/pocketos/gui.h) | Visibility, bounds and virtual dispatch. | UNMAPPED |
| API-115 (C12) | `PocketGUIObject::visible` | [header](../../src/pocketos/gui.h) | Visibility, bounds and virtual dispatch. | UNMAPPED |
| API-116 (C12) | `PocketGUIContainer::PocketGUIContainer` | [header](../../src/pocketos/gui.h) | 12 children, alignment, routing and lifetime. | UNMAPPED |
| API-117 (C12) | `PocketGUIContainer::add_child` | [header](../../src/pocketos/gui.h) | 12 children, alignment, routing and lifetime. | UNMAPPED |
| API-118 (C12) | `PocketGUIContainer::layout` | [header](../../src/pocketos/gui.h) | 12 children, alignment, routing and lifetime. | UNMAPPED |
| API-119 (C12) | `PocketGUIContainer::render` | [header](../../src/pocketos/gui.h) | 12 children, alignment, routing and lifetime. | UNMAPPED |
| API-120 (C12) | `PocketGUIContainer::event` | [header](../../src/pocketos/gui.h) | 12 children, alignment, routing and lifetime. | UNMAPPED |
| API-121 (C12) | `PocketGUIContainer::child_count` | [header](../../src/pocketos/gui.h) | 12 children, alignment, routing and lifetime. | UNMAPPED |
| API-122 (C12) | `PocketGUILabel::PocketGUILabel` | [header](../../src/pocketos/gui.h) | Text lifetime, alignment, visibility. | UNMAPPED |
| API-123 (C12) | `PocketGUILabel::render` | [header](../../src/pocketos/gui.h) | Text lifetime, alignment, visibility. | UNMAPPED |
| API-124 (C12) | `PocketGUILabel::set_text` | [header](../../src/pocketos/gui.h) | Text lifetime, alignment, visibility. | UNMAPPED |
| API-125 (C12) | `PocketGUIButton::PocketGUIButton` | [header](../../src/pocketos/gui.h) | Selected state and callback. | UNMAPPED |
| API-126 (C12) | `PocketGUIButton::render` | [header](../../src/pocketos/gui.h) | Selected state and callback. | UNMAPPED |
| API-127 (C12) | `PocketGUIButton::event` | [header](../../src/pocketos/gui.h) | Selected state and callback. | UNMAPPED |
| API-128 (C12) | `PocketGUIButton::set_selected` | [header](../../src/pocketos/gui.h) | Selected state and callback. | UNMAPPED |
| API-129 (C12) | `PocketGUIToggle::PocketGUIToggle` | [header](../../src/pocketos/gui.h) | Toggle and callback. | UNMAPPED |
| API-130 (C12) | `PocketGUIToggle::render` | [header](../../src/pocketos/gui.h) | Toggle and callback. | UNMAPPED |
| API-131 (C12) | `PocketGUIToggle::event` | [header](../../src/pocketos/gui.h) | Toggle and callback. | UNMAPPED |
| API-132 (C12) | `PocketGUIToggle::value` | [header](../../src/pocketos/gui.h) | Toggle and callback. | UNMAPPED |
| API-133 (C12) | `PocketGUIChoice::PocketGUIChoice` | [header](../../src/pocketos/gui.h) | Zero/invalid selection and six-option bound. | UNMAPPED |
| API-134 (C12) | `PocketGUIChoice::render` | [header](../../src/pocketos/gui.h) | Zero/invalid selection and six-option bound. | UNMAPPED |
| API-135 (C12) | `PocketGUIChoice::event` | [header](../../src/pocketos/gui.h) | Zero/invalid selection and six-option bound. | UNMAPPED |
| API-136 (C12) | `PocketGUIChoice::selected` | [header](../../src/pocketos/gui.h) | Zero/invalid selection and six-option bound. | UNMAPPED |
| API-137 (C12) | `PocketGUISlider::PocketGUISlider` | [header](../../src/pocketos/gui.h) | Range, step and callback. | UNMAPPED |
| API-138 (C12) | `PocketGUISlider::render` | [header](../../src/pocketos/gui.h) | Range, step and callback. | UNMAPPED |
| API-139 (C12) | `PocketGUISlider::event` | [header](../../src/pocketos/gui.h) | Range, step and callback. | UNMAPPED |
| API-140 (C12) | `PocketGUISlider::value` | [header](../../src/pocketos/gui.h) | Range, step and callback. | UNMAPPED |
| API-141 (C14) | `pocket_os_text_style` | [header](../../src/pocketos/resource.h) | Exact resource metadata, invalid IDs and PCM format. | UNMAPPED |
| API-142 (C14) | `pocket_os_system_font` | [header](../../src/pocketos/resource.h) | Exact resource metadata, invalid IDs and PCM format. | UNMAPPED |
| API-143 (C14) | `pocket_os_system_font_scale` | [header](../../src/pocketos/resource.h) | Exact resource metadata, invalid IDs and PCM format. | UNMAPPED |
| API-144 (C14) | `pocket_os_icon` | [header](../../src/pocketos/resource.h) | Exact resource metadata, invalid IDs and PCM format. | UNMAPPED |
| API-145 (C14) | `pocket_os_driver_icon` | [header](../../src/pocketos/resource.h) | Exact resource metadata, invalid IDs and PCM format. | UNMAPPED |
| API-146 (C14) | `pocket_os_service_icon` | [header](../../src/pocketos/resource.h) | Exact resource metadata, invalid IDs and PCM format. | UNMAPPED |
| API-147 (C14) | `pocket_os_app_icon` | [header](../../src/pocketos/resource.h) | Exact resource metadata, invalid IDs and PCM format. | UNMAPPED |
| API-148 (C14) | `pocket_os_crown_image` | [header](../../src/pocketos/resource.h) | Exact resource metadata, invalid IDs and PCM format. | UNMAPPED |
| API-149 (C14) | `pocket_os_boot_sound` | [header](../../src/pocketos/resource.h) | Exact resource metadata, invalid IDs and PCM format. | UNMAPPED |
| API-150 (C16) | `pocketos::game::World::create` | [header](../../src/pocketos/game.h) | 32 entities, invalid entity, velocity, layers and clear. | UNMAPPED |
| API-151 (C16) | `pocketos::game::World::get` | [header](../../src/pocketos/game.h) | 32 entities, invalid entity, velocity, layers and clear. | UNMAPPED |
| API-152 (C16) | `pocketos::game::World::clear` | [header](../../src/pocketos/game.h) | 32 entities, invalid entity, velocity, layers and clear. | UNMAPPED |
| API-153 (C16) | `pocketos::game::World::update` | [header](../../src/pocketos/game.h) | 32 entities, invalid entity, velocity, layers and clear. | UNMAPPED |
| API-154 (C16) | `pocketos::game::World::render` | [header](../../src/pocketos/game.h) | 32 entities, invalid entity, velocity, layers and clear. | UNMAPPED |
| API-155 (C16) | `pocketos::game::overlaps` | [header](../../src/pocketos/game.h) | Collision boundaries and padding. | UNMAPPED |
| API-156 (C04) | `PocketOSPerformanceSuite::reset` | [header](../../src/pocketos/performance.h) | Case order, completion and invalid index. | UNMAPPED |
| API-157 (C04) | `PocketOSPerformanceSuite::run_next` | [header](../../src/pocketos/performance.h) | Case order, completion and invalid index. | UNMAPPED |
| API-158 (C04) | `PocketOSPerformanceSuite::finished` | [header](../../src/pocketos/performance.h) | Case order, completion and invalid index. | UNMAPPED |
| API-159 (C04) | `PocketOSPerformanceSuite::total_count` | [header](../../src/pocketos/performance.h) | Case order, completion and invalid index. | UNMAPPED |
| API-160 (C04) | `PocketOSPerformanceSuite::result_count` | [header](../../src/pocketos/performance.h) | Case order, completion and invalid index. | UNMAPPED |
| API-161 (C04) | `PocketOSPerformanceSuite::result` | [header](../../src/pocketos/performance.h) | Case order, completion and invalid index. | UNMAPPED |
| API-162 (C04) | `pocket_os_performance_format` | [header](../../src/pocketos/performance.h) | Output capacity and formatting. | UNMAPPED |
| API-163 (C15) | `pocket_os_version_at_least` | [header](../../src/pocketos/version.h) | Major/minor/patch ordering. | UNMAPPED |
| API-164 (Platform) | `PocketOSPlatform::reserve_memory` | [header](../../src/pocketos/platform.h) | Callback contract; null, unavailable and lifecycle. Test each independently. | UNMAPPED |
| API-165 (Platform) | `PocketOSPlatform::init` | [header](../../src/pocketos/platform.h) | Callback contract; null, unavailable and lifecycle. Test each independently. | UNMAPPED |
| API-166 (Platform) | `PocketOSPlatform::shutdown` | [header](../../src/pocketos/platform.h) | Callback contract; null, unavailable and lifecycle. Test each independently. | UNMAPPED |
| API-167 (Platform) | `PocketOSPlatform::update` | [header](../../src/pocketos/platform.h) | Callback contract; null, unavailable and lifecycle. Test each independently. | UNMAPPED |
| API-168 (Platform) | `PocketOSPlatform::millis` | [header](../../src/pocketos/platform.h) | Callback contract; null, unavailable and lifecycle. Test each independently. | UNMAPPED |
| API-169 (Platform) | `PocketOSPlatform::micros` | [header](../../src/pocketos/platform.h) | Callback contract; null, unavailable and lifecycle. Test each independently. | UNMAPPED |
| API-170 (Platform) | `PocketOSPlatform::delay_ms` | [header](../../src/pocketos/platform.h) | Callback contract; null, unavailable and lifecycle. Test each independently. | UNMAPPED |
| API-171 (Platform) | `PocketOSPlatform::video_framebuffer` | [header](../../src/pocketos/platform.h) | Callback contract; null, unavailable and lifecycle. Test each independently. | UNMAPPED |
| API-172 (Platform) | `PocketOSPlatform::video_blit_rgb565` | [header](../../src/pocketos/platform.h) | Callback contract; null, unavailable and lifecycle. Test each independently. | UNMAPPED |
| API-173 (Platform) | `PocketOSPlatform::video_brightness` | [header](../../src/pocketos/platform.h) | Callback contract; null, unavailable and lifecycle. Test each independently. | UNMAPPED |
| API-174 (Platform) | `PocketOSPlatform::video_orientation` | [header](../../src/pocketos/platform.h) | Callback contract; null, unavailable and lifecycle. Test each independently. | UNMAPPED |
| API-175 (Platform) | `PocketOSPlatform::console_framebuffer` | [header](../../src/pocketos/platform.h) | Callback contract; null, unavailable and lifecycle. Test each independently. | UNMAPPED |
| API-176 (Platform) | `PocketOSPlatform::console_blit_rgb565` | [header](../../src/pocketos/platform.h) | Callback contract; null, unavailable and lifecycle. Test each independently. | UNMAPPED |
| API-177 (Platform) | `PocketOSPlatform::console_write` | [header](../../src/pocketos/platform.h) | Callback contract; null, unavailable and lifecycle. Test each independently. | UNMAPPED |
| API-178 (Platform) | `PocketOSPlatform::virtual_keyboard` | [header](../../src/pocketos/platform.h) | Callback contract; null, unavailable and lifecycle. Test each independently. | UNMAPPED |
| API-179 (Platform) | `PocketOSPlatform::audio_tone` | [header](../../src/pocketos/platform.h) | Callback contract; null, unavailable and lifecycle. Test each independently. | UNMAPPED |
| API-180 (Platform) | `PocketOSPlatform::audio_play_pcm_s16` | [header](../../src/pocketos/platform.h) | Callback contract; null, unavailable and lifecycle. Test each independently. | UNMAPPED |
| API-181 (Platform) | `PocketOSPlatform::audio_volume` | [header](../../src/pocketos/platform.h) | Callback contract; null, unavailable and lifecycle. Test each independently. | UNMAPPED |
| API-182 (Platform) | `PocketOSPlatform::network_scan` | [header](../../src/pocketos/platform.h) | Callback contract; null, unavailable and lifecycle. Test each independently. | UNMAPPED |
| API-183 (Platform) | `PocketOSPlatform::network_http` | [header](../../src/pocketos/platform.h) | Callback contract; null, unavailable and lifecycle. Test each independently. | UNMAPPED |
| API-184 (Platform) | `PocketOSPlatform::storage_read` | [header](../../src/pocketos/platform.h) | Callback contract; null, unavailable and lifecycle. Test each independently. | MAPPED: Bounds_StorageAndHTTPRespectExactCallerCapacity; legacy_adapter.cpp ([suite](../../tests/foundation/unit.cpp)) |
| API-185 (Platform) | `PocketOSPlatform::storage_write` | [header](../../src/pocketos/platform.h) | Callback contract; null, unavailable and lifecycle. Test each independently. | UNMAPPED |
| API-186 (Platform) | `PocketOSPlatform::serial_write` | [header](../../src/pocketos/platform.h) | Callback contract; null, unavailable and lifecycle. Test each independently. | UNMAPPED |
| API-187 (Platform) | `PocketOSPlatform::restart` | [header](../../src/pocketos/platform.h) | Callback contract; null, unavailable and lifecycle. Test each independently. | UNMAPPED |
| API-188 (Platform) | `PocketOSPlatform::should_quit` | [header](../../src/pocketos/platform.h) | Callback contract; null, unavailable and lifecycle. Test each independently. | UNMAPPED |
| API-189 (Platform) | `pocket_os_platform_default` | [header](../../src/pocketos/platform.h) | Target factory behavior. | UNMAPPED |
| API-190 (Platform) | `pocket_os_platform_null` | [header](../../src/pocketos/platform.h) | Target factory behavior. | UNMAPPED |
| API-191 (C06) | `PocketOSAbiSystemApi::capabilities` | [header](../../src/abi/application.h) | ABI status, handle, length and capabilities. | UNMAPPED |
| API-192 (C06) | `PocketOSAbiSystemApi::millis` | [header](../../src/abi/application.h) | ABI status, handle, length and capabilities. | UNMAPPED |
| API-193 (C06) | `PocketOSAbiSystemApi::micros` | [header](../../src/abi/application.h) | ABI status, handle, length and capabilities. | UNMAPPED |
| API-194 (C06) | `PocketOSAbiSystemApi::width` | [header](../../src/abi/application.h) | ABI status, handle, length and capabilities. | UNMAPPED |
| API-195 (C06) | `PocketOSAbiSystemApi::height` | [header](../../src/abi/application.h) | ABI status, handle, length and capabilities. | UNMAPPED |
| API-196 (C06) | `PocketOSAbiSystemApi::invalidate` | [header](../../src/abi/application.h) | ABI status, handle, length and capabilities. | UNMAPPED |
| API-197 (C06) | `PocketOSAbiSystemApi::launch` | [header](../../src/abi/application.h) | ABI status, handle, length and capabilities. | UNMAPPED |
| API-198 (C06) | `PocketOSAbiServiceApi::get` | [header](../../src/abi/application.h) | Typed data, lengths, struct_size. | UNMAPPED |
| API-199 (C06) | `PocketOSAbiServiceApi::set` | [header](../../src/abi/application.h) | Typed data, lengths, struct_size. | UNMAPPED |
| API-200 (C06) | `PocketOSAbiGraphicsApi::clear` | [header](../../src/abi/application.h) | Geometry, status, buffer lengths. | UNMAPPED |
| API-201 (C06) | `PocketOSAbiGraphicsApi::pixel` | [header](../../src/abi/application.h) | Geometry, status, buffer lengths. | UNMAPPED |
| API-202 (C06) | `PocketOSAbiGraphicsApi::line` | [header](../../src/abi/application.h) | Geometry, status, buffer lengths. | UNMAPPED |
| API-203 (C06) | `PocketOSAbiGraphicsApi::rect` | [header](../../src/abi/application.h) | Geometry, status, buffer lengths. | UNMAPPED |
| API-204 (C06) | `PocketOSAbiGraphicsApi::circle` | [header](../../src/abi/application.h) | Geometry, status, buffer lengths. | UNMAPPED |
| API-205 (C06) | `PocketOSAbiGraphicsApi::text` | [header](../../src/abi/application.h) | Geometry, status, buffer lengths. | UNMAPPED |
| API-206 (C06) | `PocketOSAbiIoApi::http` | [header](../../src/abi/application.h) | Permission, buffers and status. | MAPPED: ABI_HandlesKeepIdentityAndInstance (permission denial) ([suite](../../tests/foundation/unit.cpp)) |
| API-207 (C06) | `PocketOSAbiIoApi::storage_read` | [header](../../src/abi/application.h) | Permission, buffers and status. | UNMAPPED |
| API-208 (C06) | `PocketOSAbiIoApi::storage_write` | [header](../../src/abi/application.h) | Permission, buffers and status. | UNMAPPED |
| API-209 (C06) | `PocketOSAbiIoApi::publish` | [header](../../src/abi/application.h) | Permission, buffers and status. | MAPPED: ABI_HandlesKeepIdentityAndInstance (permission and instance identity) ([suite](../../tests/foundation/unit.cpp)) |
| API-210 (C06) | `PocketOSAbiIoApi::read_message` | [header](../../src/abi/application.h) | Permission, buffers and status. | MAPPED: ABI_HandlesKeepIdentityAndInstance (sender identity) ([suite](../../tests/foundation/unit.cpp)) |
| API-211 (C06) | `pocketos_application_abi_validate` | [header](../../src/abi/application.h) | Null, truncated, unsupported and valid table. | UNMAPPED |

## Explicit scope gaps

- The domain-object specification in contracts/PocketOS_OperatingSystemDomainObjects.h is a separate contract family; enumerate its public wrappers and map to implementation separately. Do not equate its declarations with implemented runtime APIs.
- Inventory application lifecycle/quick-action callbacks, GUI callbacks, platform test hooks, data layout and ownership, constants, capability masks, settings, freestanding runtime and console command grammar separately.
- Check generated/preprocessed variants and use a compiler-assisted cross-check before declaring completeness.
- The original RC1 test fixture uses on_repl_blit/on_repl_write and pocket_os_repl_* names; current platform.h and console.h expose console names. Original GTest platform implementation is absent from current source tree. Restore the adapter, mechanically migrate names, preserve assertions, then run tests; investigate semantic failures instead of weakening tests.
- Historical application ABI tests cover invalid/truncated versions and runtime bounds. Restore and expand to every ABI slot and valid/negative/boundary cases.
- No runtime change or new test execution in this commit.

Additional callable introduced in this sprint: `PocketOSAppContext::read_file_checked` / `PocketOSPlatform::storage_read_checked`. Evidence: TODO_CheckedStorageAndBackgroundReminder, TODO_AmbiguousReadFailureNeverOverwrites and [legacy adapter](../../tests/foundation/legacy_adapter.cpp). ABI service set rejection: Registry_RejectionsAreObservableAndDoNotTruncate.

Native optional storage additions (no external application table change):
`PocketOSAppContext::extended_private_memory`, `extended_private_memory_limit`
and `private_object<T>`. MAPPED: ExtendedPrivateMemory_BoundsAndIsolation,
ExtendedPrivateMemory_TypedLifecycleAndTypeMismatch,
ExtendedPrivateMemory_AllocationFailureAndNoEagerAllocation,
PerformanceApp_ReportsAndResetsPerInstance. See [subsystems](SUBSYSTEMS.md).
