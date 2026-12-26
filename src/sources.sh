#!/bin/sh
# Canonical subsystem source manifest. Source this after defining ROOT.

POCKETOS_CORE_SOURCES="\
$ROOT/src/graphics/rasta/src/rasta.cpp $ROOT/src/graphics/kehmra/src/kehmra.cpp $ROOT/src/graphics/fenix/fenix3d.cpp $ROOT/src/core/registry.cpp $ROOT/src/core/graphics.cpp $ROOT/src/core/performance.cpp \
$ROOT/src/core/logging.cpp $ROOT/src/core/contexts.cpp $ROOT/src/core/context.cpp \
$ROOT/src/core/animation.cpp $ROOT/src/core/boot.cpp $ROOT/src/core/gui.cpp \
$ROOT/src/core/gui_objects.cpp $ROOT/src/silk/silk.cpp $ROOT/src/core/console.cpp \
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

POCKETOS_RUNTIME_SOURCES="$ROOT/src/runtime/application_abi.cpp $ROOT/src/runtime/vm_instance.cpp $ROOT/src/vm/vm.cpp"
POCKETOS_APP_SOURCES="$ROOT/src/apps/pocket_os_apps.cpp $ROOT/src/apps/time/time.cpp $ROOT/src/apps/todo/todo.cpp $ROOT/src/apps/text/text.cpp $ROOT/src/apps/system/system.cpp \
$ROOT/src/apps/core/core.cpp $ROOT/src/apps/video/video.cpp $ROOT/src/apps/input/input.cpp $ROOT/src/apps/audio/audio.cpp \
$ROOT/src/apps/storage/storage.cpp $ROOT/src/apps/level/level.cpp $ROOT/src/apps/gyroaccel/gyroaccel.cpp $ROOT/src/apps/orientation/orientation.cpp \
$ROOT/src/apps/power/power.cpp $ROOT/src/apps/air/air.cpp $ROOT/src/apps/performance/performance.cpp $ROOT/src/apps/registry/registry.cpp \
$ROOT/src/apps/log/log.cpp $ROOT/src/apps/app_manager/app_manager.cpp $ROOT/src/apps/theme/theme.cpp $ROOT/src/apps/animation/animation.cpp \
$ROOT/src/apps/console/console.cpp $ROOT/src/apps/fountain/fountain.cpp $ROOT/src/apps/ram/ram.cpp $ROOT/src/apps/fullscreen/fullscreen.cpp \
$ROOT/src/apps/event_tx/event_tx.cpp $ROOT/src/apps/event_rx/event_rx.cpp \
$ROOT/src/apps/launcher/launcher.cpp $ROOT/src/apps/riddim/riddim.cpp $ROOT/src/apps/alarm/alarm.cpp $ROOT/src/apps/hello_world/hello_world.cpp \
$ROOT/src/apps/domotica/domotica.cpp $ROOT/src/apps/app_store/app_store.cpp $ROOT/src/apps/flappy/flappy.cpp $ROOT/src/apps/groveguard/groveguard.cpp \
$ROOT/src/apps/fenix/fenix.cpp $ROOT/src/apps/hardware/hardware.cpp $ROOT/src/apps/pocket_cube/pocket_cube.cpp $ROOT/src/apps/spectacle/spectacle.cpp"
POCKETOS_ALL_SOURCES="$POCKETOS_CORE_SOURCES $POCKETOS_RESOURCE_SOURCES \
$POCKETOS_DRIVER_SOURCES $POCKETOS_SERVICE_SOURCES $POCKETOS_RUNTIME_SOURCES"
