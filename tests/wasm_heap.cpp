#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstdio>

extern "C" void* pocket_test_malloc(size_t);
extern "C" void pocket_test_free(void*);
extern "C" int pocket_heap_test();

int main() {
    constexpr size_t total=64*1024;
    assert(pocket_heap_test()==1); // completely cold heap
    auto* a=static_cast<uint8_t*>(pocket_test_malloc(4096));
    auto* gap=static_cast<uint8_t*>(pocket_test_malloc(512));
    auto* b=static_cast<uint8_t*>(pocket_test_malloc(8192));
    assert(a&&gap&&b);
    for(size_t i=0;i<4096;++i)a[i]=uint8_t(i*3);
    for(size_t i=0;i<8192;++i)b[i]=uint8_t(i*7+1);
    pocket_test_free(gap); // create a small hole before the second live block
    assert(pocket_heap_test()==1);
    for(size_t i=0;i<4096;++i)assert(a[i]==uint8_t(i*3));
    for(size_t i=0;i<8192;++i)assert(b[i]==uint8_t(i*7+1));
    pocket_test_free(a);pocket_test_free(b);
    void* all=pocket_test_malloc(total);
    assert(all&&pocket_test_malloc(1)==nullptr);
    pocket_test_free(all);
    assert(pocket_heap_test()==1);
    std::puts("WASM bounded heap: cold, live fragmented, payload guards, exhaustion and reuse PASS");
}
