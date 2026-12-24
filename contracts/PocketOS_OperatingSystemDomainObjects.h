//
//   ####  ###  #   # ##### ####   ###   #### #####  ####
//  #     #   # ##  #   #   #   # #   # #       #   #
//  #     #   # # # #   #   ####  ##### #       #    ###
//  #     #   # #  ##   #   #  #  #   # #       #       #
//   ####  ###  #   #   #   #   # #   #  ####   #   ####
//
//  PocketOS - contracts - PocketOS OperatingSystemDomainObjects
//

#pragma once

// ============================================================================
// PocketOS Operating-System Domain Contracts
// ============================================================================
//
// This file describes observable operating-system behaviour. It deliberately
// contains no platform SDK types, allocation policy, registries, or drivers.
//
// Every contract follows one small rule:
//
//   protected virtual method = mechanism supplied by a port
//   public concrete method   = policy guaranteed by PocketOS
//
// Values are cheap and copyable. Services are polymorphic and non-copyable.
// Errors are data: a caller never has to guess what `false` meant.
//
// ISO C++17. No heap, exceptions, RTTI, or standard-library containers needed.

// Includes
#include <cstddef>
#include <cstdint>

namespace pocketos::contracts {

// ----------------------------------------------------------------------------
// Result
// ----------------------------------------------------------------------------

enum class Error : std::uint8_t {
    none,
    invalid_argument,
    invalid_state,
    unavailable,
    busy,
    timeout,
    permission_denied,
    not_found,
    already_exists,
    out_of_range,
    no_space,
    io_failure,
    corrupt_data,
    unsupported,
    cancelled,
};

struct Status {
    Error error{ Error::none };

    constexpr bool ok() const { return error == Error::none; }

    constexpr explicit operator bool() const { return ok(); }

    static constexpr Status success() { return {}; }

    static constexpr Status failure( Error error ) { return { error }; }
};

template <typename T> struct Result {
    T value{};
    Error error{ Error::none };

    constexpr bool ok() const { return error == Error::none; }

    constexpr explicit operator bool() const { return ok(); }

    static constexpr Result success( T value ) { return { value, Error::none }; }

    static constexpr Result failure( Error error ) { return { T{}, error }; }
};

// ----------------------------------------------------------------------------
// Fundamental values
// ----------------------------------------------------------------------------

struct Identity {
    std::uint64_t value{ 0 };

    constexpr bool valid() const { return value != 0; }
};

constexpr bool operator==( Identity left, Identity right ) {
    return left.value == right.value;
}

constexpr bool operator!=( Identity left, Identity right ) {
    return !( left == right );
}

struct Version {
    std::uint16_t major{ 0 };
    std::uint16_t minor{ 0 };
    std::uint16_t patch{ 0 };
};

struct Duration {
    std::uint64_t microseconds{ 0 };

    constexpr bool positive() const { return microseconds != 0; }
};

struct Timestamp {
    std::uint64_t microseconds{ 0 };
};

struct Size {
    std::uint16_t width{ 0 };
    std::uint16_t height{ 0 };

    constexpr bool valid() const { return width != 0 && height != 0; }
};

constexpr bool operator==( Size left, Size right ) {
    return left.width == right.width && left.height == right.height;
}

struct Point {
    std::int16_t x{ 0 };
    std::int16_t y{ 0 };
};

struct Bytes {
    std::uint8_t* data{ nullptr };
    std::size_t size{ 0 };

    constexpr bool valid() const { return data != nullptr || size == 0; }

    constexpr bool empty() const { return size == 0; }
};

struct ConstBytes {
    const std::uint8_t* data{ nullptr };
    std::size_t size{ 0 };

    constexpr bool valid() const { return data != nullptr || size == 0; }

    constexpr bool empty() const { return size == 0; }
};

struct Text {
    const char* data{ nullptr };
    std::size_t size{ 0 };

    constexpr bool valid() const { return data != nullptr || size == 0; }

    constexpr bool empty() const { return size == 0; }
};

// ----------------------------------------------------------------------------
// Common service shape
// ----------------------------------------------------------------------------

class Service {
public:

    Service() = default;

    virtual ~Service() = default;

    Service( const Service& ) = delete;

