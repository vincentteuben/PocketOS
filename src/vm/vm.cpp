#include "vm/vm.h"

namespace {
uint16_t u16(const uint8_t*p){return static_cast<uint16_t>(p[0]|(p[1]<<8));}
bool room(size_t pc,size_t need,size_t size){return pc<=size&&need<=size-pc;}
}

bool pocket_os_vm_load(PocketOSVm&vm,const void*data,size_t size){
    vm=PocketOSVm{};
    if(!data||size<16||size>POCKETOS_VM_CODE_BYTES){vm.status=PocketOSVmStatus::InvalidPackage;return false;}
    const auto*p=static_cast<const uint8_t*>(data);
    if(p[0]!='P'||p[1]!='V'||p[2]!='M'||p[3]!='1'){vm.status=PocketOSVmStatus::InvalidPackage;return false;}
    vm.memory_size=u16(p+4); vm.code_size=u16(p+6);
    if(vm.memory_size>POCKETOS_VM_MEMORY_BYTES||vm.code_size!=size-16){vm.status=PocketOSVmStatus::MemoryBounds;return false;}
    for(int i=0;i<4;++i)vm.entry[i]=u16(p+8+i*2);
    vm.code=p+16; vm.status=PocketOSVmStatus::Ready; return pocket_os_vm_validate(vm);
}

bool pocket_os_vm_validate(PocketOSVm&vm){
    if(!vm.code||!vm.code_size)return false;
    for(size_t e:vm.entry)if(e>=vm.code_size){vm.status=PocketOSVmStatus::InvalidPackage;return false;}
    // Validation walks every lifecycle stream. 0=halt, 1=clear(u16),
    // 2=text(x,y,size,color,len,bytes), 3=event-x-store(u16 address).
    for(size_t start:vm.entry){size_t pc=start;uint32_t guard=0;bool halt=false;
        while(pc<vm.code_size&&guard++<POCKETOS_VM_DEFAULT_BUDGET){uint8_t op=vm.code[pc++];
            if(op==0){halt=true;break;} if(op==1){if(!room(pc,2,vm.code_size))break;pc+=2;continue;}
            if(op==2){if(!room(pc,8,vm.code_size))break;uint8_t n=vm.code[pc+7];pc+=8;if(!room(pc,n,vm.code_size))break;pc+=n;continue;}
            if(op==3){if(!room(pc,2,vm.code_size)||static_cast<size_t>(u16(vm.code+pc))+2>vm.memory_size)break;pc+=2;continue;}
            vm.status=PocketOSVmStatus::InvalidInstruction;return false;}
        if(!halt){vm.status=PocketOSVmStatus::InvalidPackage;return false;}}
    vm.status=PocketOSVmStatus::Ready;return true;
}

bool pocket_os_vm_instantiate(PocketOSVm&vm){
    if(vm.status!=PocketOSVmStatus::Ready)return false;
    for(size_t i=0;i<vm.memory_size;++i)vm.memory[i]=0;return true;
}

PocketOSVmStatus pocket_os_vm_run(PocketOSVm&vm,PocketOSApplicationAbi&host,
 PocketOSVmLifecycle life,const PocketOSAbiEvent*event){
    if(pocketos_application_abi_validate(&host)!=POCKETOS_ABI_OK||
       (vm.status!=PocketOSVmStatus::Ready&&vm.status!=PocketOSVmStatus::Halted))
        return PocketOSVmStatus::HostFailure;
    size_t pc=vm.entry[static_cast<unsigned>(life)];vm.status=PocketOSVmStatus::Running;
    for(uint32_t used=0;used<vm.budget;++used){uint8_t op=vm.code[pc++];
        if(op==0)return vm.status=PocketOSVmStatus::Halted;
        if(op==1){uint16_t c=u16(vm.code+pc);pc+=2;if(host.graphics->clear(host.handle,c)!=POCKETOS_ABI_OK)return vm.status=PocketOSVmStatus::HostFailure;continue;}
        if(op==2){int16_t x=static_cast<int16_t>(u16(vm.code+pc)),y=static_cast<int16_t>(u16(vm.code+pc+2));uint8_t sz=vm.code[pc+4];uint16_t c=u16(vm.code+pc+5);uint8_t n=vm.code[pc+7];pc+=8;if(host.graphics->text(host.handle,x,y,sz,c,reinterpret_cast<const char*>(vm.code+pc),n)!=POCKETOS_ABI_OK)return vm.status=PocketOSVmStatus::HostFailure;pc+=n;continue;}
        if(op==3){size_t a=u16(vm.code+pc);pc+=2;int16_t x=event?event->x:0;vm.memory[a]=static_cast<uint8_t>(x);vm.memory[a+1]=static_cast<uint8_t>(x>>8);continue;}
        return vm.status=PocketOSVmStatus::InvalidInstruction;}
    return vm.status=PocketOSVmStatus::BudgetExceeded;
}
