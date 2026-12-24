//
//  #   # ##### ##### ####
//  #   #   #     #   #   #
//  #####   #     #   ####
//  #   #   #     #   #
//  #   #   #     #   #
//
//  PocketOS - http contract
//
//  Retrieve a response into a caller-owned buffer.
//
//         GET URL + timeout
//      +---------+--------------->+---------------+
//      |  Client |                | HTTP(S) server|
//      |         |<---------------|               |
//      +---------+  status + body +---------------+
//            |
//            v
//         buffer (capacity bytes)
//
//      A response code is not the same as a transport result.
//

#pragma once

// Includes
#include <stdint.h>

class Http {
public:
    // Destroy the http.
    virtual ~Http() = default;

    // Bounded HTTP(S) GET; returns only after completion or timeout.
    // Status is the HTTP response code, including non-2xx responses.
    // False means transport failure, timeout, invalid input or insufficient
    // capacity. Never writes more than capacity bytes to the caller's buffer.
    // Perform a GET request and return the response data and status.
    virtual bool get( const char* url, void* data, uint32_t capacity,
                      uint32_t& size, uint16_t& status,
                      uint32_t timeout_ms ) = 0;
};
