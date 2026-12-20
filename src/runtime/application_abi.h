#pragma once

#include "abi/application.h"

class PocketOS;

// Bind an app identity to Core's capability-limited C ABI. The returned table
// has static lifetime; only the opaque handle is instance-specific.
PocketOSApplicationAbi pocket_os_application_abi(PocketOS& os,
                                                  const char* app_id);