    Service& operator=( const Service& ) = delete;
};

// ----------------------------------------------------------------------------
// Time, entropy, and timers
// ----------------------------------------------------------------------------

class Clock : public Service {
public:

    Result<Timestamp> now() { return sample_time(); }

protected:
    virtual Result<Timestamp> sample_time() = 0;
};

class EntropySource : public Service {
public:

    Status fill( Bytes destination ) {
        if ( !destination.valid() || destination.empty() ) {
            return Status::failure( Error::invalid_argument );
        }
        return generate( destination );
    }

protected:
    virtual Status generate( Bytes destination ) = 0;
};

enum class TimerState : std::uint8_t { idle, armed, expired };

class Timer : public Service {
public:

    TimerState state() const { return state_; }

    Status start( Duration duration ) {
        if ( !duration.positive() ) return Status::failure( Error::invalid_argument );
        if ( state_ == TimerState::armed ) return Status::failure( Error::busy );

        const Status status = arm( duration );
        if ( status ) state_ = TimerState::armed;
        return status;
    }

    Status cancel() {
        if ( state_ != TimerState::armed ) {
            return Status::failure( Error::invalid_state );
        }

        const Status status = disarm();
        if ( status ) state_ = TimerState::idle;
        return status;
    }

    void expired() {
        if ( state_ == TimerState::armed ) state_ = TimerState::expired;
    }

protected:
    virtual Status arm( Duration duration ) = 0;
    virtual Status disarm() = 0;

private:
    TimerState state_{ TimerState::idle };
};

// ----------------------------------------------------------------------------
// Human input
// ----------------------------------------------------------------------------

enum class ButtonState : std::uint8_t { released, pressed };

struct ButtonEvent {
    std::uint16_t button{ 0 };
    ButtonState state{ ButtonState::released };
    Timestamp time{};
};

class Buttons : public Service {
public:

    Result<ButtonEvent> read() { return sample_button(); }

protected:
    virtual Result<ButtonEvent> sample_button() = 0;
};

enum class KeyState : std::uint8_t { released, pressed, repeated };

struct KeyEvent {
    std::uint32_t key{ 0 };
    KeyState state{ KeyState::released };
    Timestamp time{};
};

class Keyboard : public Service {
public:

    Result<KeyEvent> read() { return receive_key(); }

protected:
    virtual Result<KeyEvent> receive_key() = 0;
};

struct TouchPoint {
    std::uint16_t contact{ 0 };
    Point position{};
    bool touching{ false };
};

class Touch : public Service {
public:

    explicit Touch( Size surface ) : surface_( surface ) {}

    Size surface() const { return surface_; }

    Result<TouchPoint> read() {
        Result<TouchPoint> result = sample_touch();
        if ( !result || !result.value.touching ) return result;

        if ( !inside( result.value.position ) ) {
            return Result<TouchPoint>::failure( Error::out_of_range );
        }

        return result;
    }

protected:
    virtual Result<TouchPoint> sample_touch() = 0;

private:

    bool inside( Point point ) const {
        return point.x >= 0 && point.y >= 0 && static_cast<std::uint16_t>( point.x ) < surface_.width &&
            static_cast<std::uint16_t>( point.y ) < surface_.height;
    }

    Size surface_{};
};

// ----------------------------------------------------------------------------
// Graphics and audio
// ----------------------------------------------------------------------------

enum class PixelFormat : std::uint8_t { mono1, gray2, rgb565, rgba8888 };

struct Frame {
    Size size{};
    PixelFormat format{ PixelFormat::mono1 };
    ConstBytes pixels{};
};

class Display : public Service {
public:

    Display( Size size, PixelFormat format ) : size_( size ), format_( format ) {}

    Size size() const { return size_; }

    PixelFormat format() const { return format_; }

    Status show( const Frame& frame ) {
        if ( !( frame.size == size_ ) || frame.format != format_ || !frame.pixels.valid() ||
            frame.pixels.empty() ) {
            return Status::failure( Error::invalid_argument );
        }
        return present( frame );
    }

protected:
    virtual Status present( const Frame& frame ) = 0;

private:
    Size size_{};
    PixelFormat format_{ PixelFormat::mono1 };
};

enum class SampleFormat : std::uint8_t { signed_16, signed_24, float_32 };

struct AudioFormat {
    std::uint32_t samples_per_second{ 0 };
    std::uint8_t channels{ 0 };
    SampleFormat samples{ SampleFormat::signed_16 };
};

constexpr bool operator==( AudioFormat left, AudioFormat right ) {
    return left.samples_per_second == right.samples_per_second && left.channels == right.channels &&
        left.samples == right.samples;
}

struct AudioFrame {
    AudioFormat format{};
    ConstBytes samples{};
};

class AudioOutput : public Service {
public:

