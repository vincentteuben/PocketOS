#include "test.h"
#include "fixture.h"
#include "pocketos/gui.h"

namespace {

class BoundaryProbe final : public pocketos::PocketGUIObject {
public:
    BoundaryProbe(): PocketGUIObject({0, 0, 1, 1}) {}
    void render(PocketOSAppContext&) override {}
};

int bounded_http(void*, const char*, const char*, const char*, char* output,
                 size_t capacity) {
    for (size_t i = 0; i < capacity; ++i) output[i] = 'H';
    return 200;
}

bool bounded_storage_read(void*, const char*, void* output, size_t capacity,
                          size_t* size) {
    memset(output, 0xA5, capacity);
    if (size) *size = capacity;
    return true;
}

} // namespace

TEST(AppContract_CompatibilityAndManifestSemantics) {
    PocketOSAppManifest manifest = {
        "Probe", POCKETOS_VERSION, POCKETOS_VERSION,
        PocketOSCapabilityVideo | PocketOSCapabilityTouch,
        PocketOSCapabilityAudioOut,
    };
    EXPECT_TRUE(pocket_os_app_compatibility(
        manifest, PocketOSCapabilityVideo | PocketOSCapabilityTouch |
                  PocketOSCapabilityButtons) ==
        PocketOSAppCompatibility::Compatible);
    EXPECT_TRUE(pocket_os_app_compatibility(
        manifest, PocketOSCapabilityVideo | PocketOSCapabilityTouch) ==
        PocketOSAppCompatibility::Compatible);
    EXPECT_TRUE(pocket_os_app_compatibility(manifest, PocketOSCapabilityVideo) ==
        PocketOSAppCompatibility::MissingRequiredCapability);
    manifest.required_capabilities = PocketOSCapabilityVideo;
    manifest.minimum_os_version = {POCKETOS_VERSION_MAJOR + 1, 0, 0};
    EXPECT_TRUE(pocket_os_app_compatibility(manifest, PocketOSCapabilityVideo) ==
        PocketOSAppCompatibility::MinimumOSVersionTooHigh);

    size_t count = 0;
    PocketOSApp* apps = pocket_os_default_apps(count);
    EXPECT_TRUE(count <= POCKETOS_MAX_APPS);
    for (size_t i = 0; i < count; ++i) {
        EXPECT_TRUE(apps[i].manifest.display_name != nullptr);
        EXPECT_TRUE(pocket_os_app_compatibility(apps[i].manifest) ==
                    PocketOSAppCompatibility::Compatible);
    }
    TestPlatformState platform;
    auto os = make_os(platform);
    EXPECT_TRUE(os->state_->driver_count <= POCKETOS_DRIVER_CAPACITY);
    EXPECT_TRUE(os->state_->service_count <= POCKETOS_SERVICE_CAPACITY);
}

TEST(PosPackage_EnforcesBoundedGraphicsOnlyTrustModel) {
    TestPlatformState platform;
    auto os = make_os(platform);
    const char valid[] = "# package\ngfx reset\ngui label -1 4 small #ffff \"OK\"\n";
    EXPECT_TRUE(pocket_os_repl_execute_package(*os, valid, sizeof(valid) - 1));
    const char privileged[] = "core fps 60\n";
    EXPECT_FALSE(pocket_os_repl_execute_package(
        *os, privileged, sizeof(privileged) - 1));
    const char malformed[] = "gui label \"unterminated\n";
    EXPECT_FALSE(pocket_os_repl_execute_package(
        *os, malformed, sizeof(malformed) - 1));
    char long_line[POCKETOS_REPL_LINE_BYTES + 8];
    memset(long_line, 'x', sizeof(long_line));
    memcpy(long_line, "gfx ", 4);
    EXPECT_FALSE(pocket_os_repl_execute_package(*os, long_line,
                                                sizeof(long_line)));
    char oversized[POCKETOS_POS_MAX_BYTES + 1] = {};
    EXPECT_FALSE(pocket_os_repl_execute_package(*os, oversized,
                                                sizeof(oversized)));
    char exact[POCKETOS_POS_MAX_BYTES];
    for (size_t i = 0; i < sizeof(exact); i += 2) {
        exact[i] = '#';
        exact[i + 1] = '\n';
    }
    EXPECT_TRUE(pocket_os_repl_execute_package(*os, exact, sizeof(exact)));
}

