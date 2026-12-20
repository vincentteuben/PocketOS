#include "vm/vm.h"

// A complete bounded VM package: init clears the display, update draws Hello,
// event stores the input x-coordinate in private VM memory, exit is a no-op.
constexpr uint8_t POCKETOS_VM_HELLO[] = {
    'P','V','M','1', 16,0, 23,0, 0,0, 4,0, 19,0, 19,0,
    1,0,0,0,
    2,4,0,6,0,1,0xFF,0xFF,5,'H','e','l','l','o',0,
    3,0,0,0
};

bool pocket_os_vm_hello_load(PocketOSVm& vm) {
    return pocket_os_vm_load(vm, POCKETOS_VM_HELLO,
                             sizeof(POCKETOS_VM_HELLO)) &&
           pocket_os_vm_instantiate(vm);
}