    explicit AudioOutput( AudioFormat format ) : format_( format ) {}

    AudioFormat format() const { return format_; }

    Status play( const AudioFrame& frame ) {
        if ( !( frame.format == format_ ) || !frame.samples.valid() || frame.samples.empty() ) {
            return Status::failure( Error::invalid_argument );
        }
        return submit( frame );
    }

protected:
    virtual Status submit( const AudioFrame& frame ) = 0;

private:
    AudioFormat format_{};
};

// ----------------------------------------------------------------------------
// Storage and files
// ----------------------------------------------------------------------------

struct BlockGeometry {
    std::uint32_t block_size{ 0 };
    std::uint32_t block_count{ 0 };

    constexpr bool valid() const { return block_size != 0 && block_count != 0; }
};

class BlockDevice : public Service {
public:

    explicit BlockDevice( BlockGeometry geometry ) : geometry_( geometry ) {}

    BlockGeometry geometry() const { return geometry_; }

    Status read( std::uint32_t block, Bytes destination ) {
        if ( !destination.valid() ) {
            return Status::failure( Error::invalid_argument );
        }
        if ( !valid_transfer( block, destination.size ) ) {
            return Status::failure( Error::out_of_range );
        }

        return read_block( block, destination );
    }

    Status write( std::uint32_t block, ConstBytes source ) {
        if ( !source.valid() ) {
            return Status::failure( Error::invalid_argument );
        }
        if ( !valid_transfer( block, source.size ) ) {
            return Status::failure( Error::out_of_range );
        }

        return write_block( block, source );
    }

    Status flush() { return flush_blocks(); }

protected:
    virtual Status read_block( std::uint32_t block, Bytes destination ) = 0;
    virtual Status write_block( std::uint32_t block, ConstBytes source ) = 0;
    virtual Status flush_blocks() = 0;

private:

    bool valid_transfer( std::uint32_t block, std::size_t size ) const {
        return geometry_.valid() && block < geometry_.block_count && size == geometry_.block_size;
    }

    BlockGeometry geometry_{};
};

enum class SeekOrigin : std::uint8_t { begin, current, end };

// A descriptor names an open file without prescribing pointers, ownership,
// allocation, or object lifetime. Zero is reserved as the invalid descriptor.
struct FileDescriptor {
    std::uint32_t value{ 0 };

    constexpr bool valid() const { return value != 0; }
};

enum class OpenMode : std::uint8_t { read, write, read_write, append };

class FileSystem : public Service {
public:

    Result<FileDescriptor> open( Text path, OpenMode mode ) {
        if ( !path.valid() || path.empty() ) {
            return Result<FileDescriptor>::failure( Error::invalid_argument );
        }
        return open_file( path, mode );
    }

    Result<std::size_t> read( FileDescriptor file, Bytes destination ) {
        if ( !file.valid() || !destination.valid() ) {
            return Result<std::size_t>::failure( Error::invalid_argument );
        }
        return read_file( file, destination );
    }

    Result<std::size_t> write( FileDescriptor file, ConstBytes source ) {
        if ( !file.valid() || !source.valid() ) {
            return Result<std::size_t>::failure( Error::invalid_argument );
        }
        return write_file( file, source );
    }

    Result<std::uint64_t> seek( FileDescriptor file, std::int64_t offset, SeekOrigin origin ) {
        if ( !file.valid() ) {
            return Result<std::uint64_t>::failure( Error::invalid_argument );
        }
        return seek_file( file, offset, origin );
    }

    Status flush( FileDescriptor file ) {
        if ( !file.valid() ) return Status::failure( Error::invalid_argument );
        return flush_file( file );
    }

    Status close( FileDescriptor file ) {
        if ( !file.valid() ) return Status::failure( Error::invalid_argument );
        return close_file( file );
    }

