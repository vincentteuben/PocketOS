#ifndef POCKETOS_ABI_APPLICATION_H
#define POCKETOS_ABI_APPLICATION_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define POCKETOS_APP_ABI_VERSION 0x00010000u
#define POCKETOS_APP_ABI_MIN_VERSION 0x00010000u
#define POCKETOS_ABI_STRING_BYTES 40u

typedef struct PocketOSAbiAppHandle PocketOSAbiAppHandle;

typedef enum PocketOSAbiStatus {
    POCKETOS_ABI_OK = 0,
    POCKETOS_ABI_INVALID_ARGUMENT = -1,
    POCKETOS_ABI_UNSUPPORTED_VERSION = -2,
    POCKETOS_ABI_PERMISSION_DENIED = -3,
    POCKETOS_ABI_CAPABILITY_MISSING = -4,
    POCKETOS_ABI_BUFFER_TOO_SMALL = -5,
    POCKETOS_ABI_NOT_FOUND = -6,
    POCKETOS_ABI_BACKEND_FAILURE = -7
} PocketOSAbiStatus;

typedef enum PocketOSAbiValueType {
    POCKETOS_ABI_VALUE_EMPTY = 0,
    POCKETOS_ABI_VALUE_BOOL = 1,
    POCKETOS_ABI_VALUE_INT = 2,
    POCKETOS_ABI_VALUE_FLOAT = 3,
    POCKETOS_ABI_VALUE_STRING = 4
} PocketOSAbiValueType;

typedef struct PocketOSAbiValue {
    uint32_t struct_size;
    uint32_t type;
    int32_t int_value;
    float float_value;
    char string_value[POCKETOS_ABI_STRING_BYTES];
} PocketOSAbiValue;

typedef struct PocketOSAbiEvent {
    uint32_t struct_size;
    uint32_t type;
    int16_t x, y, dx, dy;
    uint32_t duration_ms;
} PocketOSAbiEvent;

typedef struct PocketOSAbiMessage {
    uint32_t struct_size;
    uint32_t sequence;
    char sender[12], target[12], topic[20], payload[48];
} PocketOSAbiMessage;

typedef struct PocketOSAbiSystemApi {
    uint32_t struct_size;
    uint32_t version;
    uint32_t (*capabilities)(PocketOSAbiAppHandle*);
    uint32_t (*millis)(PocketOSAbiAppHandle*);
    uint32_t (*micros)(PocketOSAbiAppHandle*);
    uint16_t (*width)(PocketOSAbiAppHandle*);
    uint16_t (*height)(PocketOSAbiAppHandle*);
    PocketOSAbiStatus (*invalidate)(PocketOSAbiAppHandle*);
    PocketOSAbiStatus (*launch)(PocketOSAbiAppHandle*, const char* app_id,
                                size_t app_id_length);
    /* Append-only optional Timer extension. Version 1.0 prefix is unchanged.
       Check struct_size before accessing either callback; absent providers
       return CAPABILITY_MISSING, never a widened wrapping 32-bit counter. */
    PocketOSAbiStatus (*millis64)(PocketOSAbiAppHandle*, uint64_t* value);
    PocketOSAbiStatus (*micros64)(PocketOSAbiAppHandle*, uint64_t* value);
} PocketOSAbiSystemApi;
#define POCKETOS_ABI_SYSTEM_V1_SIZE offsetof(PocketOSAbiSystemApi, millis64)

typedef struct PocketOSAbiServiceApi {
    uint32_t struct_size;
    uint32_t version;
    PocketOSAbiStatus (*get)(PocketOSAbiAppHandle*, const char* service,
                             size_t service_length, const char* key,
                             size_t key_length, PocketOSAbiValue* output);
    PocketOSAbiStatus (*set)(PocketOSAbiAppHandle*, const char* service,
                             size_t service_length, const char* key,
                             size_t key_length, const PocketOSAbiValue* value);
} PocketOSAbiServiceApi;

