#include "test.h"
#include "vm/vm.h"

namespace { int vm_clears=0,vm_texts=0;
PocketOSAbiStatus vm_clear(PocketOSAbiAppHandle*,uint16_t){++vm_clears;return POCKETOS_ABI_OK;}
PocketOSAbiStatus vm_text(PocketOSAbiAppHandle*,int32_t,int32_t,uint32_t,uint16_t,const char*,size_t){++vm_texts;return POCKETOS_ABI_OK;}
}

TEST(VM_LoadValidateInstantiateAndRunHelloWorld) {
    const uint8_t package[]={ 'P','V','M','1', 16,0, 23,0, 0,0,4,0,19,0,19,0,
      1,0,0,0, 2,4,0,6,0,1,0xFF,0xFF,5,'H','e','l','l','o',0, 3,0,0,0 };
    PocketOSVm vm; EXPECT_TRUE(pocket_os_vm_load(vm,package,sizeof(package)));
    EXPECT_TRUE(pocket_os_vm_instantiate(vm));
    PocketOSAbiGraphicsApi gfx={sizeof(gfx),POCKETOS_APP_ABI_VERSION,vm_clear,nullptr,nullptr,nullptr,nullptr,vm_text};
    PocketOSAbiSystemApi sys{}; sys.struct_size=sizeof(sys);sys.version=POCKETOS_APP_ABI_VERSION;
    PocketOSAbiServiceApi svc{};svc.struct_size=sizeof(svc);svc.version=POCKETOS_APP_ABI_VERSION;
    PocketOSAbiIoApi io{};io.struct_size=sizeof(io);io.version=POCKETOS_APP_ABI_VERSION;
    PocketOSApplicationAbi abi={sizeof(abi),POCKETOS_APP_ABI_VERSION,reinterpret_cast<PocketOSAbiAppHandle*>(1),&sys,&svc,&gfx,&io};
    EXPECT_EQ(pocket_os_vm_run(vm,abi,PocketOSVmLifecycle::Init),PocketOSVmStatus::Halted);
    EXPECT_EQ(vm_clears,1); EXPECT_EQ(pocket_os_vm_run(vm,abi,PocketOSVmLifecycle::Update),PocketOSVmStatus::Halted); EXPECT_EQ(vm_texts,1);
}
