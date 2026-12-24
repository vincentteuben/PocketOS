//
//  ##### ##### #   # ##### #   #
//  #     #     ##  #   #    # #
//  ####  ####  # # #   #     #
//  #     #     #  ##   #    # #
//  #     ##### #   # ##### #   #
//
//  PocketOS - fenix - island
//

#pragma once
// Original low-poly island for FENIX, by Team Dushi. MIT within PocketOS.
// Several models share one small depth buffer, rendered in bands.
// Includes
#include "graphics/fenix/crown_cube.h"
#include "render_probe.h"
#include "graphics/engine_runtime.h"
#include "graphics/rgb565_span.h"

namespace pocketos_fenix {
class Island {
public:
    // At least one full row is needed; more rows mean fewer passes.
    static constexpr size_t depth_pixels = 48000;
    // Every member starts at zero, so a static island takes no image space.
    float yaw = 0;

    void restart( float at = 0 ) { seconds_ = at; }

    // All motion repeats within half an hour, so the clock can wrap unseen.
    void advance( float dt ) {
        seconds_ += dt;
        if ( seconds_ >= period ) seconds_ -= period;
    }

    bool render( uint16_t* pixels, int w, int h, RenderProbe probe = {} ) {
        return render( pixels, w, h, depth_pixels, probe );
    }

    // The available depth can be lowered to check that bands do not show.
    bool render( uint16_t* pixels, int w, int h, size_t depth_limit, RenderProbe probe = {} ) {
        if ( !pixels || w <= 0 || h <= 0 || depth_limit > depth_pixels || size_t( w ) > depth_limit )
            return false;

        if ( !land_ ) build_land();
        build_sea();

        // One day lasts ninety seconds and starts in the morning.
        const float sun = .7f + phase( 20 );
        const float height = sinf( sun );
        const float day = smooth( -.15f, .3f, height );
        const float dusk = 1 - smooth( 0, height > 0 ? .55f : .3f, fabsf( height ) );

        paint_palette( day, dusk );
        paint_sky( pixels, w, h, day, dusk );

        fenix::config_t cfg{};

        // At night the moon stands opposite the sun. Direct light fades out
        // while they trade places, so the change of direction is not visible.
        const float side = height >= 0 ? 1.f : -1.f;

        cfg.light = { cosf( sun ) * side, fabsf( height ) + .25f, -.45f };
        cfg.intensity = smooth( 0, .25f, fabsf( height ) );
        cfg.ambient = mix( .36f, .66f, dusk );

        const float distance = 11.5f, pitch = .32f + .1f * sinf( phase( 49 ) );
        fenix::camera_t cam{};

        cam.focal_length = 78;
        if ( w < h ) cam.focal_length *= float( w ) / h;
        cam.rotate = { pitch, yaw, 0 };
        cam.pos = { -distance * cosf( pitch ) * sinf( yaw ), .75f + distance * sinf( pitch ),
            -distance * cosf( pitch ) * cosf( yaw ) };

        const fenix::texture_t colors{ palette_, palette_size, palette_size, 1 };
        const fenix::model_t land{ land_, faces_, {} }, sea{ sea_, faces_ + land_capacity, {} };
        fenix::model_t boat{ boat_, faces_ + land_capacity + sea_capacity, {} };
        const float course = phase( 46 );

        boat.trans.translate = {
            cosf( course ) * 4.35f, wave( 4.35f, course ) + .02f, sinf( course ) * 4.35f };
        boat.trans.rotate = { .06f * sinf( phase( 372 ) ), -course, .08f * sinf( phase( 315 ) ) };

        fenix::model_t crown{ 12, fenix::crown_cube_faces, {} };
        crown.trans.scale = { .42f, .42f, .42f };
        crown.trans.translate = { -.7f, 3.15f + .1f * sinf( phase( 401 ) ), .5f };
        crown.trans.rotate = { .35f, phase( 201 ), 0 };

        // Each model is transformed, lit and near-clipped once per frame.
        // The small depth buffer still serves one band at a time.
        // Model preparation and rasterization are a single engine timing;
        // scene generation and sky remain app work, not engine time.
        RenderScope engine( probe, RenderStage::Fenix );
        fenix::prepared_model_t prepared_land{ prepared_, land_capacity };
        fenix::prepared_model_t prepared_sea{ prepared_ + land_capacity, sea_capacity };
        fenix::prepared_model_t prepared_boat{ prepared_ + land_capacity + sea_capacity, boat_capacity };
        fenix::prepared_model_t prepared_crown{
            prepared_ + land_capacity + sea_capacity + boat_capacity, 12 };

        if ( !fenix::fenix3d_prepare_model( cfg, w, h, land, cam, prepared_land ) ||
            !fenix::fenix3d_prepare_model( cfg, w, h, sea, cam, prepared_sea ) ||
            !fenix::fenix3d_prepare_model( cfg, w, h, boat, cam, prepared_boat ) ||
            !fenix::fenix3d_prepare_model( cfg, w, h, crown, cam, prepared_crown ) )
            return false;

        const int band = int( depth_limit / size_t( w ) );

        for ( int y = 0; y < h; y += band ) {
            const int rows = h - y < band ? h - y : band;
            const fenix::surface_t part{
                pixels + size_t( y ) * w, size_t( rows ) * w, w, rows, w, w, h, 0, y };
            const auto draw = [&]( const fenix::prepared_model_t& model, const fenix::texture_t& texture,
                                  bool first ) {
                cfg.clear_depth = first;
                return fenix::fenix3d_render_prepared( cfg, part, model, &texture, depth_, depth_pixels );
            };

            if ( !draw( prepared_land, colors, true ) || !draw( prepared_sea, colors, false ) ||
                !draw( prepared_boat, colors, false ) ||
                !draw( prepared_crown, fenix::crown_texture, false ) )
                return false;
        }

        return true;
    }

private:
    using Point = fenix::vertex_3d_t;

