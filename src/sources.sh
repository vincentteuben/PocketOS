#!/bin/sh
# Canonical subsystem source manifest. Source this after defining ROOT.

POCKETOS_CORE_SOURCES="\
$ROOT/src/core/registry.cpp $ROOT/src/core/graphics.cpp $ROOT/src/core/performance.cpp \
$ROOT/src/core/logging.cpp $ROOT/src/core/contexts.cpp $ROOT/src/core/context.cpp \
$ROOT/src/core/animation.cpp $ROOT/src/core/boot.cpp $ROOT/src/core/gui.cpp \
$ROOT/src/core/gui_objects.cpp $ROOT/src/core/shell.cpp $ROOT/src/core/repl.cpp \
$ROOT/src/core/bridge.cpp $ROOT/src/core/pocket_os.cpp"

POCKETOS_RESOURCE_SOURCES="$ROOT/src/resources/resources.cpp"

POCKETOS_DRIVER_SOURCES="\
$ROOT/src/drivers/video.cpp $ROOT/src/drivers/audio.cpp $ROOT/src/drivers/input.cpp \
$ROOT/src/drivers/sensors.cpp $ROOT/src/drivers/storage.cpp $ROOT/src/drivers/network.cpp \
$ROOT/src/drivers/serial.cpp $ROOT/src/drivers/register.cpp"

POCKETOS_SERVICE_SOURCES="\
$ROOT/src/services/video.cpp $ROOT/src/services/datetime.cpp \
$ROOT/src/services/orientation.cpp $ROOT/src/services/power.cpp \
$ROOT/src/services/storage.cpp $ROOT/src/services/network.cpp \
$ROOT/src/services/audio.cpp $ROOT/src/services/theme.cpp \
$ROOT/src/services/logging.cpp $ROOT/src/services/input.cpp \
$ROOT/src/services/register.cpp"

POCKETOS_RUNTIME_SOURCES="$ROOT/src/runtime/application_abi.cpp $ROOT/src/vm/vm.cpp"
POCKETOS_APP_SOURCES="$ROOT/src/apps/pocket_os_apps.cpp"
POCKETOS_ALL_SOURCES="$POCKETOS_CORE_SOURCES $POCKETOS_RESOURCE_SOURCES \
$POCKETOS_DRIVER_SOURCES $POCKETOS_SERVICE_SOURCES $POCKETOS_RUNTIME_SOURCES"
