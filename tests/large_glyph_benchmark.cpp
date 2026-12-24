//
//  ##### #####  #### #####
//    #   #     #       #
//    #   ####   ###    #
//    #   #         #   #
//    #   ##### ####    #
//
//  PocketOS - test - large glyph benchmark
//

// Includes
#include "pocketos/internal.h"
#include <chrono>
#include <cstdio>
#include <vector>
int main() {
    using namespace pocketos;
    const int profiles[][3] = { { 720, 1280, 84 }, { 1280, 720, 121 } };

    for ( const auto& p : profiles ) {
        const int W = p[0], H = p[1], h = p[2];
        constexpr int rounds = 600;
        std::vector<uint16_t> fb( static_cast<size_t>( W ) * H );
        Graphics g;

        g.attach( fb.data(), fb.size(), W, H );

        const auto run = [&]( int i ) {
            g.begin_frame();
            g.clear( 0xffff );

            char label[32];
            std::snprintf( label, sizeof label, "%d.%d FPS", 8 + ( i / 10 ) % 3, i % 10 );
            g.text_at_height( 25, 65, PocketOSTextSize::Normal, h, 0x0000, label );
        };

        for ( int i = 0; i < 60; ++i )
            run( i );

        const auto start = std::chrono::steady_clock::now();

        for ( int i = 0; i < rounds; ++i )
            run( i );

        const auto elapsed =
            std::chrono::duration<double, std::micro>( std::chrono::steady_clock::now() - start ).count();
        uint64_t hash = 1469598103934665603ull;

        for ( uint16_t pixel : fb ) {
            hash ^= pixel;
            hash *= 1099511628211ull;
        }

        std::printf(
            "%dx%d height %d %.1f us/frame %016llx\n", W, H, h, elapsed / rounds, (unsigned long long)hash );
    }
}