typedef struct PocketOSAbiGraphicsApi {
    uint32_t struct_size;
    uint32_t version;
    PocketOSAbiStatus (*clear)(PocketOSAbiAppHandle*, uint16_t color);
    PocketOSAbiStatus (*pixel)(PocketOSAbiAppHandle*, int32_t x, int32_t y,
                               uint16_t color);
    PocketOSAbiStatus (*line)(PocketOSAbiAppHandle*, int32_t x0, int32_t y0,
                              int32_t x1, int32_t y1, uint16_t color);
    PocketOSAbiStatus (*rect)(PocketOSAbiAppHandle*, int32_t x, int32_t y,
                              int32_t width, int32_t height, uint16_t color,
                              uint32_t filled, int32_t radius);
    PocketOSAbiStatus (*circle)(PocketOSAbiAppHandle*, int32_t x, int32_t y,
                                int32_t radius, uint16_t color, uint32_t filled);
    PocketOSAbiStatus (*text)(PocketOSAbiAppHandle*, int32_t x, int32_t y,
                              uint32_t size, uint16_t color, const char* text,
                              size_t text_length);
} PocketOSAbiGraphicsApi;

typedef struct PocketOSAbiIoApi {
    uint32_t struct_size;
    uint32_t version;
    PocketOSAbiStatus (*http)(PocketOSAbiAppHandle*, const char* method,
                              size_t method_length, const char* url,
                              size_t url_length, const void* body,
                              size_t body_length, void* output,
                              size_t output_capacity, size_t* output_size,
                              int32_t* http_status);
    PocketOSAbiStatus (*storage_read)(PocketOSAbiAppHandle*, const char* path,
                                      size_t path_length, void* output,
                                      size_t capacity, size_t* output_size);
    PocketOSAbiStatus (*storage_write)(PocketOSAbiAppHandle*, const char* path,
                                       size_t path_length, const void* data,
                                       size_t data_size);
    PocketOSAbiStatus (*publish)(PocketOSAbiAppHandle*, const char* target,
                                 size_t target_length, const char* topic,
                                 size_t topic_length, const void* payload,
                                 size_t payload_size);
    PocketOSAbiStatus (*read_message)(PocketOSAbiAppHandle*, uint32_t after,
                                      PocketOSAbiMessage* output);
} PocketOSAbiIoApi;

/* Optional contract bridge, byte-oriented and independently versioned.
   Inputs and outputs are borrowed counted spans valid only for the call.
   Callback must write no more than output_capacity bytes; successful calls
   report actual output_size. All payloads use the contract wire format. */
typedef struct PocketOSAbiContractApi {
    uint32_t struct_size;
    uint32_t version;
    PocketOSAbiStatus (*call)(PocketOSAbiAppHandle*, uint16_t operation,
                              const uint8_t* input, size_t input_size,
                              uint8_t* output, size_t output_capacity,
                              size_t* output_size);
} PocketOSAbiContractApi;

typedef struct PocketOSApplicationAbi {
    uint32_t struct_size;
    uint32_t version;
    PocketOSAbiAppHandle* handle;
    const PocketOSAbiSystemApi* system;
    const PocketOSAbiServiceApi* services;
    const PocketOSAbiGraphicsApi* graphics;
    const PocketOSAbiIoApi* io;
    /* Append-only optional extension. The v1 prefix stays ABI compatible. */
    const PocketOSAbiContractApi* contracts;
} PocketOSApplicationAbi;
#define POCKETOS_APP_ABI_V1_SIZE offsetof(PocketOSApplicationAbi, contracts)

static inline const PocketOSAbiContractApi* pocketos_application_abi_contracts(
        const PocketOSApplicationAbi* abi) {
    return abi && abi->struct_size >= POCKETOS_APP_ABI_V1_SIZE + sizeof(abi->contracts)
        ? abi->contracts : NULL;
}

static inline PocketOSAbiStatus pocketos_application_abi_validate(
        const PocketOSApplicationAbi* abi) {
    if (!abi || abi->struct_size < POCKETOS_APP_ABI_V1_SIZE)
        return POCKETOS_ABI_INVALID_ARGUMENT;
    if (abi->version < POCKETOS_APP_ABI_MIN_VERSION ||
        abi->version > POCKETOS_APP_ABI_VERSION)
        return POCKETOS_ABI_UNSUPPORTED_VERSION;
    if (!abi->handle || !abi->system || !abi->services || !abi->graphics || !abi->io)
        return POCKETOS_ABI_INVALID_ARGUMENT;
    return POCKETOS_ABI_OK;
}

#ifdef __cplusplus
}
#endif
#endif
