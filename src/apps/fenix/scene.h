//
//  ##### ##### #   # ##### #   #
//  #     #     ##  #   #    # #
//  ####  ####  # # #   #     #
//  #     #     #  ##   #    # #
//  #     ##### #   # ##### #   #
//
//  PocketOS - fenix - scene
//

#pragma once
// Includes
#include "graphics/fenix/crown_cube.h"
#include "render_probe.h"
#include "graphics/rgb565_display.h"
#include "graphics/rasta/include/rasta.h"
#include "graphics/kehmra/include/kehmra.h"

namespace pocketos_fenix {
using pocketos_graphics::native::Rasta;
using pocketos_graphics::native::Kehmra;
using pocketos_graphics::native::KehmraPaint;
using pocketos_graphics::native::KehmraStatus;

struct Scene {
    int w, h;
    float angle_x, angle_y;
    bool paths;
    RenderProbe probe{};
};

inline bool render( void* user, uint16_t* pixels ) {
    auto& scene = *static_cast<Scene*>( user );
    const int w = scene.w, h = scene.h;
    pocketos_graphics::RGB565Display raster( pixels, size_t( w ) * h, w, h, w );

    if ( !raster.valid() ) return false;

    Rasta rasta( raster );

    {
        RenderScope scope( scene.probe, RenderStage::ClearCopy );
        rasta.clear( 0x8410 );
    }

    if ( scene.paths ) {
        // Native RASTA and KEHMRA verification on the same RGB565 framebuffer.
        // No RGBA shadow buffer, SVG parser or platform rendering.
        int side = w < h ? w : h, unit = side / 8;
        if ( unit < 1 ) unit = 1;

        {
            RenderScope scope( scene.probe, RenderStage::Rasta );
            rasta.fill_rect( w / 2 - 3 * unit, h / 2 - unit, 2 * unit, 2 * unit, 0xf800 );
            rasta.fill_circle( w / 2 + 2 * unit, h / 2, unit, 0x07e0 );
        }

        RenderScope scope( scene.probe, RenderStage::Kehmra );
        pocketos_graphics::RGB565Display rgba( pixels, size_t( w ) * h, w, h, w, true );
        Kehmra vector( rgba );
        KehmraPaint paint;

        paint.fill = 0xffd500ff;
        vector.begin_path();
        vector.move_to( w * .5f - unit, h * .5f + unit );
        vector.quadratic_to( w * .5f, h * .5f - 3 * unit, w * .5f + unit, h * .5f + unit );
        vector.close_path();
        vector.draw_path( paint );
        return vector.status() == KehmraStatus::ok;
    }

    fenix::model_t model{ 12, fenix::crown_cube_faces, {} };
    model.trans.rotate = { scene.angle_x, scene.angle_y, 0 };

    fenix::camera_t cam{};
    cam.focal_length = 90.f;

    // Original validation camera, with portrait-safe square-pixel fit.
    if ( w < h ) cam.focal_length *= float( w ) / float( h );

    RenderScope scope( scene.probe, RenderStage::Fenix );
    return fenix::fenix3d_render_model(
        {}, { pixels, size_t( w ) * h, w, h, w }, model, &fenix::crown_texture, cam );
}
}