    enum Color : uint8_t {
        Deep,
        Water,
        Shallow,
        Foam,
        Sand,
        Dune,
        Grass,
        Bush,
        Rock,
        Peak,
        Wood,
        Leaf,
        White,
        Red,
        Yellow,
        Lamp
    };

    static constexpr int palette_size = 16;
    static constexpr int sectors = 32, land_rings = 9, sea_rings = 7;
    static constexpr uint32_t land_capacity = 1100, sea_capacity = sectors * ( 2 * sea_rings + 1 ),
                              boat_capacity = 24;
    static constexpr float turn = 6.2831853f, sea_radius = 5.4f, period = 1800;

    // Angle of a motion that repeats a whole number of times per period.
    float phase( int cycles ) const { return seconds_ * ( cycles * turn / period ); }


    static float clamp01( float x ) { return x > 0 ? ( x < 1 ? x : 1 ) : 0; }

    static float smooth( float low, float high, float x ) {
        x = clamp01( ( x - low ) / ( high - low ) );
        return x * x * ( 3 - 2 * x );
    }

    static float mix( float a, float b, float t ) { return a + ( b - a ) * t; }

    void add( uint32_t start, uint32_t capacity, uint32_t& count, Point a, Point b, Point c, Point inside,
        Color color ) {
        if ( count >= capacity ) return;

        const Point u{ b.x - a.x, b.y - a.y, b.z - a.z }, v{ c.x - a.x, c.y - a.y, c.z - a.z };
        Point n{ u.y * v.z - u.z * v.y, u.z * v.x - u.x * v.z, u.x * v.y - u.y * v.x };

        // Normals point away from a point inside the shape.
        if ( n.x * ( a.x - inside.x ) + n.y * ( a.y - inside.y ) + n.z * ( a.z - inside.z ) < 0 )
            n = { -n.x, -n.y, -n.z };

        const fenix::vertex_2d_t tc{ ( float( color ) + .5f ) / ( palette_size - 1 ), 0 };
        faces_[start + count++] = { { a, tc }, { b, tc }, { c, tc }, n };
    }

    void land( Point a, Point b, Point c, Point inside, Color color ) {
        add( 0, land_capacity, land_, a, b, c, inside, color );
    }

