#include "foundation/test.h"
#include "graphics_fixture.h"
#include "pocketos/internal.h"
#include "runtime/application_abi.h"
#include "runtime/vm_instance.h"
#include <memory>
#include <type_traits>
#include <vector>

namespace vm_instance_tests {
namespace {
using State = PocketOSVmInstanceState;
using Bytes = std::vector<uint8_t>;

// Real Core/ABI, a minimal manually-authored RGB565 fixture, no mock service
// success or hardware acceptance claims. Both guard pixels are independent.
struct Fixture {
    uint16_t storage[8] = {0xA55A, 0, 0, 0, 0, 0, 0, 0x5AA5};
    std::unique_ptr<PocketOS> os;
    Fixture() {
        PocketOSPlatform platform{};
        platform.user = this;
        platform.video_width = 3;
        platform.video_height = 2;
        platform.video_framebuffer = [](void* user, size_t* count) {
            *count = 6;
            return static_cast<Fixture*>(user)->storage + 1;
        };
        platform.millis = [](void*) { return uint32_t(123); };
        os = std::make_unique<PocketOS>(platform);
        EXPECT_TRUE(os->init());
        os->set_animations_enabled(false);
    }
    void expect_frame(const uint16_t (&expected)[6]) const {
        EXPECT_TRUE(graphics_test::matches_rgb565(storage+1, 6, 3, 2, 3, expected));
        EXPECT_EQ(storage[0], 0xA55A);
        EXPECT_EQ(storage[7], 0x5AA5);
    }
};

void append16(Bytes& bytes, uint16_t n) {
    bytes.push_back(static_cast<uint8_t>(n));
    bytes.push_back(static_cast<uint8_t>(n >> 8));
}
Bytes package(const Bytes& code, uint16_t memory = 512,
              uint16_t update = 0, uint16_t event = 0, uint16_t exit = 0) {
    Bytes p{'P','V','M','1'};
    append16(p,memory); append16(p,static_cast<uint16_t>(code.size()));
    append16(p,0); append16(p,update); append16(p,event); append16(p,exit);
    p.insert(p.end(),code.begin(),code.end());
    return p;
}
void registry(Bytes& code, uint8_t opcode, const char* service, const char* key) {
    code.push_back(opcode); append16(code,0);
    code.push_back(static_cast<uint8_t>(strlen(service)));
    code.push_back(static_cast<uint8_t>(strlen(key)));
    for (; *service; ++service) code.push_back(static_cast<uint8_t>(*service));
    for (; *key; ++key) code.push_back(static_cast<uint8_t>(*key));
}
uint32_t read32(const uint8_t* p) {
    return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
}
constexpr uint16_t red[] = {0xf800,0xf800,0xf800,0xf800,0xf800,0xf800};
constexpr uint16_t green[] = {0x07e0,0x07e0,0x07e0,0x07e0,0x07e0,0x07e0};
constexpr uint16_t blue[] = {0x001f,0x001f,0x001f,0x001f,0x001f,0x001f};
constexpr uint16_t white[] = {0xffff,0xffff,0xffff,0xffff,0xffff,0xffff};

// Native-only, narrow policy override. Calls still route through typed Core
// validation; trusting this callback does not bypass key or value validation.
bool volume_policy(void*, bool, const char* service, size_t sn, const char* key, size_t kn) {
    return sn==5 && kn==6 && memcmp(service,"AUDIO",sn)==0 && memcmp(key,"volume",kn)==0;
}
}

TEST(VmInstance_OwnedCodeAndRealGraphicsLifecycle) {
    static_assert(!std::is_copy_constructible<PocketOSVmInstance>::value, "ABI adapter has a stable address");
    static_assert(!std::is_move_constructible<PocketOSVmInstance>::value, "ABI adapter has a stable address");
    Fixture f;
    PocketOSVmInstance vm;
    {
        auto p = package({1,0x00,0xf8,0, 1,0xe0,0x07,0, 3,0,0,1,0x1f,0x00,0, 1,0xff,0xff,0},4,4,8,15);
        EXPECT_TRUE(vm.load(*f.os,"HELLO",p.data(),p.size()));
        // Caller can immediately mutate and destroy the download buffer.
        for (auto& b : p) b = 0xff;
    }
    EXPECT_EQ(vm.state(),State::Loaded);
    EXPECT_TRUE(pocket_os_runtime_valid(vm.instance()));
    EXPECT_EQ(vm.instance().backend,PocketOSAppBackend::PvmPackage);
    EXPECT_TRUE(vm.instance().definition == vm.vm().code);
    EXPECT_FALSE(vm.start()); // a different native app still owns the screen
    EXPECT_FALSE(vm.update());
    EXPECT_FALSE(vm.stop());
    EXPECT_TRUE(f.os->app_launch("HELLO"));
    auto host = vm.abi();
    auto& instance = vm.instance();
    EXPECT_TRUE(instance.init(instance,host));
    f.expect_frame(red);
    EXPECT_FALSE(vm.start());
    EXPECT_FALSE(vm.load(*f.os,"HELLO",nullptr,0)); // active package cannot be replaced
    EXPECT_TRUE(instance.tick(instance,host));
    f.expect_frame(green);
    PocketOSAbiEvent event{};
    EXPECT_FALSE(instance.event(instance,host,event)); // truncated ABI event
    f.expect_frame(green);
    event.struct_size=sizeof(event); event.x=-2;
    EXPECT_TRUE(instance.event(instance,host,event));
    EXPECT_EQ(vm.vm().memory[0],0xfeu);
    EXPECT_EQ(vm.vm().memory[1],0xffu);
    f.expect_frame(blue);
    instance.exit(instance,host);
    EXPECT_EQ(vm.state(),State::Exited);
    f.expect_frame(white);
    EXPECT_FALSE(vm.stop());
    EXPECT_FALSE(vm.update());
    EXPECT_FALSE(vm.event(event));
    EXPECT_FALSE(vm.start());
    f.expect_frame(white);
}

TEST(VmInstance_IdentityAndDescriptorCannotBeSubstituted) {
    Fixture f;
    Fixture other;
    PocketOSVmInstance vm;
    auto p = package({1,0,0xf8,0});
    EXPECT_FALSE(vm.load(*f.os,nullptr,p.data(),p.size()));
    EXPECT_FALSE(vm.load(*f.os,"DOESNOTEXIST",p.data(),p.size()));
    EXPECT_EQ(vm.vm().host_status,POCKETOS_ABI_PERMISSION_DENIED);
    EXPECT_FALSE(pocket_os_runtime_valid(vm.instance()));
    EXPECT_TRUE(vm.load(*f.os,"HELLO",p.data(),p.size()));
    EXPECT_TRUE(f.os->app_launch("HELLO"));
    auto host = vm.abi();
    auto& i = vm.instance();
    auto wrong = pocket_os_application_abi(*f.os,"LAUNCHER");
    auto different_os = pocket_os_application_abi(*other.os,"HELLO");
    auto copied = i;
    EXPECT_FALSE(i.init(i,wrong));
    EXPECT_FALSE(i.init(i,different_os));
    EXPECT_FALSE(copied.init(copied,host));
    auto fake = host;
    auto graphics = *host.graphics;
    fake.graphics=&graphics;
    EXPECT_FALSE(i.init(i,fake));
    EXPECT_EQ(vm.state(),State::Loaded);
    EXPECT_TRUE(i.init(i,host));
    f.expect_frame(red);
    EXPECT_TRUE(f.os->app_launch("LAUNCHER"));
    EXPECT_FALSE(vm.update());
    // Native owner must stop before switching. Without ownership, even Exit
    // is rejected; it cannot clear/draw over another app's frame.
    EXPECT_FALSE(vm.stop());
    EXPECT_TRUE(f.os->app_launch("HELLO"));
    EXPECT_TRUE(vm.stop());
    EXPECT_FALSE(vm.load(*f.os,"HELLO",nullptr,0));
    EXPECT_EQ(vm.state(),State::Faulted);
    EXPECT_FALSE(pocket_os_runtime_valid(vm.instance()));
    EXPECT_FALSE(vm.start());
}

TEST(VmInstance_RealCoreRegistryDefaultAndExplicitPolicy) {
    Fixture f;
    EXPECT_TRUE(f.os->app_launch("HELLO"));
    PocketOSVmInstance vm;
    Bytes code;
    registry(code,4,"AUDIO","volume"); code.push_back(0);
    auto p=package(code);
    EXPECT_TRUE(vm.load(*f.os,"HELLO",p.data(),p.size()));
    EXPECT_TRUE(vm.start());
    EXPECT_EQ(read32(vm.vm().memory),POCKETOS_ABI_VALUE_INT);
    EXPECT_EQ(read32(vm.vm().memory+4),70u);
    EXPECT_TRUE(vm.stop());

    code.clear(); registry(code,4,"SYSINFO","current_app"); code.push_back(0);
    p=package(code);
    EXPECT_TRUE(vm.load(*f.os,"HELLO",p.data(),p.size()));
    EXPECT_FALSE(vm.start());
    EXPECT_EQ(vm.state(),State::Faulted);
    EXPECT_EQ(vm.vm().host_status,POCKETOS_ABI_PERMISSION_DENIED);
    EXPECT_FALSE(vm.update()); // sticky fault: no more lifecycle bytecode
    EXPECT_FALSE(vm.stop());

    code={6,0,0,POCKETOS_ABI_VALUE_INT,75,0,0,0};
    registry(code,5,"AUDIO","volume"); code.push_back(0);
    p=package(code);
    EXPECT_TRUE(vm.load(*f.os,"HELLO",p.data(),p.size()));
    EXPECT_FALSE(vm.start());
    EXPECT_EQ(vm.vm().host_status,POCKETOS_ABI_PERMISSION_DENIED);
    PocketOSValue volume{};
    EXPECT_TRUE(f.os->app_service_get("AUDIO","volume",volume)); EXPECT_EQ(volume.i,70);

    EXPECT_TRUE(vm.load(*f.os,"HELLO",p.data(),p.size(),volume_policy));
    EXPECT_TRUE(vm.start());
    EXPECT_TRUE(vm.stop());
    EXPECT_TRUE(f.os->app_service_get("AUDIO","volume",volume)); EXPECT_EQ(volume.i,75);
    code[4]=101; p=package(code);
    EXPECT_TRUE(vm.load(*f.os,"HELLO",p.data(),p.size(),volume_policy));
    EXPECT_FALSE(vm.start());
    EXPECT_EQ(vm.vm().host_status,POCKETOS_ABI_BACKEND_FAILURE);
    EXPECT_TRUE(f.os->app_service_get("AUDIO","volume",volume)); EXPECT_EQ(volume.i,75);
}

TEST(VmInstance_BudgetFaultDoesNotRunExit) {
    Fixture f;
    EXPECT_TRUE(f.os->app_launch("HELLO"));
    PocketOSVmInstance vm;
    auto p=package({1,0,0xf8,0, 0x0c,4,0, 1,0xff,0xff,0},4,4,4,7);
    EXPECT_TRUE(vm.load(*f.os,"HELLO",p.data(),p.size()));
    EXPECT_TRUE(vm.start());
    f.expect_frame(red);
    EXPECT_FALSE(vm.update());
    EXPECT_EQ(vm.state(),State::Faulted);
    EXPECT_EQ(vm.vm().status,PocketOSVmStatus::BudgetExceeded);
    EXPECT_FALSE(vm.stop());
    f.expect_frame(red);
}

} // namespace vm_instance_tests

#ifndef POCKETOS_VM_INSTANCE_EMBEDDED_TESTS
int main() { return run_tests(); }
#endif