TEST(Bounds_GUIAnimationsHistoryAndButtonsReachExactMaximum) {
    TestPlatformState platform;
    auto os = make_os(platform);
    PocketOSAppContext context(os.get(), "VIDEO");

    pocketos::PocketGUIContainer container;
    BoundaryProbe children[pocketos::PocketGUIContainer::MAX_CHILDREN + 1];
    for (int i = 0; i < pocketos::PocketGUIContainer::MAX_CHILDREN; ++i)
        EXPECT_TRUE(container.add_child(children[i]));
    EXPECT_FALSE(container.add_child(
        children[pocketos::PocketGUIContainer::MAX_CHILDREN]));

    constexpr const char* options[] = {
        "0", "1", "2", "3", "4", "5", "must be ignored"
    };
    pocketos::PocketGUIChoice choice({0, 0, 140, 40}, options, 7, 0);
    PocketOSEvent choice_tap;
    choice_tap.type = PocketOSEventType::Tap;
    choice_tap.x = 139;
    choice_tap.y = 20;
    EXPECT_TRUE(choice.event(context, choice_tap));
    EXPECT_EQ(choice.selected(), pocketos::PocketGUIChoice::MAX_OPTIONS - 1);

    float properties[POCKETOS_ANIMATION_CAPACITY + 1] = {};
    for (size_t i = 0; i < POCKETOS_ANIMATION_CAPACITY; ++i)
        context.animate(properties[i], 1.0f, 1000);
    context.animate(properties[POCKETOS_ANIMATION_CAPACITY], 2.0f, 1000);
    EXPECT_EQ(static_cast<int>(properties[POCKETOS_ANIMATION_CAPACITY]), 2);

    for (size_t i = 0; i < POCKETOS_REPL_HISTORY_CAPACITY + 1; ++i) {
        memcpy(os->state_->hw.repl_text, "version", 7);
        os->state_->hw.repl_text_length = 7;
        os->state_->hw.repl_submit_count = 1;
        pocketos::update_repl(*os);
    }
    EXPECT_EQ(os->state_->repl_history_count,
              POCKETOS_REPL_HISTORY_CAPACITY);

    os->platform_.button_count = POCKETOS_MAX_BUTTONS;
    for (size_t i = 0; i < POCKETOS_MAX_BUTTONS; ++i)
        os->state_->hw.button_press_count[i] = 1;
    pocketos::DriverContext driver(os.get(), "INPUT");
    pocketos::driver_input_update(driver);
    pocketos::ServiceContext service(os.get(), "INPUT");
    pocketos::service_input_update(service);
    EXPECT_EQ(os->state_->service_registry.get_int("/INPUT/total_presses"),
              static_cast<int>(POCKETOS_MAX_BUTTONS));
}

TEST(Bounds_IPCPrivateMemoryStringsAndRingWrap) {
    TestPlatformState platform;
    auto os = make_os(platform);
    PocketOSAppContext sender(os.get(), "EVENTTX");
    PocketOSAppContext receiver(os.get(), "EVENTRX");
    EXPECT_TRUE(sender.private_memory(POCKETOS_PRIVATE_MEMORY_BYTES) != nullptr);
    EXPECT_EQ(sender.private_memory(POCKETOS_PRIVATE_MEMORY_BYTES + 1), nullptr);

    char payload[POCKETOS_IPC_PAYLOAD_BYTES * 2];
    memset(payload, 'P', sizeof(payload));
    payload[sizeof(payload) - 1] = 0;
    for (size_t i = 0; i < POCKETOS_IPC_MESSAGE_CAPACITY + 1; ++i)
        EXPECT_TRUE(sender.publish("EVENTRX", "boundary", payload));
    PocketOSIPCMessage message;
    EXPECT_TRUE(receiver.read_message(0, message));
    EXPECT_EQ(message.sequence, static_cast<uint32_t>(2));
    EXPECT_EQ(strlen(message.payload), POCKETOS_IPC_PAYLOAD_BYTES - 1);
    PocketOSAppContext long_id(os.get(),
        "THIS_APPLICATION_IDENTIFIER_IS_TOO_LONG");
    EXPECT_EQ(long_id.private_memory(), nullptr);
    EXPECT_FALSE(long_id.publish("EVENTRX", "boundary", "denied"));
    const PocketOSValue bounded = PocketOSValue::string(
        "This string is deliberately much longer than forty bytes");
    EXPECT_EQ(strlen(bounded.s), sizeof(bounded.s) - 1);
}

TEST(Bounds_StorageAndHTTPRespectExactCallerCapacity) {
    TestPlatformState hooks;
    PocketOSPlatform platform = make_platform(hooks);
    platform.network_http = bounded_http;
    platform.storage_read = bounded_storage_read;
    PocketOS os(platform);
    EXPECT_TRUE(os.init());
    PocketOSAppContext app(&os, "APPSTORE");
    char http[8] = {};
    EXPECT_EQ(app.http_get("http://example.invalid", http, sizeof(http)), 200);
    EXPECT_EQ(http[sizeof(http) - 1], 0);
    unsigned char storage[8] = {};
    size_t size = 0;
    EXPECT_TRUE(app.read_file("exact.bin", storage, sizeof(storage), size));
    EXPECT_EQ(size, sizeof(storage));
    EXPECT_EQ(storage[sizeof(storage) - 1], 0xA5);
}
