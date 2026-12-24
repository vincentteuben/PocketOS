#include "fenix3d.h"
#include "../engine_runtime.h"
#include "../rgb565_span.h"
#include <float.h>

namespace fenix {
namespace {
// Fenix original X/Y/Z rotation order and model transforms.
struct Rotation {
    float cx,sx,cy,sy,cz,sz;
    explicit Rotation(vertex_3d_t r):cx(cosf(r.x)),sx(sinf(r.x)),
        cy(cosf(r.y)),sy(sinf(r.y)),cz(cosf(r.z)),sz(sinf(r.z)){}
    vertex_3d_t apply(vertex_3d_t v)const {
        const float y=v.y*cx-v.z*sx,z=v.y*sx+v.z*cx;
        const float x=v.x*cy+z*sy;
        return {x*cz-y*sz,x*sz+y*cz,-v.x*sy+z*cy};
    }
    // Transpose: the exact opposite rotation, used to look through a camera.
    vertex_3d_t inverse(vertex_3d_t v)const {
        const float x=v.x*cz+v.y*sz,y=-v.x*sz+v.y*cz;
        const float z=x*sy+v.z*cy;
        return {x*cy-v.z*sy,y*cx+z*sx,-y*sx+z*cx};
    }
};
// Vertices are shared between faces. Out of line, every copy is rounded by the
// same instructions; inlined copies may fuse multiplies differently and drift
// apart by one bit, which is enough to open a seam.
[[gnu::noinline]] vertex_3d_t transform(vertex_3d_t v,const transformation_t& t,const Rotation& rotation){
    v=rotation.apply({v.x*t.scale.x,v.y*t.scale.y,v.z*t.scale.z});
    return {v.x+t.translate.x,v.y+t.translate.y,v.z+t.translate.z};
}
[[gnu::noinline]] vertex_3d_t to_view(vertex_3d_t v,const camera_t& c,const Rotation& rotation){
    return rotation.inverse({v.x-c.pos.x,v.y-c.pos.y,v.z-c.pos.z});
}
bool finite(vertex_3d_t v){return isfinite(v.x)&&isfinite(v.y)&&isfinite(v.z);}
// The camera/view projection constants are identical for every vertex.
// Hoist their divisions out of the triangle loop without changing rounding.
struct Projection {
    float center_x,center_y,focal,near_z;
    Projection(const camera_t& c,const surface_t& s):center_x(s.view_width*.5f),
        center_y(s.view_height*.5f),focal(.5f*s.view_height*c.focal_length/c.sensor_height),near_z(c.near_plane){}
};
[[gnu::noinline]] bool project(vertex_3d_t& v,const Projection& p){
    if(!finite(v)||v.z<p.near_z)return false;
    // Original projection: square pixels, sensor height establishes focal scale.
    v={p.center_x+v.x*p.focal/v.z,p.center_y-v.y*p.focal/v.z,v.z};
    return finite(v);
}
// Clip in camera space before projecting. The near plane can produce at
// most four vertices; interpolate UVs on the 3D edge (not in screen space).
// Order the intersection from low Z to high Z so shared edges compute the
// same position regardless of the adjacent face's winding.
[[gnu::noinline]] bool intersect_near(triangle_point_t a,triangle_point_t b,float near_z,triangle_point_t& out){
    if(a.pos.z>b.pos.z){const auto tmp=a;a=b;b=tmp;}
    const float dz=b.pos.z-a.pos.z;
    if(!isfinite(dz)||dz<=0)return false;
    const float t=(near_z-a.pos.z)/dz;
    const float keep=1.f-t;
    out={{a.pos.x*keep+b.pos.x*t,a.pos.y*keep+b.pos.y*t,near_z},
         {a.tc.u*keep+b.tc.u*t,a.tc.v*keep+b.tc.v*t}};
    return finite(out.pos)&&isfinite(out.tc.u)&&isfinite(out.tc.v);
}
unsigned clip_near(const triangle_face_t& face,float near_z,triangle_point_t (&out)[4]){
    const triangle_point_t in[]={face.v0,face.v1,face.v2};
    for(const auto& v:in)
        if(!finite(v.pos)||!isfinite(v.tc.u)||!isfinite(v.tc.v))return 0;
    // Most faces are fully in front of the near plane. Keep their exact
    // winding/vertex order; only intersect edges when clipping is needed.
    if(in[0].pos.z>=near_z&&in[1].pos.z>=near_z&&in[2].pos.z>=near_z){
        out[0]=in[0];out[1]=in[1];out[2]=in[2];return 3;
    }
    if(in[0].pos.z<near_z&&in[1].pos.z<near_z&&in[2].pos.z<near_z)return 0;
    unsigned n=0;
    for(unsigned i=0;i<3;++i){
        const auto& a=in[(i+2)%3];const auto& b=in[i];
        const bool ai=a.pos.z>=near_z,bi=b.pos.z>=near_z;
        // Exact-plane vertices already occur in the retained polygon.
        if(ai!=bi&&a.pos.z!=near_z&&b.pos.z!=near_z){
            if(!intersect_near(a,b,near_z,out[n]))return 0;
            ++n;
        }
        if(bi)out[n++]=b;
    }
    return n;
}
// NaN becomes low, so the result is always safe to convert to an integer.
// The largest and the smallest of two floats are one instruction each on the
// P4 and leave a NaN out, so no pixel waits for a compare and a branch.
float clamp(float x,float low,float high){return fminf(fmaxf(x,low),high);}
// 16.16 light level. 65536 leaves every channel unchanged.
uint16_t modulate_color(uint16_t c,uint32_t light){
    const uint32_t r=c>>11,g=(c>>5)&63,b=c&31;
    return uint16_t(((r*light>>16)<<11)|((g*light>>16)<<5)|(b*light>>16));
}
// One triangle side. Endpoints are put in a fixed order before any rounding,
// so the two faces that share a side compute the same value with opposite
// sign: every pixel centre on their seam belongs to at least one of them.
struct Edge {
    float x,y,dx,dy,inv,sign,row=0;
    Edge(vertex_3d_t a,vertex_3d_t b,float orientation):sign(orientation){
        if(b.y<a.y||(b.y==a.y&&b.x<a.x)){const auto t=a;a=b;b=t;sign=-sign;}
        x=a.x;y=a.y;dx=b.x-a.x;dy=b.y-a.y;inv=dy>0?1.f/dy:0;
    }
    bool inside(int px)const{return sign*(row-dy*(px+.5f-x))>=0;}
    // Shrink [first,last] to the covered pixels of one row. The division only
    // supplies a starting guess; inside() decides, and is monotonic in px.
    void clip(float py,int& first,int& last){
        row=dx*(py-y);
        if(first>last)return;
        if(dy==0){if(sign*row<0)last=first-1;return;}
        const int low=first,high=last;
        const float guess=clamp(x+row*inv-.5f,float(low),float(high));
        int i=int(guess);
        if(sign>0){
            while(i<high&&inside(i+1))++i;
            while(i>=low&&!inside(i))--i;
            last=i;
        }else{
            while(i>low&&inside(i-1))--i;
            while(i<=high&&!inside(i))++i;
            first=i;
        }
    }
};
// A value that is linear on screen: 1/z, u/z or v/z.
struct Plane {
    float origin,ddx,ddy,row=0;
    Plane(float a,float b,float c,const float (&g)[4]):origin(c),
        ddx((a-c)*g[0]+(b-c)*g[1]),ddy((a-c)*g[2]+(b-c)*g[3]){}
    void set_row(float dy){row=origin+ddy*dy;}
    float at(float dx)const{return row+ddx*dx;}
};
bool draw_textured_triangle_face(const config_t& cfg,surface_t s,const triangle_face_t& tf,
                                 const texture_t* tex,float* depth,uint32_t light){
    const auto a=tf.v0.pos,b=tf.v1.pos,c=tf.v2.pos;
    const float denom=(b.y-c.y)*(a.x-c.x)+(c.x-b.x)*(a.y-c.y);
    if(!isfinite(denom)||fabsf(denom)<1e-6f)return false;
    // Clamp whole pixels, not coordinates: a sliver that starts inside the last
    // row or column still covers that pixel's centre.
    const int right=s.origin_x+s.width-1,bottom=s.origin_y+s.height-1;
    const int minX=int(clamp(fminf(a.x,fminf(b.x,c.x)),float(s.origin_x),right+1.f));
    const int minY=int(clamp(fminf(a.y,fminf(b.y,c.y)),float(s.origin_y),bottom+1.f));
    const float hx=clamp(fmaxf(a.x,fmaxf(b.x,c.x)),s.origin_x-1.f,float(right));
    const float hy=clamp(fmaxf(a.y,fmaxf(b.y,c.y)),s.origin_y-1.f,float(bottom));
    if(hx<s.origin_x||hy<s.origin_y||minX>right||minY>bottom)return false;
    const int maxX=int(hx),maxY=int(hy);
    const float inv=1.f/denom,iz0=1.f/a.z,iz1=1.f/b.z,iz2=1.f/c.z;
    const float gradient[4]={(b.y-c.y)*inv,(c.y-a.y)*inv,(c.x-b.x)*inv,(a.x-c.x)*inv};
    const float nearest=fmaxf(iz0,fmaxf(iz1,iz2)),farthest=fminf(iz0,fminf(iz1,iz2));
    Plane iz(iz0,iz1,iz2,gradient);
    Plane pu(tf.v0.tc.u*iz0,tf.v1.tc.u*iz1,tf.v2.tc.u*iz2,gradient);
    Plane pv(tf.v0.tc.v*iz0,tf.v1.tc.v*iz1,tf.v2.tc.v*iz2,gradient);
    const float orientation=denom>0?1.f:-1.f;
    Edge edges[]={{a,b,orientation},{b,c,orientation},{c,a,orientation}};
    // A face with one texture coordinate is a single colour: plain spans.
    const bool textured=cfg.show_textures&&tex;
    const bool solid=!textured||(tf.v0.tc.u==tf.v1.tc.u&&tf.v1.tc.u==tf.v2.tc.u&&
                                 tf.v0.tc.v==tf.v1.tc.v&&tf.v1.tc.v==tf.v2.tc.v);
    const float tw=textured?float(tex->width-1):0,th=textured?float(tex->height-1):0;
    const auto texel=[&](float u,float v){
        return tex->data[size_t(clamp(v,0,1)*th)*tex->width+size_t(clamp(u,0,1)*tw)];
    };
    uint16_t color=0x667b;
    if(textured&&solid)color=texel(tf.v0.tc.u,tf.v0.tc.v);
    color=modulate_color(color,light);
    int step=cfg.perspective_step;
    // Interpolated texels are 16.16; wider textures keep the exact path.
    if(textured&&(tex->width>32768||tex->height>32768))step=1;
    const auto z_at=[&](float dx){return 1.f/clamp(iz.at(dx),farthest,nearest);};
    for(int y=minY;y<=maxY;++y){
        const float py=y+.5f;
        int first=minX,last=maxX;
        for(auto& edge:edges)edge.clip(py,first,last);
        if(first>last)continue;
        const size_t row=size_t(y-s.origin_y);
        uint16_t* const out=s.data+row*s.stride;
        float* const zs=depth?depth+row*s.width:nullptr;
        const int ox=s.origin_x;
        if(solid&&!zs){
            pocketos_graphics::fill_rgb565_pattern(out+first-ox,size_t(last-first+1),color,color);
            continue;
        }
        iz.set_row(py-c.y);
        if(!solid){pu.set_row(py-c.y);pv.set_row(py-c.y);}
        if(step<=1){
            if(solid){
                // Depth-only solid spans avoid UV work. A horizontal depth
                // plane is exactly constant in X, so one divide serves the row.
                if(iz.ddx==0){
                    const float z=z_at(first+.5f-c.x);
                    for(int x=first;x<=last;++x)if(z<zs[x-ox]){zs[x-ox]=z;out[x-ox]=color;}
                }else for(int x=first;x<=last;++x){
                    const float z=z_at(x+.5f-c.x);
                    if(z<zs[x-ox]){zs[x-ox]=z;out[x-ox]=color;}
                }
            }else{
                // Consecutive nearest-neighbour texels often have the same
                // color (especially the crown background). Reuse its exact
                // modulated RGB565 value, not approximate UV coordinates.
                uint16_t last_raw=0,lit=0;
                for(int x=first;x<=last;++x){
                    const float dx=x+.5f-c.x,z=z_at(dx);
                    if(zs){if(!(z<zs[x-ox]))continue;zs[x-ox]=z;}
                    const uint16_t raw=texel(pu.at(dx)*z,pv.at(dx)*z);
                    if(raw!=last_raw){last_raw=raw;lit=modulate_color(raw,light);}
                    out[x-ox]=lit;
                }
            }
            continue;
        }
        // Divide only where the row crosses a multiple of step in the view,
        // so every band chooses the same positions.
        int x=first;
        float dx=x+.5f-c.x,z=z_at(dx);
        int32_t u=0,v=0;
        const auto fixed=[](float value,float size){return int32_t(clamp(value,0,1)*size*65536.f);};
        if(!solid){u=fixed(pu.at(dx)*z,tw);v=fixed(pv.at(dx)*z,th);}
        while(x<=last){
            int end=x-x%step+step;
            if(end>last)end=last;
            const int count=end>x?end-x:1;
            dx=end+.5f-c.x;
            const float end_z=z_at(dx),z_step=(end_z-z)/count;
            int32_t end_u=0,end_v=0;
            if(!solid){end_u=fixed(pu.at(dx)*end_z,tw);end_v=fixed(pv.at(dx)*end_z,th);}
            const int32_t u_step=(end_u-u)/count,v_step=(end_v-v)/count;
            for(int i=0;i<count;++i,++x){
                const float pixel_z=z+z_step*i;
                if(zs){if(!(pixel_z<zs[x-ox]))continue;zs[x-ox]=pixel_z;}
                out[x-ox]=solid?color:modulate_color(
                    tex->data[size_t((v+v_step*i)>>16)*tex->width+size_t((u+u_step*i)>>16)],light);
            }
            z=end_z;u=end_u;v=end_v;
        }
    }
    return true;
}
}
namespace {
// Everything is far away. A frame in bands clears its whole depth, so eight
// floats are stored in one step.
void clear_far(float* depth,size_t count){
    float* const end=depth+count;
    for(;end-depth>=8;depth+=8){
        depth[0]=FLT_MAX;depth[1]=FLT_MAX;depth[2]=FLT_MAX;depth[3]=FLT_MAX;
        depth[4]=FLT_MAX;depth[5]=FLT_MAX;depth[6]=FLT_MAX;depth[7]=FLT_MAX;
    }
    while(depth<end)*depth++=FLT_MAX;
}
constexpr int view_limit=1<<20;
bool valid_view(int w,int h){return w>0&&h>0&&w<=view_limit&&h<=view_limit;}
bool valid_model(const config_t& cfg,const model_t& model,const camera_t& cam){
    return (model.triangles||!model.nof_triangles)&&
       isfinite(cam.focal_length)&&cam.focal_length>0&&isfinite(cam.sensor_height)&&cam.sensor_height>0&&
       isfinite(cam.near_plane)&&cam.near_plane>0&&finite(cam.pos)&&finite(cam.rotate)&&
       isfinite(cfg.intensity)&&isfinite(cfg.ambient)&&finite(cfg.light);
}
bool prepare_surface(surface_t& s,const texture_t* tex,float* depth,size_t capacity,bool clear){
    if(!s.data||!valid_view(s.width,s.height)||s.stride<s.width||
       size_t(s.height)>s.capacity/size_t(s.stride)||s.view_width<0||s.view_height<0||
       s.origin_x<0||s.origin_y<0||s.origin_x>view_limit||s.origin_y>view_limit)return false;
    if(!s.view_width)s.view_width=s.width;
    if(!s.view_height)s.view_height=s.height;
    if(!valid_view(s.view_width,s.view_height))return false;
    if(tex&&(!tex->data||tex->width<=0||tex->height<=0||tex->width>1<<24||tex->height>1<<24||
       size_t(tex->height)>tex->capacity/size_t(tex->width)))return false;
    const size_t pixels=size_t(s.width)*s.height;
    if(depth){if(capacity<pixels)return false;if(clear)clear_far(depth,pixels);}
    return true;
}
bool draw_polygon(const config_t& cfg,surface_t s,const triangle_point_t* points,
                  unsigned count,const texture_t* tex,float* depth,uint32_t light){
    bool drawn=false;
    for(unsigned j=1;j+1<count;++j){
        const triangle_face_t clipped{points[0],points[j],points[j+1],{}};
        if(draw_textured_triangle_face(cfg,s,clipped,tex,depth,light))drawn=true;
    }
    return drawn;
}
// The immediate and banded paths use exactly the same geometry and lighting.
// No approximation or additional rounding between preparation and rasterization.
template<class Visit>
bool visit_model(const config_t& cfg,surface_t s,const model_t& model,
                 const camera_t& cam,Visit visit,render_stats_t* stats){
    const Rotation rotation(model.trans.rotate),camera(cam.rotate);
    const Projection projection(cam,s);
    // Scale by the largest component first: squares can overflow or vanish.
    vertex_3d_t light_direction=cfg.light;
    const float largest=fmaxf(fabsf(cfg.light.x),fmaxf(fabsf(cfg.light.y),fabsf(cfg.light.z)));
    if(largest>0){
        auto& l=light_direction;
        l={l.x/largest,l.y/largest,l.z/largest};
        const float length=sqrtf(l.x*l.x+l.y*l.y+l.z*l.z);
        l={l.x/length,l.y/length,l.z/length};
    }
    const float ambient=clamp(cfg.ambient,0,1);
    for(uint32_t i=0;i<model.nof_triangles;++i){
        triangle_face_t t=model.triangles[i]; // original mesh is immutable
        const auto scale=model.trans.scale;
        if(scale.x==0||scale.y==0||scale.z==0)return false;
        // Correct normal transform for non-uniform scaling; normals do not translate.
        t.normal=rotation.apply({t.normal.x/scale.x,t.normal.y/scale.y,t.normal.z/scale.z});
        const float n=sqrtf(t.normal.x*t.normal.x+t.normal.y*t.normal.y+t.normal.z*t.normal.z);
        bool draw=isfinite(n)&&n>0;
        if(draw){t.normal={t.normal.x/n,t.normal.y/n,t.normal.z/n};}
        if(draw){
            t.v0.pos=transform(t.v0.pos,model.trans,rotation);
            const auto v=t.v0.pos;
            if(cfg.backface_culling&&t.normal.x*(cam.pos.x-v.x)+t.normal.y*(cam.pos.y-v.y)+t.normal.z*(cam.pos.z-v.z)<=0)draw=false;
        }
        if(draw){
            t.v1.pos=transform(t.v1.pos,model.trans,rotation);t.v2.pos=transform(t.v2.pos,model.trans,rotation);
            t.v0.pos=to_view(t.v0.pos,cam,camera);t.v1.pos=to_view(t.v1.pos,cam,camera);t.v2.pos=to_view(t.v2.pos,cam,camera);
            triangle_point_t polygon[4];
            unsigned count=clip_near(t,cam.near_plane,polygon);
            draw=false;
            bool projected=count>=3;
            for(unsigned j=0;j<count&&projected;++j)
                projected=project(polygon[j].pos,projection);
            float level=1;
            if(cfg.flat_shading){
                level=largest>0?fmaxf(0,t.normal.x*light_direction.x+t.normal.y*light_direction.y+
                                        t.normal.z*light_direction.z):fabsf(camera.inverse(t.normal).z);
                level=ambient+(1-ambient)*clamp(level*cfg.intensity,0,1);
            }
            const uint32_t light=uint32_t(level*65536.f+.5f);
            if(projected)draw=visit(polygon,count,light);
        }
        if(stats){if(draw)++stats->triangles_rendered;else ++stats->triangles_skipped;}
    }
    return true;
}
}
bool fenix3d_render_model(const config_t& cfg,surface_t s,const model_t& model,const texture_t* tex,
                          const camera_t& cam,float* depth,size_t capacity,render_stats_t* stats){
    if(stats)*stats={};
    if(!valid_model(cfg,model,cam)||!prepare_surface(s,tex,depth,capacity,cfg.clear_depth))return false;
    return visit_model(cfg,s,model,cam,[&](const triangle_point_t* polygon,unsigned count,uint32_t light){
        return draw_polygon(cfg,s,polygon,count,tex,depth,light);
    },stats);
}
bool fenix3d_prepare_model(const config_t& cfg,int w,int h,const model_t& model,
                          const camera_t& cam,prepared_model_t& out){
    out.count=0;out.view_width=out.view_height=0;
    if(!valid_view(w,h)||!valid_model(cfg,model,cam)||model.nof_triangles>out.capacity||
       (!out.faces&&model.nof_triangles))return false;
    surface_t view{};view.view_width=w;view.view_height=h;
    const bool ok=visit_model(cfg,view,model,cam,[&](const triangle_point_t* polygon,unsigned count,uint32_t light){
        auto& face=out.faces[out.count++];
        face.count=count;face.light=light;
        face.min_y=face.max_y=polygon[0].pos.y;
        for(unsigned j=0;j<count;++j){
            face.points[j]=polygon[j];
            face.min_y=fminf(face.min_y,polygon[j].pos.y);
            face.max_y=fmaxf(face.max_y,polygon[j].pos.y);
        }
        return true;
    },nullptr);
    if(!ok){out.count=0;return false;}
    out.view_width=w;out.view_height=h;
    return true;
}
bool fenix3d_render_prepared(const config_t& cfg,surface_t s,const prepared_model_t& model,
                            const texture_t* tex,float* depth,size_t capacity){
    if(model.count>model.capacity||(!model.faces&&model.count)||
       model.view_width!=(s.view_width?s.view_width:s.width)||
       model.view_height!=(s.view_height?s.view_height:s.height)||
       !prepare_surface(s,tex,depth,capacity,cfg.clear_depth))return false;
    const float top=float(s.origin_y),bottom=float(s.origin_y+s.height-1);
    for(size_t i=0;i<model.count;++i){
        const auto& face=model.faces[i];
        if(face.count<3||face.count>4)return false;
        if(face.max_y<top||face.min_y>=bottom+1.f)continue;
        draw_polygon(cfg,s,face.points,face.count,tex,depth,face.light);
    }
    return true;
}
}
