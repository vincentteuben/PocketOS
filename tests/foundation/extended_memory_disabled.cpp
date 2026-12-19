#include "pocketos/internal.h"
#include <cassert>
#include <cstdio>

namespace {
int constructed=0;
struct Probe {
    uint8_t bytes[1024]={};
    Probe(){++constructed;}
};
}
int main() {
    static_assert(PocketOSAppContext::extended_private_memory_limit()==0,
                  "test the heap-free target configuration");
    PocketOS os(PocketOSPlatform{});
    PocketOSApp app{};
    app.id[0]='A';
    os.state_->apps=&app;
    os.state_->app_count=1;
    PocketOSAppContext context(&os,"A");
    auto* legacy=static_cast<uint8_t*>(context.private_memory());
    assert(legacy&&legacy[0]==0&&legacy[255]==0);
    legacy[255]=0x5a;
    assert(context.private_memory(257)==nullptr);
    assert(context.extended_private_memory(1024)==nullptr);
    assert(context.private_object<Probe>()==nullptr);
    assert(constructed==0&&legacy[255]==0x5a);
    std::puts("Extended private memory: disabled target preserves legacy storage PASS");
}
