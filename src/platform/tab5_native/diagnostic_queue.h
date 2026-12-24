#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace tab5 {
// One producer/consumer task. Never block or allocate. A short write keeps
// its suffix for a later tick; saturation drops the newest whole record.
struct DiagnosticQueue {
    static constexpr unsigned Slots=6, Bytes=480;
    struct Record {char text[Bytes];uint16_t size=0,offset=0;};
    Record records[Slots]{};
    unsigned head=0,count=0;
    uint32_t dropped=0,blocked=0,bytes=0;
    bool enabled=false;
    void set(bool value){enabled=value;head=count=0;}
    bool push(const char* line,size_t n){
        if(!n||n>Bytes||count==Slots){++dropped;return false;}
        auto& r=records[(head+count)%Slots];memcpy(r.text,line,n);
        r.size=uint16_t(n);r.offset=0;++count;return true;
    }
    template<class Write> void drain_one(Write write){
        if(!count)return;
        auto& r=records[head];const size_t left=r.size-r.offset;
        const int sent=write(r.text+r.offset,left);
        if(sent<=0){++blocked;return;}
        const size_t n=size_t(sent)<left?size_t(sent):left;
        r.offset+=uint16_t(n);bytes+=uint32_t(n);
        if(n<left)++blocked;
        if(r.offset==r.size){head=(head+1)%Slots;--count;}
    }
};
}
