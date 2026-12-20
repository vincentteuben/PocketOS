#include "pocketos/app.h"

bool sender_event(PocketOSAppContext& app, const PocketOSEvent& event) {
    return event.type == PocketOSEventType::Tap &&
           app.publish("RECEIVER", "hello", "HelloEvent");
}

void receiver_update(PocketOSAppContext& app) {
    PocketOSIPCMessage message;
    if (app.read_message(0, message)) app.alert("IPC", message.payload);
}
