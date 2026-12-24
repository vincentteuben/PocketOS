//
//  ####   ###   #### #   # ##### #####  ###   ####
//  #   # #   # #     #  #  #       #   #   # #
//  ####  #   # #     ###   ####    #   #   #  ###
//  #     #   # #     #  #  #       #   #   #     #
//  #      ###   #### #   # #####   #    ###  ####
//
//  PocketOS - pocketos - game
//

#pragma once

// Includes
#include "pocketos/app.h"

namespace pocketos::game {

using EntityId = uint8_t;
constexpr EntityId InvalidEntity = 0xFF;

struct Transform {
    float x = 0, y = 0, scale = 1, rotation = 0;
};

struct Velocity {
    float x = 0, y = 0;
};

struct Sprite {
    const PocketOSImage* image = nullptr;
    int width = 0, height = 0;
    uint16_t alpha_key = 0xF81F;
    int layer = 0;
};

struct Entity {
    bool alive = false;
    Transform transform;
    Velocity velocity;
    Sprite sprite;
};

class World final {
public:
    static constexpr int MaxEntities = 32;

    EntityId create() {
        for ( int i = 0; i < MaxEntities; ++i )
            if ( !entities_[i].alive ) {
                entities_[i] = Entity{};
                entities_[i].alive = true;
                return (EntityId)i;
            }
        return InvalidEntity;
    }

    Entity* get( EntityId id ) { return id < MaxEntities && entities_[id].alive ? &entities_[id] : nullptr; }

    void clear() {
        for ( auto& e : entities_ )
            e = Entity{};
    }

    void update( float dt ) {
        for ( auto& e : entities_ )
            if ( e.alive ) {
                e.transform.x += e.velocity.x * dt;
                e.transform.y += e.velocity.y * dt;
            }
    }

    void render( PocketOSAppContext& context ) {
        for ( int layer = 0; layer < 4; ++layer )
            for ( auto& e : entities_ )
                if ( e.alive && e.sprite.image && e.sprite.layer == layer ) {
                    const int w = (int)( e.sprite.width * e.transform.scale );
                    const int h = (int)( e.sprite.height * e.transform.scale );

                    context.draw_sprite( *e.sprite.image, (int)e.transform.x - w / 2,
                        (int)e.transform.y - h / 2, w, h, e.sprite.alpha_key, false, false,
                        (int)e.transform.rotation );
                }
    }

private:
    Entity entities_[MaxEntities] = {};
};

inline bool overlaps( const Entity& a, const Entity& b, float padding = 0 ) {
    const float aw = a.sprite.width * a.transform.scale * 0.5f - padding;
    const float ah = a.sprite.height * a.transform.scale * 0.5f - padding;
    const float bw = b.sprite.width * b.transform.scale * 0.5f - padding;
    const float bh = b.sprite.height * b.transform.scale * 0.5f - padding;
    const float dx = a.transform.x - b.transform.x;
    const float dy = a.transform.y - b.transform.y;

    return ( dx < 0 ? -dx : dx ) < aw + bw && ( dy < 0 ? -dy : dy ) < ah + bh;
}

} // namespace pocketos::game