    Status remove( Text path ) {
        if ( !path.valid() || path.empty() ) {
            return Status::failure( Error::invalid_argument );
        }
        return remove_file( path );
    }

protected:
    virtual Result<FileDescriptor> open_file( Text path, OpenMode mode ) = 0;
    virtual Result<std::size_t> read_file( FileDescriptor file, Bytes destination ) = 0;
    virtual Result<std::size_t> write_file( FileDescriptor file, ConstBytes source ) = 0;
    virtual Result<std::uint64_t> seek_file(
        FileDescriptor file, std::int64_t offset, SeekOrigin origin ) = 0;
    virtual Status flush_file( FileDescriptor file ) = 0;
    virtual Status close_file( FileDescriptor file ) = 0;
    virtual Status remove_file( Text path ) = 0;
};

// ----------------------------------------------------------------------------
// Hardware buses
// ----------------------------------------------------------------------------

enum class PinDirection : std::uint8_t { input, output };

class GpioPin : public Service {
public:

    GpioPin( std::uint16_t number, PinDirection direction ) : number_( number ), direction_( direction ) {}

    std::uint16_t number() const { return number_; }

    PinDirection direction() const { return direction_; }

    Result<bool> read() {
        if ( direction_ != PinDirection::input ) {
            return Result<bool>::failure( Error::invalid_state );
        }
        return sample_pin();
    }

    Status write( bool high ) {
        if ( direction_ != PinDirection::output ) {
            return Status::failure( Error::invalid_state );
        }
        return drive_pin( high );
    }

protected:
    virtual Result<bool> sample_pin() = 0;
    virtual Status drive_pin( bool high ) = 0;

private:
    std::uint16_t number_{ 0 };
    PinDirection direction_{ PinDirection::input };
};

struct I2cAddress {
    std::uint16_t value{ 0 };
    bool ten_bit{ false };

    constexpr bool valid() const { return ten_bit ? value <= 0x03ff : value <= 0x007f; }
};

class I2cBus : public Service {
public:

    Status transfer( I2cAddress address, ConstBytes transmit, Bytes receive ) {
        if ( !address.valid() || !transmit.valid() || !receive.valid() ||
            ( transmit.empty() && receive.empty() ) ) {
            return Status::failure( Error::invalid_argument );
        }
        return exchange( address, transmit, receive );
    }

protected:
    virtual Status exchange( I2cAddress address, ConstBytes transmit, Bytes receive ) = 0;
};

class SpiBus : public Service {
public:

    Status transfer( ConstBytes transmit, Bytes receive ) {
        if ( !transmit.valid() || !receive.valid() || ( transmit.empty() && receive.empty() ) ) {
            return Status::failure( Error::invalid_argument );
        }
        return exchange( transmit, receive );
    }

protected:
    virtual Status exchange( ConstBytes transmit, Bytes receive ) = 0;
};

class SerialPort : public Service {
public:

    Result<std::size_t> send( ConstBytes data ) {
        if ( !data.valid() || data.empty() ) {
            return Result<std::size_t>::failure( Error::invalid_argument );
        }
        return transmit( data );
    }

    Result<std::size_t> receive( Bytes data ) {
        if ( !data.valid() || data.empty() ) {
            return Result<std::size_t>::failure( Error::invalid_argument );
        }
        return receive_into( data );
    }

protected:
    virtual Result<std::size_t> transmit( ConstBytes data ) = 0;
    virtual Result<std::size_t> receive_into( Bytes data ) = 0;
};

// ----------------------------------------------------------------------------
// Networking and messages
// ----------------------------------------------------------------------------

struct NetworkAddress {
    std::uint8_t bytes[16]{};
    std::uint8_t size{ 0 };

    constexpr bool valid() const { return size == 4 || size == 16; }
};

struct Packet {
    NetworkAddress destination{};
    ConstBytes payload{};
};

enum class LinkState : std::uint8_t { down, connecting, up };

class NetworkInterface : public Service {
public:

    LinkState state() const { return state_; }

    Status send( const Packet& packet ) {
        if ( state_ != LinkState::up ) return Status::failure( Error::invalid_state );
        if ( !packet.destination.valid() || !packet.payload.valid() || packet.payload.empty() ) {
            return Status::failure( Error::invalid_argument );
        }

        return transmit( packet );
    }

protected:

