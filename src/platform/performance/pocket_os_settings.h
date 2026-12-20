#pragma once

// The performance target runs the shared benchmark engine directly. It does
// not compose a bootable OS image, so no driver, service or app is registered.
#define POCKET_OS_TARGET_NAME "performance"
