//
//  #     # #   # #   # #   #
//  #     # ##  # #   #  # #
//  #     # # # # #   #   #
//  #     # #  ## #   #  # #
//  ##### # #   #  ###  #   #
//
//  PocketOS - linux console
//

// Includes
#include "shell.h"

#include <cerrno>
#include <csignal>
#include <poll.h>
#include <unistd.h>
#include <thread>

// Only a native VM identity is registered. There is no launcher or visual
// application; the existing VM lifecycle adapter still gets a real app scope.
PocketOSApp* pocket_os_default_apps( size_t& count ) {
    static PocketOSApp app = [] {
        PocketOSApp instance{};
        std::strcpy( instance.id, "VMHOST" );
        instance.description = "Headless PVM1 host";
        instance.permissions =
            PocketOSPermissionPeripherals | PocketOSPermissionStorageRead | PocketOSPermissionStorageWrite;
        instance.manifest = { "VM host", POCKETOS_VERSION, POCKETOS_VERSION, PocketOSCapabilityNone,
            PocketOSCapabilitySerial | PocketOSCapabilityStorage };
        return instance;
    }();

    count = 1;
    return &app;
}


namespace {
volatile std::sig_atomic_t interrupted = 0;

void interrupt( int signal ) {
    interrupted = signal;
}

// Linux canonical terminal input provides echo, backspace and Ctrl-D. Pipes
// use the identical bounded line reader, with no GUI or readline dependency.
class Input {
public:

    enum class Result { Wait, Line, End, Invalid, Error };

    Result next( std::string& line ) {
        if ( position_ == length_ ) {
            pollfd fd{ STDIN_FILENO, POLLIN, 0 };
            const int ready = poll( &fd, 1, 10 );

            if ( ready < 0 ) return errno == EINTR ? Result::Wait : Result::Error;
            if ( !ready ) return Result::Wait;
            if ( fd.revents & ( POLLNVAL | POLLERR ) ) return Result::Error;

            const auto received = read( STDIN_FILENO, buffer_, sizeof( buffer_ ) );
            if ( received < 0 ) return errno == EINTR || errno == EAGAIN ? Result::Wait : Result::Error;

            if ( !received ) {
                if ( invalid_ || !line_.empty() ) return finish( line );
                return Result::End;
            }

            position_ = 0;
            length_ = size_t( received );
        }

        while ( position_ < length_ ) {
            const char ch = buffer_[position_++];
            if ( ch == '\n' ) return finish( line );
            if ( ch == '\r' ) continue;

            if ( ch == 0 || line_.size() >= 4096 )
                invalid_ = true;
            else if ( !invalid_ )
                line_.push_back( ch );
        }

        return Result::Wait;
    }

private:

    Result finish( std::string& line ) {
        line.swap( line_ );
        line_.clear();

        const bool bad = invalid_;
        invalid_ = false;
        return bad ? Result::Invalid : Result::Line;
    }

    char buffer_[256]{};
    size_t position_ = 0, length_ = 0;
    std::string line_;
    bool invalid_ = false;
};


void prompt( bool tty ) {
    if ( tty ) {
        std::fputs( "PocketOS> ", stdout );
        std::fflush( stdout );
    }
}

void boot( PocketOS& os ) {
    // Let the real Core logging mailbox drain before the first prompt,
    // and publish the initial RTC and Registry telemetry.
    for ( int i = 0; i < 52 && !interrupted; ++i ) {
        os.loop();
        std::this_thread::sleep_for( std::chrono::milliseconds( 10 ) );
    }
}
}


// Boot a real PocketOS Core as an ordinary Linux process, not a simulator loop.
int main( void ) {
    std::signal( SIGINT, interrupt );
    std::signal( SIGTERM, interrupt );
    std::setvbuf( stdout, nullptr, _IOLBF, 0 );
    const bool tty = isatty( STDIN_FILENO );
    Input input;
    bool failed = false;

    while ( !interrupted ) {
        linux_console::Platform platform;
        PocketOS os( platform.make() );
        linux_console::Shell shell( os, platform );

        std::puts( "PocketOS " POCKETOS_VERSION_STRING " | linux_console | NO DISPLAY" );
        if ( !os.init() || os.state_->graphics.ready() ) {
            std::fputs( "ERROR: headless boot failed\n", stderr );
            return 1;
        }

        boot( os );
        prompt( tty );

        while ( !interrupted && !platform.reset && !shell.quit ) {
            os.loop();

            std::string line;
            const auto result = input.next( line );

            if ( result == Input::Result::End ) return failed && !tty ? 1 : 0;

            if ( result == Input::Result::Error ) {
                std::fputs( "ERROR: stdin read failed\n", stderr );
                return 1;
            }

            if ( result == Input::Result::Invalid ) {
                std::puts( "ERROR: invalid or oversized input line" );
                failed = true;
            } else if ( result == Input::Result::Line ) {
                if ( !shell.execute( line ) ) failed = true;
            } else
                continue;

            if ( !platform.reset && !shell.quit ) prompt( tty );
        }

        if ( !platform.reset || shell.quit ) break;
    }

    if ( interrupted ) return 128 + interrupted;
    return failed && !tty ? 1 : 0;
}