    void link_state( LinkState state ) { state_ = state; }

    virtual Status transmit( const Packet& packet ) = 0;

private:
    LinkState state_{ LinkState::down };
};

struct Endpoint {
    Identity owner{};
    std::uint16_t port{ 0 };

    constexpr bool valid() const { return owner.valid() && port != 0; }
};

constexpr bool operator==( Endpoint left, Endpoint right ) {
    return left.owner == right.owner && left.port == right.port;
}

struct Message {
    Endpoint source{};
    Endpoint destination{};
    ConstBytes payload{};
};

class MessageBus : public Service {
public:

    Status send( const Message& message ) {
        if ( !message.source.valid() || !message.destination.valid() ||
            message.source == message.destination || !message.payload.valid() || message.payload.empty() ) {
            return Status::failure( Error::invalid_argument );
        }
        return deliver( message );
    }

protected:
    virtual Status deliver( const Message& message ) = 0;
};

// ----------------------------------------------------------------------------
// Security
// ----------------------------------------------------------------------------

struct Capability {
    std::uint32_t value{ 0 };

    constexpr bool valid() const { return value != 0; }
};

class AccessControl : public Service {
public:

    Result<bool> allows( Identity subject, Capability capability ) {
        if ( !subject.valid() || !capability.valid() ) {
            return Result<bool>::failure( Error::invalid_argument );
        }
        return check( subject, capability );
    }

protected:
    virtual Result<bool> check( Identity subject, Capability capability ) = 0;
};

class SecureStorage : public Service {
public:

    Status store( Identity key, ConstBytes value ) {
        if ( !key.valid() || !value.valid() || value.empty() ) {
            return Status::failure( Error::invalid_argument );
        }
        return seal( key, value );
    }

    Result<std::size_t> load( Identity key, Bytes value ) {
        if ( !key.valid() || !value.valid() || value.empty() ) {
            return Result<std::size_t>::failure( Error::invalid_argument );
        }
        return unseal( key, value );
    }

protected:
    virtual Status seal( Identity key, ConstBytes value ) = 0;
    virtual Result<std::size_t> unseal( Identity key, Bytes value ) = 0;
};

// ----------------------------------------------------------------------------
// Tasks, applications, and lifecycle
// ----------------------------------------------------------------------------

enum class Priority : std::uint8_t { idle, low, normal, high, realtime };

enum class TaskState : std::uint8_t { created, ready, running, blocked, stopped };

// A Task is one-shot. Returning from execute() ends this task instance.
// Repeating work owns its loop inside execute(); later work uses a new Task.
class Task : public Service {
public:

    Task( Identity identity, Priority priority ) : identity_( identity ), priority_( priority ) {}

    Identity identity() const { return identity_; }

    Priority priority() const { return priority_; }

    TaskState state() const { return state_; }

    Status run() {
        if ( !identity_.valid() ) return Status::failure( Error::invalid_argument );
        if ( state_ != TaskState::created && state_ != TaskState::ready ) {
            return Status::failure( Error::invalid_state );
        }

        state_ = TaskState::running;

        const Status status = execute();

        // Failure describes how the task ended; it does not resurrect the task.
        state_ = TaskState::stopped;
        return status;
    }

protected:
    virtual Status execute() = 0;

private:
    Identity identity_{};
    Priority priority_{ Priority::normal };
    TaskState state_{ TaskState::created };
};

class Scheduler : public Service {
public:

    Status schedule( Task& task ) {
        if ( !task.identity().valid() ) return Status::failure( Error::invalid_argument );
        if ( task.state() == TaskState::running || task.state() == TaskState::stopped ) {
            return Status::failure( Error::invalid_state );
        }

        return enqueue( task );
    }

    Status cancel( Identity task ) {
        if ( !task.valid() ) return Status::failure( Error::invalid_argument );
        return remove( task );
    }

protected:
    // The caller retains ownership. A scheduled Task must outlive the scheduler
    // entry or be cancelled before destruction.
    virtual Status enqueue( Task& task ) = 0;
    virtual Status remove( Identity task ) = 0;
};

enum class ApplicationState : std::uint8_t {
    installed,
    running,
    suspended,
    stopped,
};

class Application : public Service {
public:

    Application( Identity identity, Version version ) : identity_( identity ), version_( version ) {}

    Identity identity() const { return identity_; }

    Version version() const { return version_; }

    ApplicationState state() const { return state_; }

    Status launch() {
        if ( !identity_.valid() ) return Status::failure( Error::invalid_argument );
        if ( state_ == ApplicationState::running ) {
            return Status::failure( Error::invalid_state );
        }

        const Status status = start_runtime();
        if ( status ) state_ = ApplicationState::running;
        return status;
    }

    Status stop() {
        if ( state_ != ApplicationState::running && state_ != ApplicationState::suspended ) {
            return Status::failure( Error::invalid_state );
        }

        const Status status = stop_runtime();
        if ( status ) state_ = ApplicationState::stopped;
        return status;
    }

protected:
    virtual Status start_runtime() = 0;
    virtual Status stop_runtime() = 0;

private:
    Identity identity_{};
    Version version_{};
    ApplicationState state_{ ApplicationState::installed };
};

// ----------------------------------------------------------------------------
// Power, watchdog, boot, and diagnostics
// ----------------------------------------------------------------------------

enum class PowerMode : std::uint8_t { active, idle, sleep, deep_sleep, off };

class PowerManager : public Service {
public:

    PowerMode mode() const { return mode_; }

    Status enter( PowerMode requested ) {
        if ( requested == mode_ ) return Status::failure( Error::invalid_state );

        const Status status = enter_mode( requested );
        if ( status ) mode_ = requested;
        return status;
    }

protected:
    virtual Status enter_mode( PowerMode mode ) = 0;

private:
    PowerMode mode_{ PowerMode::active };
};

class Watchdog : public Service {
public:

    bool armed() const { return armed_; }

    Status start( Duration timeout ) {
        if ( !timeout.positive() ) return Status::failure( Error::invalid_argument );
        if ( armed_ ) return Status::failure( Error::busy );

        const Status status = arm_watchdog( timeout );
        if ( status ) armed_ = true;
        return status;
    }

    Status feed() {
        if ( !armed_ ) return Status::failure( Error::invalid_state );
        return kick_watchdog();
    }

    Status stop() {
        if ( !armed_ ) return Status::failure( Error::invalid_state );

        const Status status = disarm_watchdog();
        if ( status ) armed_ = false;
        return status;
    }

protected:
    virtual Status arm_watchdog( Duration timeout ) = 0;
    virtual Status kick_watchdog() = 0;
    virtual Status disarm_watchdog() = 0;

private:
    bool armed_{ false };
};

enum class Severity : std::uint8_t { trace, debug, info, warning, error, fatal };

struct LogEntry {
    Severity severity{ Severity::info };
    Timestamp time{};
    Text message{};
};

class Logger : public Service {
public:

    explicit Logger( Severity threshold ) : threshold_( threshold ) {}

    Severity threshold() const { return threshold_; }

    void threshold( Severity value ) { threshold_ = value; }

    Status write( const LogEntry& entry ) {
        if ( !entry.message.valid() || entry.message.empty() ) {
            return Status::failure( Error::invalid_argument );
        }

        if ( static_cast<std::uint8_t>( entry.severity ) < static_cast<std::uint8_t>( threshold_ ) ) {
            return Status::success(); // Filtering is intentional, not a failure.
        }

        return emit( entry );
    }

protected:
    virtual Status emit( const LogEntry& entry ) = 0;

private:
    Severity threshold_{ Severity::info };
};

struct BootImage {
    ConstBytes bytes{};
    ConstBytes signature{};
};

class BootManager : public Service {
public:

    Status boot( const BootImage& image ) {
        if ( !image.bytes.valid() || image.bytes.empty() || !image.signature.valid() ||
            image.signature.empty() ) {
            return Status::failure( Error::invalid_argument );
        }

        const Result<bool> verified = verify( image );
        if ( !verified ) return Status::failure( verified.error );
        if ( !verified.value ) return Status::failure( Error::permission_denied );
        return transfer_control( image );
    }

protected:
    virtual Result<bool> verify( const BootImage& image ) = 0;
    virtual Status transfer_control( const BootImage& image ) = 0;
};

} // namespace pocketos::contracts