    // Straight or leaning cone section with a closed top.
    void trunk( Point base, Point top, float r0, float r1, int sides, Color color, Color lid ) {
        const Point middle{ ( base.x + top.x ) * .5f, ( base.y + top.y ) * .5f, ( base.z + top.z ) * .5f };
        for ( int i = 0; i < sides; ++i ) {
            const float a = turn * i / sides, b = turn * ( ( i + 1 ) % sides ) / sides;
            const Point p{ base.x + cosf( a ) * r0, base.y, base.z + sinf( a ) * r0 },
                q{ base.x + cosf( b ) * r0, base.y, base.z + sinf( b ) * r0 };
            const Point s{ top.x + cosf( a ) * r1, top.y, top.z + sinf( a ) * r1 },
                t{ top.x + cosf( b ) * r1, top.y, top.z + sinf( b ) * r1 };

            land( p, q, s, middle, color );

            if ( r1 > 0 ) {
                land( q, t, s, middle, color );
                land( s, t, top, middle, lid );
            }
        }
    }

    void box( Point low, Point high, Color color ) {
        const Point middle{ ( low.x + high.x ) * .5f, ( low.y + high.y ) * .5f, ( low.z + high.z ) * .5f };
        const auto corner = [&]( int i ) {
            return Point{ i & 1 ? high.x : low.x, i & 2 ? high.y : low.y, i & 4 ? high.z : low.z };
        };
        static constexpr uint8_t sides[6][4] = {
            { 0, 1, 3, 2 }, { 4, 5, 7, 6 }, { 0, 1, 5, 4 }, { 2, 3, 7, 6 }, { 0, 2, 6, 4 }, { 1, 3, 7, 5 } };

        for ( const auto& s : sides ) {
            land( corner( s[0] ), corner( s[1] ), corner( s[2] ), middle, color );
            land( corner( s[0] ), corner( s[2] ), corner( s[3] ), middle, color );
        }
    }

    void leaf( Point root, float angle, float length, float width, float drop, Color color ) {
        const float c = cosf( angle ), s = sinf( angle );
        const Point mid{ root.x + c * length * .55f, root.y + length * .16f, root.z + s * length * .55f };
        const Point tip{ root.x + c * length, root.y - drop, root.z + s * length };
        const Point left{ mid.x - s * width, mid.y - .04f, mid.z + c * width },
            right{ mid.x + s * width, mid.y - .04f, mid.z - c * width };

        // Seen from above and from below.
        for ( float side = -9; side <= 9; side += 18 ) {
            const Point inside{ mid.x, mid.y + side, mid.z };
            land( root, left, right, inside, color );
            land( left, tip, right, inside, color );
        }
    }

    void palm( float x, float z, float lean, float height ) {
        const float y = ground( x, z );
        const Point bend{ x + lean * .35f, y + height * .55f, z },
            top{ x + lean, y + height, z + lean * .2f };

        trunk( { x, y - .05f, z }, bend, .07f, .05f, 5, Wood, Wood );
        trunk( bend, top, .05f, .035f, 5, Wood, Wood );

        for ( int i = 0; i < 7; ++i )
            leaf( top, turn * i / 7 + x, .8f, .13f, .22f, i & 1 ? Leaf : Bush );
    }

    // The trade wind bends a divi-divi tree towards the south-west.
    void divi( float x, float z ) {
        const float y = ground( x, z );
        const Point knee{ x - .12f, y + .38f, z }, top{ x - .5f, y + .62f, z - .08f };

        trunk( { x, y - .05f, z }, knee, .09f, .07f, 5, Wood, Wood );
        trunk( knee, top, .07f, .04f, 5, Wood, Wood );

        const Point crown{ top.x - .32f, top.y + .08f, top.z };

        for ( int i = 0; i < 8; ++i ) {
            const float a = turn * i / 8, b = turn * ( ( i + 1 ) % 8 ) / 8;
            const Point p{ crown.x + cosf( a ) * .62f, crown.y, crown.z + sinf( a ) * .3f },
                q{ crown.x + cosf( b ) * .62f, crown.y, crown.z + sinf( b ) * .3f };

            land( p, q, { crown.x - .1f, crown.y + .24f, crown.z }, crown, i & 1 ? Leaf : Bush );
            land(
                p, q, { crown.x + .1f, crown.y - .08f, crown.z }, { crown.x, crown.y + .1f, crown.z }, Bush );
        }
    }

