#include "test.h"
#include "abi/application.h"
#include "runtime/app_instance.h"

TEST(ApplicationABI_RejectsTruncatedAndUnsupportedVersions) {
    PocketOSApplicationAbi abi{};
    EXPECT_EQ(pocketos_application_abi_validate(nullptr), POCKETOS_ABI_INVALID_ARGUMENT);
    EXPECT_EQ(pocketos_application_abi_validate(&abi), POCKETOS_ABI_INVALID_ARGUMENT);
    abi.struct_size = sizeof(abi);
    abi.version = POCKETOS_APP_ABI_VERSION + 1;
    EXPECT_EQ(pocketos_application_abi_validate(&abi), POCKETOS_ABI_UNSUPPORTED_VERSION);
}

static bool runtime_tick(PocketOSAppInstance&, PocketOSApplicationAbi&) { return true; }

TEST(ApplicationRuntime_ValidatesBackendBounds) {
    const char package[] = "POS1\nEND\n";
    PocketOSAppInstance app{};
    app.backend = PocketOSAppBackend::PosPackage;
    app.definition = package;
    app.definition_size = sizeof(package) - 1;
    app.tick = runtime_tick;
    EXPECT_TRUE(pocket_os_runtime_valid(app));
    app.definition_size = 769;
    EXPECT_FALSE(pocket_os_runtime_valid(app));
    app.struct_size = 1;
    EXPECT_FALSE(pocket_os_runtime_valid(app));
}
