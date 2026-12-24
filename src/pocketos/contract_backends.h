//
//  ####   ###   #   # ##### ####   ###   ###  #####  ####
//  #     #   #  ##  #   #   #   # #   # #       #   #
//  #     #   #  # # #   #   ####  ##### #       #    ###
//  #     #   #  #  ##   #   #  #  #   # #       #       #
//  ####   ###   #   #   #   #   # #   #  ###    #   ####
//
//  PocketOS - contract backend catalogue
//

#pragma once

// Native-only, optional, borrowed providers. The platform owns their lifetime.
// These are the exact frozen PocketOS-Contracts interfaces, never VM pointers.
// Input/console/microphone providers must be dedicated to the foreground app,
// not the kernel command stream. No provider implies CAPABILITY_MISSING.
class Accelerometer;
class Audio;
class Camera;
class Clock;
class Console;
class Filesystem;
class GPIO;
class Gamepad;
class Gyroscope;
class Http;
class Keyboard;
class LightSensor;
class Memory;
class Microphone;
class Mouse;
class Socket;
class Touch;
class Vibration;

struct PocketOSContractBackends {
    Accelerometer* accelerometer = nullptr;
    Audio* audio = nullptr;
    Camera* camera = nullptr;
    Clock* clock = nullptr;
    Console* console = nullptr;
    Filesystem* filesystem = nullptr;
    GPIO* gpio = nullptr;
    Gamepad* gamepad = nullptr;
    Gyroscope* gyroscope = nullptr;
    Http* http = nullptr;
    Keyboard* keyboard = nullptr;
    LightSensor* light = nullptr;
    Memory* memory = nullptr;
    Microphone* microphone = nullptr;
    Mouse* mouse = nullptr;
    Socket* socket = nullptr;
    Touch* touch = nullptr;
    Vibration* vibration = nullptr;
};