    static float ground( float x, float z ) {
        const float r = sqrtf( x * x + z * z );
        const float shore = 1 - smooth( 2.1f, 3.7f, r + .28f * sinf( 3 * atan2f( z, x ) + .8f ) );

        // One steep hill on a low, dry island.
        const float hx = x + .7f, hz = z - .5f, hill = 1 - smooth( 0, 1.45f, sqrtf( hx * hx + hz * hz ) );

        return -.4f + .72f * shore + 1.55f * hill * hill + .05f * sinf( 4.1f * x ) * sinf( 3.7f * z ) * shore;
    }

    float wave( float r, float angle ) const {
        return .055f * sinf( 2.1f * r - phase( 487 ) + 2 * sinf( angle ) ) +
            .035f * sinf( 5 * angle + phase( 315 ) + r );
    }

    void build_land() {
        const auto point = []( int ring, int sector ) {
            const float r = 3.8f * ring / land_rings,
                        a = turn * ( ( sector % sectors ) + ( ring & 1 ) * .5f ) / sectors;
            const float x = cosf( a ) * r, z = sinf( a ) * r;

            return Point{ x, ground( x, z ), z };
        };
        const auto shade = []( Point a, Point b, Point c, int seed ) {
            const float y = ( a.y + b.y + c.y ) / 3;
            const bool alternate = ( seed * 7 + seed / 3 ) % 3 == 0;

            if ( y < .14f ) return Sand;
            if ( y < .3f ) return alternate ? Sand : Dune;
            if ( y < .62f ) return alternate ? Bush : Grass;
            return y < 1.15f ? Rock : Peak;
        };
        int seed = 0;

        for ( int ring = 0; ring < land_rings; ++ring )
            for ( int i = 0; i < sectors; ++i ) {
                const Point a = point( ring, i ), b = point( ring, i + 1 ), c = point( ring + 1, i ),
                            d = point( ring + 1, i + 1 );
                const Point below{ a.x, -9, a.z };

                if ( ring & 1 ) {
                    land( a, c, d, below, shade( a, c, d, ++seed ) );
                    land( a, d, b, below, shade( a, d, b, ++seed ) );
                } else {
                    if ( ring ) land( a, c, b, below, shade( a, c, b, ++seed ) );
                    land( b, c, d, below, shade( b, c, d, ++seed ) );
                }
            }

        // Lighthouse on the north-west point.
        const float lx = -2.15f, lz = -1.35f, ly = ground( lx, lz );
        trunk( { lx, ly - .1f, lz }, { lx, ly + .5f, lz }, .25f, .215f, 10, White, White );
        trunk( { lx, ly + .5f, lz }, { lx, ly + .85f, lz }, .215f, .185f, 10, Red, Red );
        trunk( { lx, ly + .85f, lz }, { lx, ly + 1.3f, lz }, .185f, .15f, 10, White, White );
        trunk( { lx, ly + 1.3f, lz }, { lx, ly + 1.35f, lz }, .23f, .23f, 10, Red, Red );
        trunk( { lx, ly + 1.35f, lz }, { lx, ly + 1.55f, lz }, .11f, .11f, 8, Lamp, Lamp );
        trunk( { lx, ly + 1.55f, lz }, { lx, ly + 1.75f, lz }, .17f, 0, 8, Red, Red );

        // A cunucu house with a tiled roof.
        const float hx = 1.05f, hz = -.95f, hy = ground( hx, hz ) - .06f;
        box( { hx - .36f, hy, hz - .24f }, { hx + .36f, hy + .36f, hz + .24f }, Yellow );
        box( { hx - .07f, hy, hz - .255f }, { hx + .07f, hy + .25f, hz - .235f }, Wood );

        const Point eave[] = { { hx - .44f, hy + .35f, hz - .32f }, { hx + .44f, hy + .35f, hz - .32f },
            { hx + .44f, hy + .35f, hz + .32f }, { hx - .44f, hy + .35f, hz + .32f } };
        const Point ridge[] = { { hx - .24f, hy + .62f, hz }, { hx + .24f, hy + .62f, hz } },
                    attic{ hx, hy + .4f, hz };

        land( eave[0], eave[1], ridge[1], attic, Red );
        land( eave[0], ridge[1], ridge[0], attic, Red );
        land( eave[2], eave[3], ridge[0], attic, Red );
        land( eave[2], ridge[0], ridge[1], attic, Red );
        land( eave[1], eave[2], ridge[1], attic, Red );
        land( eave[3], eave[0], ridge[0], attic, Red );
        divi( .35f, -1.75f );
        divi( 2.f, .55f );
        palm( 1.75f, -.35f, .35f, 1.25f );
        palm( 1.35f, 1.35f, -.3f, 1.1f );
        palm( -.4f, -2.2f, -.28f, 1.f );
        palm( .6f, 2.1f, .3f, 1.2f );
        build_boat();
    }

