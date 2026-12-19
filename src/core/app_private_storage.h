#pragma once
#include "pocketos/app.h"

#if POCKETOS_EXTENDED_APP_MEMORY
#if defined(POCKET_OS_FREESTANDING)
extern "C" void* malloc(size_t);
extern "C" void free(void*);
#else
#include <stdlib.h>
#endif

namespace pocketos {
// One allocation (metadata + aligned payload) per opted-in app; no per-app
// heap reservation or relocation. Only used on the cooperative OS thread.
class AppPrivateStorage {
public:
    using ObjectFn = void (*)(void*);
    using Allocate = void* (*)(size_t);
    using Release = void (*)(void*);
    explicit AppPrivateStorage(Allocate allocate=malloc,Release release=free)
        : allocate_(allocate),release_(release) {}
    ~AppPrivateStorage() {
        while(head_) {
            Node* node=head_;
            head_=node->next;
            if(node->destroy) node->destroy(payload(node));
            release_(node);
        }
    }
    AppPrivateStorage(const AppPrivateStorage&)=delete;
    AppPrivateStorage& operator=(const AppPrivateStorage&)=delete;
    void* acquire(size_t app,size_t bytes,const void* type=nullptr,ObjectFn construct=nullptr,ObjectFn destroy=nullptr) {
        if(app>=POCKETOS_MAX_APPS||!bytes||bytes>POCKETOS_EXTENDED_APP_MEMORY_LIMIT||
           bytes>SIZE_MAX-sizeof(Node)||!allocate_||!release_||
           bool(type)!=bool(construct)||bool(construct)!=bool(destroy))return nullptr;
        for(Node* node=head_;node;node=node->next) {
            if(node->app!=app)continue;
            return node->bytes==bytes&&node->type==type
                ?payload(node):nullptr;
        }
        void* allocation=allocate_(sizeof(Node)+bytes);
        if(!allocation)return nullptr;
        Node* node=new(allocation) Node{head_,app,bytes,type,destroy};
        auto* data=static_cast<uint8_t*>(payload(node));
        for(size_t i=0;i<bytes;++i)data[i]=0;
        if(construct)construct(data);
        head_=node;
        return data;
    }
private:
    struct alignas(max_align_t) Node {
        Node* next;
        size_t app,bytes;
        const void* type;
        ObjectFn destroy;
    };
    static void* payload(Node* node) {
        return reinterpret_cast<uint8_t*>(node)+sizeof(Node);
    }
    Node* head_=nullptr;
    Allocate allocate_;
    Release release_;
};
} // namespace pocketos
#endif
