#include "pocketos/pocket_os.h"

#include <new>

namespace {

alignas(PocketOS) unsigned char OS_STORAGE[sizeof(PocketOS)] = {};

using Constructor = void (*)();
extern "C" Constructor __init_array_start[];
extern "C" Constructor __init_array_end[];

[[noreturn]] void halt() {
    for (;;) {
#if defined(__x86_64__) || defined(__i386__)
        __asm__ volatile("hlt");
#endif
    }
}

} // namespace

extern "C" [[noreturn]] void _start() {
    for (Constructor* constructor = __init_array_start;
         constructor != __init_array_end; ++constructor) {
        (*constructor)();
    }

    PocketOSPlatform platform = pocket_os_platform_default();
    auto* os = new (OS_STORAGE) PocketOS(platform);
    if (!os->init()) halt();
    for (;;) os->loop();
}
