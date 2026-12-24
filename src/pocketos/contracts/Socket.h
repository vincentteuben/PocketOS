//
//   ####  ###   #### #   # ##### #####
//  #     #   # #     #  #  #       #
//   ###  #   # #     ###   ####    #
//      # #   # #     #  #  #       #
//  ####   ###   #### #   # #####   #
//
//  PocketOS - socket contract
//
//  Exchange data over connected TCP or UDP sockets.
//
//      +-------------+      TCP / UDP      +-------------+
//      | Application |<------------------>|   Endpoint  |
//      +------+------+                    +-------------+
//             |
//             v
//        Socket handle
//
//      TCP: a byte stream
//      UDP: one datagram per operation
//

#pragma once

// Includes
#include <stdint.h>

class Socket {
public:
    // Select the transport protocol.
    enum class Protocol : uint8_t { TCP, UDP };
    // The possible outcomes of an operation.
    enum class Result : uint8_t { Ok, WouldBlock, Closed, Error };
    // The identifier of an open socket.
    using Handle = uint32_t;
    // The value reserved for an invalid handle.
    static constexpr Handle INVALID = 0;

    // Destroy the socket.
    virtual ~Socket() = default;

    // Open a socket using the requested protocol.
    virtual Handle open( Protocol protocol ) = 0;

    // Numeric IPv4 or IPv6 address, NUL-terminated. Nonblocking;
    // repeat with the same endpoint while the result is WouldBlock.
    // Start or continue connecting to a numeric endpoint.
    virtual Result connect( Handle handle, const char* address,
                            uint16_t port ) = 0;
    // Connected sockets only. For UDP, one call is one datagram;
    // insufficient receive capacity returns Error and discards the datagram.
    // TCP may transfer fewer bytes; transferred is zero on non-Ok results.
    // Send data through a connected socket.
    virtual Result write( Handle handle, const void* data, uint32_t size,
                          uint32_t& transferred ) = 0;
    // Receive data from a connected socket.
    virtual Result read( Handle handle, void* data, uint32_t capacity,
                         uint32_t& transferred ) = 0;
    // Close the socket.
    virtual void close( Handle handle ) = 0;
};