    void build_boat() {
        const uint32_t start = land_capacity + sea_capacity;
        const auto put = [&]( Point a, Point b, Point c, Point inside, Color color ) {
            add( start, boat_capacity, boat_, a, b, c, inside, color );
        };
        const Point bow{ 0, .16f, .46f }, left{ -.16f, .14f, -.28f }, right{ .16f, .14f, -.28f },
            keel{ 0, -.1f, -.05f }, deck{ 0, .08f, 0 };

        put( bow, left, keel, deck, Wood );
        put( bow, right, keel, deck, Wood );
        put( left, right, keel, deck, Wood );
        put( bow, left, right, keel, White );

        // Sails are flat, so they need both sides.
        for ( float side = -9; side <= 9; side += 18 ) {
            put( { 0, .18f, .04f }, { 0, .98f, .02f }, { .05f, .2f, -.34f }, { side, .4f, 0 }, White );
            put( { 0, .18f, .08f }, { 0, .84f, .05f }, { .03f, .2f, .42f }, { side, .4f, 0 }, Yellow );
        }
    }

    void build_sea() {
        sea_ = 0;

        // Only the wave's time-dependent phase changes. Keep the two
        // angular rings' exact trig values (and original arithmetic order)
        // so the six additional rings and subsequent frames reuse them.
        if ( !sea_angles_ready_ ) {
            for ( int parity = 0; parity < 2; ++parity )
                for ( int i = 0; i < sectors; ++i ) {
                    const float a = turn * ( i + parity * .5f ) / sectors;
                    sea_angles_[parity][i] = { a, cosf( a ), sinf( a ) };
                }
            sea_angles_ready_ = true;
        }

        const float phase1 = phase( 487 ), phase2 = phase( 315 );
        Point points[sea_rings + 1][sectors];

        for ( int ring = 0; ring <= sea_rings; ++ring ) {
            const float r = mix( 2.2f, sea_radius, float( ring ) / sea_rings );
            for ( int i = 0; i < sectors; ++i ) {
                const auto& a = sea_angles_[ring & 1][i];
                const float y =
                    .055f * sinf( 2.1f * r - phase1 + 2 * a.sine ) + .035f * sinf( 5 * a.angle + phase2 + r );

                points[ring][i] = { a.cosine * r, y, a.sine * r };
            }
        }

        const auto put = [&]( Point a, Point b, Point c, Point inside, Color color ) {
            add( land_capacity, sea_capacity, sea_, a, b, c, inside, color );
        };
        const auto shade = [&]( Point a, Point b, Point c ) {
            // The sea face's X/Z centroid is fixed, only Y waves. Cache
            // the exact static ground height; never repeat its trig per frame.
            if ( !sea_ground_ready_ ) {
                const float x = ( a.x + b.x + c.x ) / 3, z = ( a.z + b.z + c.z ) / 3;
                sea_ground_[sea_] = ground( x, z );
            }

            const float y = ( a.y + b.y + c.y ) / 3, depth = y - sea_ground_[sea_];
            return depth < .1f ? Foam : depth < .3f ? Shallow : depth < .41f ? Water : Deep;
        };

        for ( int ring = 0; ring < sea_rings; ++ring )
            for ( int i = 0; i < sectors; ++i ) {
                const int next = ( i + 1 ) % sectors;
                const Point a = points[ring][i], b = points[ring][next], c = points[ring + 1][i],
                            d = points[ring + 1][next];
                const Point below{ a.x, -9, a.z };

                if ( ring & 1 ) {
                    put( a, c, d, below, shade( a, c, d ) );
                    put( a, d, b, below, shade( a, d, b ) );
                } else {
                    put( a, c, b, below, shade( a, c, b ) );
                    put( b, c, d, below, shade( b, c, d ) );
                }
            }

        // The water is a cut-out block that narrows to a point below.
        for ( int i = 0; i < sectors; ++i )
            put( points[sea_rings][i], points[sea_rings][( i + 1 ) % sectors], { 0, -2.3f, 0 },
                { 0, -.5f, 0 }, i & 1 ? Deep : Water );

        sea_ground_ready_ = true;
    }

