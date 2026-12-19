#include <stddef.h>
#include <stdint.h>

// Single-threaded bounded guest heap. 16-byte alignment, first-fit contiguous
// spans; metadata is separate from application bytes. No host allocation.
namespace {
constexpr size_t Block=16, Count=4096;
alignas(16) unsigned char heap[Block*Count];
uint16_t spans[Count];
constexpr uint16_t Tail=0xffff;
}
extern "C" void* malloc(size_t n) {
    if(!n) n=1;
    if(n>sizeof(heap)) return nullptr;
    const size_t need=(n+Block-1)/Block;
    size_t run=0;
    for(size_t i=0;i<Count;++i) {
        run=spans[i]?0:run+1;
        if(run==need) {
            const size_t first=i+1-need;
            spans[first]=static_cast<uint16_t>(need);
            for(size_t j=first+1;j<=i;++j) spans[j]=Tail;
            return heap+first*Block;
        }
    }
    return nullptr;
}
extern "C" void free(void* ptr) {
    if(!ptr) return;
    const uintptr_t p=reinterpret_cast<uintptr_t>(ptr);
    const uintptr_t start=reinterpret_cast<uintptr_t>(heap);
    if(p<start||p-start>=sizeof(heap)||(p-start)%Block) return;
    const size_t first=(p-start)/Block, n=spans[first];
    if(!n||n==Tail||n>Count-first) return;
    for(size_t j=0;j<n;++j) spans[first+j]=0;
}
// Verify the allocator without disturbing existing long-lived allocations.
// The cold invocation still exercises the entire heap. A live invocation
// exhausts every remaining free run and checks occupied payloads byte-for-byte.
extern "C" int pocket_heap_test() {
    uint16_t before[Count];
    unsigned char live_bytes[sizeof(heap)];
    for(size_t i=0;i<Count;++i)before[i]=spans[i];
    for(size_t i=0;i<sizeof(heap);++i)live_bytes[i]=heap[i];

    void* a=malloc(32);void* b=malloc(33);
    if(!a||!b||a==b||reinterpret_cast<uintptr_t>(a)%Block||
       reinterpret_cast<uintptr_t>(b)%Block) {
        free(a);free(b);return 0;
    }
    free(a);void* c=malloc(32);
    const bool reused=c==a;
    free(b);free(c);
    if(!reused)return 0;

    // Allocate each free run exactly. With earlier runs occupied, first-fit
    // must return the expected start address. Keep only the test's allocations.
    // Two full passes check exhaustion and recovery, including fragmented heaps.
    for(unsigned pass=0;pass<2;++pass) {
        void* owned[Count];size_t count=0;
        bool ok=true;
        for(size_t i=0;i<Count;) {
            if(before[i]){++i;continue;}
            const size_t start=i;
            while(i<Count&&!before[i])++i;
            void* p=malloc((i-start)*Block);
            if(p)owned[count++]=p;
            if(p!=heap+start*Block){ok=false;break;}
            auto* bytes=static_cast<unsigned char*>(p);
            for(size_t j=0;j<(i-start)*Block;++j)bytes[j]=0xa5;
        }
        if(ok) {
            void* excess=malloc(1);
            if(excess){free(excess);ok=false;}
        }
        while(count)free(owned[--count]);
        if(!ok)return 0;
        for(size_t i=0;i<Count;++i) {
            if(spans[i]!=before[i])return 0;
            if(before[i])for(size_t j=0;j<Block;++j)
                if(heap[i*Block+j]!=live_bytes[i*Block+j])return 0;
        }
    }
    return 1;
}