    struct Rgb {
        float r, g, b;
    };

    static Rgb blend( Rgb a, Rgb b, float t ) {
        return { mix( a.r, b.r, t ), mix( a.g, b.g, t ), mix( a.b, b.b, t ) };
    }

    static uint16_t pack( Rgb c, float dither = .5f ) {
        const auto level = [&]( float value, int top ) {
            const int v = int( clamp01( value / 255.f ) * top + dither );
            return v > top ? top : v;
        };
        return uint16_t( ( level( c.r, 31 ) << 11 ) | ( level( c.g, 63 ) << 5 ) | level( c.b, 31 ) );
    }

    // The light has no colour of its own, so sunset and night tint the palette.
    void paint_palette( float day, float dusk ) {
        static constexpr Rgb base[palette_size] = { { 14, 92, 150 }, { 22, 140, 186 }, { 64, 196, 204 },
            { 226, 248, 244 }, { 246, 222, 164 }, { 226, 190, 122 }, { 128, 168, 74 }, { 74, 128, 62 },
            { 152, 120, 92 }, { 186, 152, 120 }, { 122, 84, 56 }, { 58, 150, 78 }, { 250, 248, 240 },
            { 222, 68, 56 }, { 250, 196, 64 }, { 255, 240, 170 } };
        Rgb tint = blend( { .30f, .38f, .62f }, { 1, 1, 1 }, day );

        tint = blend( tint, { 1.05f, .72f, .55f }, dusk * .65f );

        for ( int i = 0; i < palette_size; ++i )
            palette_[i] = pack( { base[i].r * tint.r, base[i].g * tint.g, base[i].b * tint.b } );

        palette_[Lamp] = pack( blend( { 255, 226, 110 }, { 236, 240, 232 }, day ) );
    }

    static void paint_sky( uint16_t* pixels, int w, int h, float day, float dusk ) {
        Rgb top = blend( { 8, 12, 38 }, { 58, 142, 214 }, day ),
            low = blend( { 30, 38, 84 }, { 190, 228, 240 }, day );
        top = blend( top, { 88, 64, 132 }, dusk * .6f );
        low = blend( low, { 255, 158, 96 }, dusk * .85f );

        static constexpr float pattern[2][2] = { { .125f, .625f }, { .875f, .375f } };

        for ( int y = 0; y < h; ++y ) {
            const Rgb row = blend( top, low, float( y ) / h );
            const uint16_t color[2] = { pack( row, pattern[y & 1][0] ), pack( row, pattern[y & 1][1] ) };

            pocketos_graphics::fill_rgb565_pattern(
                pixels + size_t( y ) * w, size_t( w ), color[0], color[1] );
        }

        const float dark = 1 - day - dusk * .5f;
        if ( dark <= .05f ) return;

        const uint16_t star = pack( blend( low, { 255, 255, 255 }, dark ) );
        uint32_t seed = 297;

        for ( int i = 0; i < 90; ++i ) {
            seed = seed * 1664525u + 1013904223u;

            const int x = int( ( seed >> 8 ) % uint32_t( w ) );
            seed = seed * 1664525u + 1013904223u;

            const int y = int( ( seed >> 8 ) % uint32_t( h ) );
            pixels[size_t( y ) * w + x] = star;
        }
    }

    fenix::triangle_face_t faces_[land_capacity + sea_capacity + boat_capacity] = {};
    fenix::prepared_face_t prepared_[land_capacity + sea_capacity + boat_capacity + 12] = {};
    float depth_[depth_pixels] = {};
    uint16_t palette_[palette_size] = {};
    float sea_ground_[sea_capacity] = {};

    struct SeaAngle {
        float angle, cosine, sine;
    };

    SeaAngle sea_angles_[2][sectors] = {};
    bool sea_ground_ready_ = false, sea_angles_ready_ = false;
    float seconds_ = 0;
    uint32_t land_ = 0, sea_ = 0, boat_ = 0;
};
}
