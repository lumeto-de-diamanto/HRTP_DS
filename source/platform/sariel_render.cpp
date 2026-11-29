#include "sariel_render.hpp"
#include "canvas.hpp"
#include "camera.hpp"
#include "video.hpp"
#include "boss_render.hpp"
#include "boss_gfx.hpp"
#include "main/math/subpixel.hpp"
#include "main/boss/sariel_form_change.hpp"
#include "main/boss/sariel_defeat.hpp"
#include "music.hpp"
#include "sound_effects.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <algorithm>
#include "sprites/SarielLeaf.h"
#include <cerrno>
#ifdef __NDS__
#include <malloc.h>
#endif

namespace {
constexpr unsigned scroll_pixels=320*400,world_pixels=320*192,header=96,limit=1000000;
constexpr unsigned vortex_map_pixels=world_pixels+8*24*24+3*48*48;
constexpr unsigned bird_map_pixels=vortex_map_pixels+8*48*48;
constexpr int a2_rects[3][4]={{152,64,24,24},{140,88,48,48},{148,16,48,48}};
constexpr int indexed_rects[3][4]={{152,64,24,24},{136,88,56,48},{144,16,56,48}};
constexpr unsigned a2_effect_capacity=512;
constexpr unsigned restore_scratch_start=104448,restore_scratch_bytes=18432;
constexpr unsigned form2_capacity=574810;
static_assert(restore_scratch_start+restore_scratch_bytes==world_pixels*2,"A2 restore must stay above native touched quads and indexed staging");
template<class Byte> bool native2_packed_valid(Byte byte,unsigned size) {
    unsigned at=0,decoded=0;
    while(at<size) {
        const unsigned token=byte(at++),count=(token&127)+1,amount=token&128 ? 1 : count;
        if(count>world_pixels*2-decoded || amount>size-at) return false;
        at+=amount;decoded+=count;
    }
    return decoded==world_pixels*2;
}
static_assert(a2_effect_capacity>=30*4+2*64+32+32+43,"A2 sparse list must cover every possible native put");
u16 *a2_effect_list(u16 *memory) {
    return memory+65536+256*192+48*48;
}
constexpr u16 nibble_masks[]={0,15,240,255,3840,3855,4080,4095,61440,61455,61680,61695,65280,65295,65520,65535};
// Mode5 still permits a text BG1 (GBATEK: DS Video BG Modes / Control).
// Stage20 has no cards/obstacles, so borrow that layer, never the sub HUD.
// Four ink rows per8x8 tile, each empty/left/right:3^4 shapes. Three colour
// variants cover every shape without forcing rows to share column placement.
constexpr unsigned wind_tiles=1+81*3,wind_tile_bytes=wind_tiles*32,wind_map_bytes=4096;
constexpr unsigned wind_saved_map=wind_tile_bytes,wind_saved_palette=wind_saved_map+wind_map_bytes;
constexpr unsigned wind_new_tiles=wind_saved_palette+32,wind_new_map=wind_new_tiles+wind_tile_bytes;
// Original8x1 stripes/4 native scanlines become4x1/2 DS scanlines.
// Source2,3,4,3,2 progression in palette-bank indices.
constexpr u8 wind_inks[]={1,2,3,2,1};
static_assert(48*48*2+a2_effect_capacity*2+wind_new_map+wind_map_bytes<=32768,"wind and native effect metadata must fit the canvas tail");
u32 wind_mix(u32 value) {
    value^=value>>16;value*=0x7FEB352Du;value^=value>>15;
    value*=0x846CA68Bu;return value^(value>>16);
}
u32 wind_random(u32 &state) {
    // Private cosmetic stream. Never advance irand() or another engine RNG.
    state^=state<<13;state^=state>>17;state^=state<<5;return state;
}
unsigned word(const u8 *p) {return p[0]|(p[1]<<8);}
unsigned dword(const u8 *p) {return word(p)|(word(p+2)<<16);}
void copy_words(u16 *out,const u8 *in,unsigned bytes) {
    for(unsigned i=0;i<bytes/2;++i) out[i]=word(in+i*2);
}
int pose(int puts,int cel) {return puts<4 ? puts : 4+cel;}
bool diagonal_new(const u8 *mask,int wx,int wy,int step) {
    const int tile=(wx>>2)+(wy>>2),bit=0x80>>(wx&7);
    return (tile<=step && !(mask[8+(wy&7)]&bit)) || (tile>=128-step && !(mask[16+(wy&7)]&bit));
}
unsigned indexed_length(unsigned entry) {return entry==0 ? world_pixels : entry==20 ? 2560 : entry<=8 ? 576 : 2688;}
void unpack_indices(const u8 *in,unsigned bytes,u8 *out) {
    const auto *end=in+bytes;
    while(in<end) {
        const unsigned token=*in++,count=(token&127)+1;
        if(token&128) {std::memset(out,*in++,count);out+=count;}
        else {std::memcpy(out,in,count);in+=count;out+=count;}
    }
}
void laser_pixels(int left,int y,uint16_t dots,void *context)
{
    const u16 ink=*static_cast<u16*>(context);const int base=left&~7;
    for(int bit=0;bit<16;) {
        if(!(dots&(0x8000>>bit))) {++bit;continue;}
        const int first=bit++;while(bit<16 && (dots&(0x8000>>bit))) ++bit;
        const int x=camera.x(base+first),right=camera.x(base+bit-1);
        canvas_hline(x,Camera::y(y),right-x+1,ink);
    }
}
}
bool sariel_art_asset_valid(const void *data,size_t size)
{
    if(!data || size<header || size>limit) return false;
    const auto *p=static_cast<const u8*>(data);const unsigned n=dword(p+8),s=dword(p+12),obj=dword(p+52);
    if(std::memcmp(p,"SRA7",4) || dword(p+4)!=size || !n || n>256 || !s || s>3876 || !obj || obj>144 ||
        dword(p+56)!=320 || dword(p+60)!=192 || dword(p+64)!=400 || dword(p+68)!=8 || dword(p+72)!=24 || dword(p+76)!=48) return false;
    const unsigned lengths[]={scroll_pixels*2,n*4,world_pixels*2,s*17*2,s*4*2,144*4,8*1024,8*4096,24};
    unsigned offset=header;
    for(int i=0;i<9;++i) {
        if(dword(p+16+i*4)!=offset || lengths[i]>size-offset) return false;
        offset+=lengths[i];
    }
    const unsigned wand=dword(p+80),vortex=dword(p+84),bird=dword(p+88),count=dword(p+92);
    if(wand!=offset+64 || vortex!=wand+3*4*48*48*2 || bird!=vortex+3*4*17*17 || !count || count>3876) return false;
    const unsigned bird_bytes=32+bird_map_pixels*2+65536*2+count*4*2+10*4*17*17;
    constexpr unsigned transition_bytes=32+world_pixels*2+4*1152+1152+2304+16;
    if(bird+bird_bytes+transition_bytes!=size || std::memcmp(p+bird,"SBR2",4) || dword(p+bird+4)!=bird_bytes ||
        dword(p+bird+8)!=bird_map_pixels || dword(p+bird+12)!=32+bird_map_pixels*2+65536*2 ||
        dword(p+bird+16)!=32+bird_map_pixels*2+65536*2+count*4*2 || dword(p+bird+20)!=10 ||
        dword(p+bird+24)!=17 || dword(p+bird+28)!=4) return false;
    for(unsigned i=0;i<scroll_pixels*2;++i) if(p[header+i]>=n) return false;
    const unsigned map=dword(p+24);
    for(unsigned i=0;i<world_pixels;++i) if(word(p+map+i*2)>=s) return false;
    for(int section:{1,3,4}) {
        const unsigned start=dword(p+16+section*4);
        for(unsigned i=0;i<lengths[section];i+=2) if(!(word(p+start+i)&0x8000)) return false;
    }
    const unsigned palettes=dword(p+36);
    for(unsigned state=0;state<2;++state) for(unsigned i=0;i<144;++i) {
        const unsigned color=word(p+palettes+(state*144+i)*2);
        if(color&0x8000 || (i>=obj && color)) return false;
    }
    for(int part=0;part<2;++part) {
        const unsigned side=part ? 64 : 32,w=part ? 48 : 24,start=dword(p+40+part*4);
        for(unsigned cel=0;cel<8;++cel) for(unsigned y=0;y<side;++y) for(unsigned x=0;x<side;++x) {
            const unsigned index=p[start+cel*side*side+((y/8)*(side/8)+x/8)*64+(y%8)*8+x%8];
            if((index && (index<112 || index>=112+obj)) || ((x>=w || y>=w) && index)) return false;
        }
    }
    for(unsigned i=offset;i<wand;i+=2) if(word(p+i)&0x8000) return false;
    for(unsigned i=wand;i<vortex;i+=2) if(!(word(p+i)&0x8000)) return false;
    for(unsigned i=vortex;i<bird;++i) if(p[i]>15) return false;
    for(unsigned i=0;i<65536;++i) if(word(p+bird+32+bird_map_pixels*2+i*2)>=count) return false;
    const unsigned rgb=bird+dword(p+bird+12),masks=bird+dword(p+bird+16);
    for(unsigned i=rgb;i<masks;i+=2) if(!(word(p+i)&0x8000)) return false;
    const unsigned transition=bird+bird_bytes;
    for(unsigned i=masks;i<transition;++i) if(p[i]>15) return false;
    if(std::memcmp(p+transition,"SAT2",4) || dword(p+transition+4)!=transition_bytes ||
        dword(p+transition+8)!=world_pixels || dword(p+transition+12)!=32 || dword(p+transition+16)!=32+world_pixels*2 ||
        dword(p+transition+20)!=1152 || dword(p+transition+24)!=4 || dword(p+transition+28)!=127520) return false;
    return true;
}
bool SarielView::begin()
{
    if(active_) return true;
    error_[0]=0;asset_diagnostics_={};
    auto fail=[&](const char *why) {std::snprintf(error_,sizeof(error_),"%s",why);end();return false;};
    if(g_canvas_target || camera.left<0 || camera.left>64) return fail("Canvas already leased or invalid camera");
    FILE *f=std::fopen("nitro:/sariel_art.bin","rb");if(!f) return fail("Cannot open nitro:/sariel_art.bin");
    if(std::fseek(f,0,SEEK_END)) {std::fclose(f);return fail("Artwork seek failed");}
    const long size=std::ftell(f);
    if(size<long(header) || size>long(limit) || std::fseek(f,0,SEEK_SET)) {std::fclose(f);return fail("Artwork size/seek invalid");}
    data_=static_cast<u8*>(std::malloc(size));
    if(!data_) {
        std::fclose(f);std::snprintf(error_,sizeof(error_),"Artwork RAM allocation failed: %ld bytes",size);end();return false;
    }
    data_size_=size;
    const bool read=data_ && std::fread(data_,1,size,f)==size_t(size) && std::fgetc(f)==EOF && !std::ferror(f);
    const bool closed=std::fclose(f)==0;
    if(!read || !closed) return fail("Artwork read/close failed");
    if(!sariel_art_asset_valid(data_,size)) return fail("Artwork cache validation failed");
    f=std::fopen("nitro:/sariel_indexed.bin","rb");if(!f) return fail("Cannot open nitro:/sariel_indexed.bin");
    bool index_ok=std::fseek(f,0,SEEK_END)==0;const long index_size=index_ok ? std::ftell(f) : -1;
    index_ok=index_ok && index_size>=32 && index_size<=163046 && size+index_size+262144<=1400000 && std::fseek(f,0,SEEK_SET)==0;
    if(index_ok) indexed_=static_cast<u8*>(std::malloc(index_size));
    if(!indexed_) {std::fclose(f);return fail("Indexed artwork RAM allocation failed or size invalid");}
    index_ok=std::fread(indexed_,1,index_size,f)==size_t(index_size) && std::fgetc(f)==EOF && !std::ferror(f);
    const bool index_closed=std::fclose(f)==0;
    if(!index_ok || !index_closed || !sariel_indexed_asset_valid(indexed_,index_size) || dword(indexed_+8)!=3) return fail("Indexed artwork cache validation/read failed");
    memory_=static_cast<u16*>(std::malloc(256*1024));
    if(!memory_) return fail("Rendering RAM allocation failed: 262144 bytes");
    f=std::fopen("nitro:/sariel_effects.bin","rb");
    if(!f) return fail("Cannot open scaled Sariel effects");
    const bool effects_ok=std::fread(effects_,1,sizeof(effects_),f)==sizeof(effects_) && std::fgetc(f)==EOF && !std::ferror(f);
    const bool effects_closed=std::fclose(f)==0;
    if(!effects_ok || !effects_closed || !sariel_effects_asset_valid(effects_,sizeof(effects_))) return fail("Scaled Sariel effects validation/read failed");
    f=std::fopen("nitro:/sariel_return.bin","rb");
    if(!f) return fail("Cannot open first-arena return cache");
    const bool return_ok=std::fread(return_,1,sizeof(return_),f)==sizeof(return_) && std::fgetc(f)==EOF && !std::ferror(f);
    const bool return_closed=std::fclose(f)==0;
    if(!return_ok || !return_closed || !sariel_return_asset_valid(return_,sizeof(return_))) return fail("First-arena return cache validation/read failed");
    if(!boss_gfx_init()) return fail("Resident boss OBJ allocation failed");
    shield_gfx_=oamAllocateGfx(&oamMain,SpriteSize_32x32,SpriteColorFormat_256Color);
    if(!shield_gfx_) return fail("Shield OBJ allocation failed: 1024 bytes");
    for(int i=0;i<9;++i) offsets_[i]=dword(data_+16+i*4);
    scroll_colors_=dword(data_+8);signatures_=dword(data_+12);
    wand_offset_=dword(data_+80);vortex_offset_=dword(data_+84);rgb_colors_=dword(data_+92);
    const unsigned bird=dword(data_+88);
    bird_native_=bird+32;bird_rgb_=bird+dword(data_+bird+12);
    arena_native_=bird+dword(data_+bird+4)+32;
    // GBATEK: Direct Color Bitmap BG bit15 is the per-pixel alpha flag.
    // Key only four native COL_AIR samples, not RGB-black: index0/coloured
    // antialiasing must remain opaque. Modify only this owned RAM cache,
    // never the artwork file, intro palettes, OBJ or native RGB dictionary.
    const auto *native=reinterpret_cast<const u16*>(data_+bird_native_);
    auto *combat=reinterpret_cast<u16*>(data_+offsets_[4]);
    for(unsigned i=0;i<world_pixels;++i) if(native[i]==0xCCCC) {
        const unsigned signature=word(data_+offsets_[2]+i*2);
        for(int state=0;state<4;++state) combat[state*signatures_+signature]&=0x7FFF;
        break; // all four-Air quads share this exact source signature
    }
    for(int p=0;p<3;++p) for(int i=0;i<48*48;++i)
        if(native[world_pixels+8*24*24+p*48*48+i]==0xCCCC)
            for(int state=0;state<4;++state)
                reinterpret_cast<u16*>(data_+wand_offset_)[(p*4+state)*48*48+i]&=0x7FFF;
    arena_=pending_arena_=0;gust_mode_=wind_owned_=wind_installed_=wind_map_dirty_=wind_tiles_dirty_=false;
    wand_=shake_=0;
    a2_ready_=false;arena3_loaded_=false;arena4_offset_=0;native_arena_=1;
    for(unsigned i=0;i<65536;++i) memory_[i]=BG_BMP_RAM(4)[i];
    for(int i=0;i<256;++i) saved_palette_[i]=BG_PALETTE[i];
    for(int i=0;i<144;++i) saved_obj_[i]=SPRITE_PALETTE[112+i];
    active_=intro_=true;buffered_=pending_=intro_revealed_=intro_handoff_=form2_=form2_loaded_=form2_install_=form_change_hud_=false;form2_state_=-1;work_={};work_.effects_preload_bytes=sizeof(effects_);work_.return_preload_bytes=sizeof(return_);returned_=false;
    defeated_=defeat_owned_=false;
    camera_=-1;bg_state_=-1;pending_bg_=0;shield_=dress_=last_shield_=last_dress_=0;last_flash_=pending_flash_=0;
    intro_camera_=phase_=line_=diagonal_=inversion_=-1;brightness_=0;
    indexed_ready_=indexed_full_=false;indexed_arena_=-1;indexed_parts_=0;
    for(int i=0;i<3;++i) indexed_pose_[i]=-1;
    boss_render_hide();oamSetHidden(&oamMain,BOSS_OAM_SLOT+1,true);
    canvas_clear();bgSetScroll(g_bg_id_canvas,0,0);
    // BG2 wraps at256 rows, unlike the source's200. Never reveal stale canvas
    // ink above/below the192-row viewport during combined attack/bomb shake.
    dmaFillHalfWords(0,BG_BMP_RAM(CANVAS_BMP_BLOCK)+256*192,256*64*2);
    g_bg_id_background=bgInitHidden(3,BgType_Bmp16,BgSize_B16_256x256,4,0);
    bgSetPriority(g_bg_id_background,3);bgWrapOn(g_bg_id_background);
    bgHide(g_bg_id_background); // combat fills its indexed world after the intro
    upload_sprite(0,0);upload_sprite(1,0);
    for(int i=0;i<144;++i) SPRITE_PALETTE[112+i]=word(data_+offsets_[5]+i*2);
    for(int i=0;i<16;++i) BG_PALETTE[i]=word(data_+offsets_[8]+24+i*2);
    work_.palette_writes+=160;return true;
}
void SarielView::upload_sprite(int part,int p)
{
    const unsigned bytes=part ? 4096 : 1024;
    copy_words(part ? boss_gfx() : shield_gfx_,data_+offsets_[6+part]+p*bytes,bytes);
    work_.sprite_bytes+=bytes;
}
void SarielView::diagonal_pixel(int x,int y,int step)
{
    const int wx=x+camera.left,wy=y+8;
    const auto *mask=data_+offsets_[8];
    const bool arena=diagonal_new(mask,wx,wy,step);
    const auto *old_colors=reinterpret_cast<const u16*>(data_+offsets_[1])+scroll_colors_;
    const auto *arena_map=reinterpret_cast<const u16*>(data_+offsets_[2]);
    const auto *arena_colors=reinterpret_cast<const u16*>(data_+offsets_[4]);
    // Intro diagonals are opaque canvas paint, not the combat BG3 underlay.
    *canvas_at(x,y)=arena ? (0x8000|arena_colors[arena_map[y*320+wx]]) : old_colors[data_[offsets_[0]+scroll_pixels+wy*2*320+wx]];
    ++work_.intro_pixels;
}
void SarielView::intro_full(const SarielIntroFrame &f)
{
    const auto *colors=reinterpret_cast<const u16*>(data_+offsets_[1]);
    if(f.phase==SarielIntroFrame::Scroll) {
        for(int y=0;y<192;++y) {
            const int row=(16+y*2+f.line)%400;
            const auto *src=data_+offsets_[0]+(row>=f.line ? scroll_pixels : 0)+row*320+camera.left;
            auto *out=reinterpret_cast<u32*>(canvas_at(0,y));
            // Rows are word-aligned. Resolve two pixels per store rather than
            // issuing49152 individual halfword writes to uncached VRAM.
            for(int x=0;x<256;x+=2) out[x/2]=u32(colors[src[x]])|(u32(colors[src[x+1]])<<16);
        }
        work_.intro_pixels+=256*192;
    } else if(f.phase==SarielIntroFrame::Diagonal) {
        for(int y=0;y<192;++y) for(int x=0;x<256;++x) diagonal_pixel(x,y,f.diagonal);
    } else {
        const auto *map=reinterpret_cast<const u16*>(data_+offsets_[2]);
        const auto *palette=reinterpret_cast<const u16*>(data_+offsets_[3])+f.inversion*signatures_;
        for(int y=0;y<192;++y) {
            const auto *src=map+y*320+camera.left;auto *out=reinterpret_cast<u32*>(canvas_at(0,y));
            for(int x=0;x<256;x+=2) out[x/2]=u32(palette[src[x]])|(u32(palette[src[x+1]])<<16);
        }
        work_.intro_pixels+=256*192;
    }
}
bool SarielView::compose(const SarielIntroFrame &f)
{
    if(!active_ || buffered_ || arena3_loaded_ || camera.left<0 || camera.left>64 || unsigned(f.phase)>SarielIntroFrame::Complete ||
        f.line<0 || f.line>399 || f.diagonal< -1 || f.diagonal>129 || f.inversion<0 || f.inversion>16 || f.brightness<0 || f.brightness>16) return false;
    const bool same_camera=intro_camera_==camera.left;
    if(f.phase==SarielIntroFrame::Diagonal && phase_==SarielIntroFrame::Diagonal && same_camera && f.diagonal>=diagonal_) {
        // Touch only newly crossed4x4 DS tiles, not every source2x2 block.
        for(int step=diagonal_+1;step<=f.diagonal;++step) for(int ty=0;ty<50;++ty) for(int tx:{step-ty,128-step-ty}) {
            if(tx<0 || tx>=80) continue;
            for(int py=0;py<4;++py) for(int px=0;px<4;++px) {
                const int x=tx*4+px-camera.left,y=ty*4+py-8;
                if(x>=0 && x<256 && y>=0 && y<192) diagonal_pixel(x,y,f.diagonal);
            }
        }
    } else if(!(same_camera && ((f.phase==SarielIntroFrame::Scroll && phase_==f.phase && line_==f.line) ||
        (f.phase>=SarielIntroFrame::Flash && phase_>=SarielIntroFrame::Flash && inversion_==f.inversion)))) intro_full(f);
    intro_camera_=camera.left;phase_=f.phase;line_=f.line;diagonal_=f.diagonal;inversion_=f.inversion;brightness_=f.brightness;
    intro_=pending_=true;return true;
}
bool SarielView::prepare_combat()
{
    if(!active_ || !intro_ || pending_ || phase_!=SarielIntroFrame::Complete || buffered_) return false;
    // Do not expose BG3 (still hidden) by restoring the HUD windows here.
    // Nest a view-owned foreground lease under entrance_play's temporary one.
    // Starting the existing RAM canvas also keeps visible intro VRAM intact
    // while render_frame clears/composes and loads the first combat caches.
    if(!canvas_buffer_begin(memory_+65536)) return false;
    buffered_=true;video_canvas_foreground_begin();intro_handoff_=true;return true;
}
bool SarielView::compose(const SarielOpeningState &s)
{
    if(active_ && form2_) {
        if(form2_loaded_) return compose_form2(s);
        if(s.phase!=100 || !s.checkpoint) return false;
        camera.snap_center();pending_=true;return true;
    }
    if(!active_ || !data_ || camera.left<0 || camera.left>64 || s.shield_puts<0 || s.dress_puts<0 || s.circle< -1 || s.circle>=10 || s.radius<0 || s.radius>64 ||
        s.wand<0 || s.wand>2 || s.vortex_cel< -1 || s.vortex_cel>2 || s.shield< -1 || s.shield>3 || s.dress< -1 || s.dress>3 ||
        (s.shield_puts>0 && s.shield<0) || (s.dress_puts>0 && s.dress<0) || s.eggs<0 || s.eggs>30 ||
        s.arena<0 || s.arena>3 || s.shake< -2 || s.shake>2 || s.gust_serial<0 || s.gust_serial>60 || s.gust_column< -1 || s.gust_column>19 || s.gust_index<0 || s.gust_index>2 || s.debris_serial<0 || s.debris_cel<0 || s.debris_cel>5) return false;
    for(const auto &d:s.arena4_debris) if(d.visible && (d.cel<0 || d.cel>5)) return false;
    for(auto offset:s.gust_offsets) if(offset>7) return false;
    for(const auto &b:s.birds) if(b.alive && (b.cel<0 || b.cel>7)) return false;
    if(s.ray_visible && (s.ray_x<0 || s.ray_x>=640 || s.ray_y<0 || s.ray_y>=400 || s.ray_center_y<0 || s.ray_center_y>=400)) return false;
    for(const auto &p:s.wavy_particles) if(p.alive && (p.age<0 || p.age>=100)) return false;
    if(s.circle>=0 && (s.spawner_x[s.circle]<0 || s.spawner_x[s.circle]>639 || s.spawner_y[s.circle]<0 || s.spawner_y[s.circle]>399)) return false;
    if(!arena3_loaded_ && !preload_arena3()) return false;
    pending_arena_=s.arena;returned_=s.returned && !s.arena;
    if(returned_ && native_arena_!=0) unpack_arena1();
    if(s.arena==1 && native_arena_!=1 && !unpack_arena2()) return false;
    if(s.arena==2 && native_arena_!=2) unpack_arena3();
    if(!buffered_) {if(!canvas_buffer_begin(memory_+65536)) return false;buffered_=true;}
    pending_flash_=s.flash;pending_bg_=int(s.flash)+(video_bomb_inverted() ? 2 : 0);
    pending_arena_=s.arena;
    returned_=s.returned && !s.arena;
    gust_mode_=!s.checkpoint && ((s.phase==2 && !s.arena) || (s.phase==4 && s.arena==1) || (s.phase==6 && s.arena==2) || (s.phase==8 && s.arena==3));
    wand_=s.wand;shake_=s.shake;
    const auto *palette=s.arena==3 ? arena4_cache()+dword(arena4_cache()+12)+int(s.flash)*32 :
        s.arena==2 ? data_+offsets_[0]+dword(data_+offsets_[0]+32)+int(s.flash)*32 : data_+offsets_[8]+24+int(s.flash)*32;
    for(int i=0;i<16;++i) colors_[i]=word(palette+i*2);
    if(indexed_arena_!=s.arena) {
        indexed_puts_[0]=indexed_puts_[1]=0;
        indexed_last_puts_[0]=s.shield_puts;indexed_last_puts_[1]=s.dress_puts;
    } else {
        if(indexed_last_puts_[0]!=s.shield_puts) ++indexed_puts_[0];
        if(indexed_last_puts_[1]!=s.dress_puts) ++indexed_puts_[1];
        indexed_last_puts_[0]=s.shield_puts;indexed_last_puts_[1]=s.dress_puts;
    }
    indexed_pending_pose_[0]=s.arena || returned_ ? pose(indexed_puts_[0],s.shield) : pose(s.shield_puts,s.shield);
    indexed_pending_pose_[1]=s.arena || returned_ ? pose(indexed_puts_[1],s.dress) : pose(s.dress_puts,s.dress);
    indexed_pending_pose_[2]=s.wand;
    // Native A1 vortex occlusion uses the mutable fresh-copy page on returns;
    // the approved opening still uses its original OBJ/native pose caches.
    shield_=indexed_pending_pose_[0];dress_=indexed_pending_pose_[1];
    oamSet(&oamMain,BOSS_OAM_SLOT, camera.x(280),Camera::y(192),OAM_PRIORITY_GAMEPLAY+1,0,SpriteSize_64x64,
        SpriteColorFormat_256Color,boss_gfx(),-1,false,false,false,false,false);
    oamSet(&oamMain,BOSS_OAM_SLOT+1,camera.x(304),Camera::y(144),OAM_PRIORITY_GAMEPLAY+1,0,SpriteSize_32x32,
        SpriteColorFormat_256Color,shield_gfx_,-1,false,false,false,false,false);
    if(s.arena || returned_) {oamSetHidden(&oamMain,BOSS_OAM_SLOT,true);oamSetHidden(&oamMain,BOSS_OAM_SLOT+1,true);}
    if(s.arena==1 || s.arena==2 || returned_) prepare_arena2(s);
    if(gust_mode_) prepare_gust(s);
    // A1's source purple disappears against this small, busy backdrop. Make
    // the warning conspicuous and the live ray white WITHOUT expanding either
    // mask, changing clocks/collision, or touching the indexed background.
    u16 ink=!s.arena ? u16(0xffff) : colors_[4];
    if(s.vortex_cel>=0) for(int i=0;i<2;++i) vortex(s.vortex_x[i],s.vortex_y[i],s.vortex_cel);
    draw_birds(s);
    if(s.arena==1 || s.arena==2) draw_arena_effects(s);
    if(s.arena==3) draw_arena4(s);
    if(s.circle>=0) {
        int previous=-1;unsigned dots=0;
        for(int a=0;a<256;++a) {
            const int x=polar_x_fast(s.spawner_x[s.circle],s.radius,a),y=polar_y_fast(s.spawner_y[s.circle],s.radius,a),offset=y*80+(x>>3);
            if(offset!=previous) {
                if(x>=0 && x<640 && previous>=0 && previous<32000) laser_pixels((previous%80)*8,previous/80,uint16_t(dots<<8),&ink);
                previous=offset;dots=0x80>>(x&7);
            } else dots|=0x80>>(x&7);
        }
    }
    u16 laser_ink=!s.arena ? u16(0xffff) : s.arena==2 ? colors_[7] : ink;
    if(s.arena==2 && video_bomb_inverted()) laser_ink=video_bomb_indigo(laser_ink);
    if(s.arena!=3) for(const auto &laser:s.lasers) shootout_laser_visit(laser,laser_pixels,&laser_ink);
    prepare_background();
    intro_=false;pending_=true;return true;
}
bool sariel_arena3_asset_valid(const void *data,size_t size)
{
    if(!data || size<40 || size>scroll_pixels*2) return false;
    const auto *p=static_cast<const u8*>(data);const unsigned count=dword(p+8),packed=dword(p+20),bytes=dword(p+24),palette=dword(p+32);
    if(std::memcmp(p,"SA31",4) || dword(p+4)!=size || !count || count>3876 || dword(p+12)!=40 ||
        dword(p+16)!=40+65536*2 || packed!=40+65536*2+count*8 || dword(p+28)!=world_pixels || dword(p+36) ||
        packed>size || bytes>size-packed || palette!=packed+bytes+(bytes&1) || palette+64!=size) return false;
    for(unsigned i=0;i<65536;++i) if(word(p+40+i*2)>=count) return false;
    for(unsigned i=dword(p+16);i<packed;i+=2) if(!(word(p+i)&0x8000)) return false;
    for(unsigned i=palette;i<size;i+=2) if(word(p+i)&0x8000) return false;
    if((bytes&1) && p[packed+bytes]) return false;
    unsigned at=packed,quads=0;
    while(at<packed+bytes) {
        const unsigned token=p[at++],run=(token&127)+1,amount=(token&128) ? 2 : run*2;
        if(run>world_pixels-quads || amount>packed+bytes-at) return false;
        quads+=run;at+=amount;
    }
    return quads==world_pixels;
}
bool sariel_indexed_asset_valid(const void *data,size_t size)
{
    if(!data || size<32 || size>163046) return false;
    const auto *p=static_cast<const u8*>(data);
    const unsigned arenas=dword(p+8),labels=32+arenas*832,table=labels+arenas*208;
    if(std::memcmp(p,"SIQ2",4) || dword(p+4)!=size || (arenas!=1 && arenas!=3) || dword(p+12)!=208 || dword(p+16)!=21 ||
        dword(p+20)!=32 || dword(p+24)!=labels || dword(p+28)!=table || size<table+arenas*21*12) return false;
    for(unsigned arena=0;arena<arenas;++arena) for(unsigned i=0;i<208;++i) {
        const unsigned label=p[labels+arena*208+i],normal=word(p+32+(arena*416+i)*2),flash=word(p+32+(arena*416+208+i)*2);
        if((normal|flash)&0x8000 || (!i && label!=255) || (i && label>4) ||
            (i<=1 && (normal || flash)) || (label==0 && normal!=flash) || (label>0 && label<=4 && normal==flash)) return false;
    }
    unsigned offset=table+arenas*21*12;
    for(unsigned entry=0;entry<arenas*21;++entry) {
        const auto *e=p+table+entry*12;const unsigned bytes=dword(e+4),length=dword(e+8);
        if(dword(e)!=offset || offset>size || bytes>size-offset || length!=indexed_length(entry%21)) return false;
        unsigned at=offset,decoded=0;
        while(at<offset+bytes) {
            const unsigned token=p[at++],count=(token&127)+1,amount=(token&128) ? 1 : count;
            if(count>length-decoded || amount>offset+bytes-at) return false;
            for(unsigned i=0;i<amount;++i) if(p[at+i]>=208) return false;
            at+=amount;decoded+=count;
        }
        if(decoded!=length) return false;
        offset+=bytes;
    }
    return offset==size;
}
bool sariel_arena4_asset_valid(const void *data,size_t size)
{
    if(!data || size<16 || size>256000) return false;
    const auto *p=static_cast<const u8*>(data);const unsigned bytes=dword(p+8),palette=dword(p+12);
    if(std::memcmp(p,"SA41",4) || dword(p+4)!=size || bytes>size-16 || palette!=16+bytes+(bytes&1) || palette>size || size-palette!=64) return false;
    if(!sariel_indexed_asset_valid(p+16,bytes) || dword(p+24)!=1 || ((bytes&1) && p[16+bytes])) return false;
    for(unsigned at=palette;at<size;at+=2) if(word(p+at)&0x8000) return false;
    return true;
}
bool sariel_effects_asset_valid(const void *data,size_t size)
{
    if(!data || size!=16+16*256) return false;
    const auto *p=static_cast<const u8*>(data);
    if(std::memcmp(p,"SFX1",4) || dword(p+4)!=size || dword(p+8)!=16 || dword(p+12)!=16) return false;
    for(unsigned i=16;i<size;++i) if(p[i]>1) return false;
    return true;
}
bool sariel_return_asset_valid(const void *data,size_t size)
{
    if(!data || size!=16+3*56*48+12) return false;
    const auto *p=static_cast<const u8*>(data);
    if(std::memcmp(p,"SR12",4) || dword(p+4)!=size || dword(p+8)!=56 || dword(p+12)!=48) return false;
    for(unsigned at=16;at<size;++at) if((at<2704 || at>=2716) && p[at]>=208) return false;
    for(unsigned at=2704;at<2716;at+=2) if(word(p+at)&0x8000) return false;
    return true;
}
bool sariel_arena2_native_asset_valid(const void *data,size_t size)
{
    if(!data || size<20 || size>100000) return false;
    const auto *p=static_cast<const u8*>(data);
    if(std::memcmp(p,"SN21",4) || dword(p+4)!=size || dword(p+8)!=20 || dword(p+12)!=size-20 || dword(p+16)!=world_pixels*2) return false;
    return native2_packed_valid([&](unsigned at) {return p[20+at];},size-20);
}
const u8 *SarielView::arena4_cache() const {return data_+offsets_[0]+arena4_offset_;}
const u8 *SarielView::indexed_scene() const {return pending_arena_==3 ? arena4_cache()+16 : indexed_;}
u16 *SarielView::quad_scratch() const {return reinterpret_cast<u16*>(data_+offsets_[2]);}
u8 *SarielView::wind_lease() const {return reinterpret_cast<u8*>(a2_effect_list(memory_)+a2_effect_capacity);}
bool SarielView::preload_arena3()
{
    // Combat never needs the intro's two scroll maps again. Reuse that owned
    // allocation, and do ALL A3/A4 file I/O at the entrance handoff, not in
    // either arena transition. A4's indexed-only copy fits beside the A3 data.
    FILE *f=std::fopen("nitro:/sariel_arena3.bin","rb");
    if(!f) {std::snprintf(error_,sizeof(error_),"Cannot open nitro:/sariel_arena3.bin");return false;}
    bool ok=std::fseek(f,0,SEEK_END)==0;const long size=ok ? std::ftell(f) : -1;
    ok=ok && size>=40 && size<=long(scroll_pixels*2) && std::fseek(f,0,SEEK_SET)==0;
    if(ok) ok=std::fread(data_+offsets_[0],1,size,f)==size_t(size) && std::fgetc(f)==EOF && !std::ferror(f);
    const bool closed=std::fclose(f)==0;
    if(!ok || !closed || !sariel_arena3_asset_valid(data_+offsets_[0],size)) {
        std::snprintf(error_,sizeof(error_),"Third-arena cache validation/read failed");return false;
    }
    arena4_offset_=(unsigned(size)+3)&~3u;
    f=std::fopen("nitro:/sariel_arena4.bin","rb");
    if(!f) {std::snprintf(error_,sizeof(error_),"Cannot open nitro:/sariel_arena4.bin");return false;}
    ok=std::fseek(f,0,SEEK_END)==0;const long size4=ok ? std::ftell(f) : -1;
    ok=ok && size4>=16 && size4<=long(scroll_pixels*2-arena4_offset_) && std::fseek(f,0,SEEK_SET)==0;
    if(ok) ok=std::fread(data_+offsets_[0]+arena4_offset_,1,size4,f)==size_t(size4) && std::fgetc(f)==EOF && !std::ferror(f);
    const bool closed4=std::fclose(f)==0;
    if(!ok || !closed4 || !sariel_arena4_asset_valid(arena4_cache(),size4)) {
        std::snprintf(error_,sizeof(error_),"Fourth-arena cache validation/read failed");return false;
    }
    f=std::fopen("nitro:/sariel_arena2_native.bin","rb");
    if(!f) {std::snprintf(error_,sizeof(error_),"Cannot open A2 restore cache");return false;}
    u8 head[20]{};ok=std::fread(head,1,20,f)==20;native2_bytes_=dword(head+12);
    native2_spans_[0]=data_+offsets_[0]+arena4_offset_+size4;native2_sizes_[0]=scroll_pixels*2-arena4_offset_-size4;
    native2_spans_[1]=data_+offsets_[3];native2_sizes_[1]=offsets_[4]-offsets_[3];
    native2_spans_[2]=reinterpret_cast<u8*>(quad_scratch())+restore_scratch_start;native2_sizes_[2]=restore_scratch_bytes;
    ok=ok && !std::memcmp(head,"SN21",4) && dword(head+4)==20+native2_bytes_ && dword(head+8)==20 && dword(head+16)==world_pixels*2 && native2_bytes_<=native2_sizes_[0]+native2_sizes_[1]+native2_sizes_[2];
    unsigned remaining=native2_bytes_;
    for(int part=0;ok && part<3;++part) {const unsigned bytes=std::min(remaining,native2_sizes_[part]);ok=std::fread(native2_spans_[part],1,bytes,f)==bytes;remaining-=bytes;}
    if(ok) ok=!remaining && std::fgetc(f)==EOF && !std::ferror(f) && native2_packed_valid([&](unsigned at) {return native2_byte(at);},native2_bytes_);
    const bool native_closed=std::fclose(f)==0;
    if(!ok || !native_closed) {std::snprintf(error_,sizeof(error_),"A2 restore validation/read failed");return false;}
    arena3_loaded_=true;work_.arena3_preload_bytes+=size;work_.arena4_preload_bytes+=size4;work_.arena2_preload_bytes+=20+native2_bytes_;return true;
}
u8 SarielView::native2_byte(unsigned at) const
{
    for(int part=0;part<2;++part) {if(at<native2_sizes_[part]) return native2_spans_[part][at];at-=native2_sizes_[part];}
    return native2_spans_[2][at];
}
bool SarielView::unpack_arena2()
{
    if(!native2_packed_valid([&](unsigned at) {return native2_byte(at);},native2_bytes_)) return false;
    auto *out=data_+arena_native_;unsigned at=0;
    while(at<native2_bytes_) {
        const unsigned token=native2_byte(at++),count=(token&127)+1;
        if(token&128) {std::memset(out,native2_byte(at++),count);out+=count;}
        else for(unsigned i=0;i<count;++i) *out++=native2_byte(at++);
    }
    native_arena_=1;a2_ready_=false;work_.arena2_decode_quads+=world_pixels;return true;
}
void SarielView::unpack_arena1()
{
    std::memcpy(data_+arena_native_,data_+bird_native_,world_pixels*2);
    put_native_pose(1,data_+arena_native_+world_pixels*2,vortex_map_pixels+4*2304);
    native_arena_=0;a2_ready_=false;work_.arena1_decode_quads+=world_pixels;
}
void SarielView::unpack_arena3()
{
    const auto *p=data_+offsets_[0];const u8 *in=p+dword(p+20),*end=in+dword(p+24);
    auto *out=reinterpret_cast<u16*>(data_+arena_native_);
    while(in<end) {
        const unsigned token=*in++,run=(token&127)+1;
        if(token&128) {const u16 value=word(in);in+=2;for(unsigned i=0;i<run;++i) *out++=value;}
        else for(unsigned i=0;i<run;++i) {*out++=word(in);in+=2;}
    }
    native_arena_=2;a2_ready_=false;work_.arena3_decode_quads+=world_pixels;
}
u16 SarielView::source_quad(int wx,int wy)
{
    ++work_.source_quad_reads;
    if(pending_arena_ || returned_) return reinterpret_cast<const u16*>(data_+arena_native_)[wy*320+wx];
    unsigned sample=wy*320+wx;
    if(wx>=152 && wx<176 && wy>=64 && wy<88) sample=world_pixels+shield_*576+(wy-64)*24+wx-152;
    else if(wx>=148 && wx<196 && wy>=16 && wy<64) sample=world_pixels+8*576+wand_*2304+(wy-16)*48+wx-148;
    else if(wx>=140 && wx<188 && wy>=88 && wy<136) sample=vortex_map_pixels+dress_*2304+(wy-88)*48+wx-140;
    return reinterpret_cast<const u16*>(data_+bird_native_)[sample];
}
void SarielView::prepare_gust(const SarielOpeningState &s)
{
    auto *lease=wind_lease();
    if(!wind_owned_) {
        // Halfword reads from VRAM; all writes wait for present()/VBlank.
        auto *saved=reinterpret_cast<u16*>(lease);
        for(unsigned i=0;i<wind_tile_bytes/2;++i) saved[i]=BG_TILE_RAM(0)[i];
        saved=reinterpret_cast<u16*>(lease+wind_saved_map);
        for(unsigned i=0;i<wind_map_bytes/2;++i) saved[i]=BG_MAP_RAM(8)[i];
        saved=reinterpret_cast<u16*>(lease+wind_saved_palette);
        for(int i=0;i<16;++i) saved[i]=BG_PALETTE[240+i];
        wind_old_priority_=bgGetPriority(g_bg_id_tiles);
        wind_old_bg_priority_=bgGetPriority(g_bg_id_background);
        wind_was_visible_=bool(REG_DISPCNT&(1<<9));
        wind_owned_=true;wind_pattern_ready_=false;wind_palette_state_=-1;
        wind_star_cel_=8+s.frame%2;wind_star_ink_=2+s.frame%4;
        work_.wind_backup_bytes+=wind_saved_palette+32;
        auto *map=reinterpret_cast<u16*>(lease+wind_new_map);
        std::memset(map,0,wind_map_bytes);
        wind_map_dirty_=true;
    }
    wind_visible_=s.gust_column>=0;
    // Screen-anchored wind, unaffected by player camera motion. Keep the
    // serial (not the rewound source column) for uninterrupted wind motion.
    wind_x_=-(s.gust_serial-1)*8;
    if(!wind_visible_ || wind_pattern_ready_) return;
    // Complete shape bank: four independent rows, not eight reused column
    // variants. All bars are4x1 and4px aligned, with blank odd scanlines.
    auto *tiles=lease+wind_new_tiles;
    std::memset(tiles,0,wind_tile_bytes);
    for(unsigned shape=0;shape<81;++shape) for(unsigned variant=0;variant<3;++variant) {
        unsigned digits=shape;const unsigned tile=1+shape*3+variant;
        for(unsigned row=0;row<4;++row,digits/=3) {
            const unsigned position=digits%3;
            if(!position) continue;
            const unsigned start=(position-1)*4;
            const u8 ink=wind_inks[wind_mix(shape*12+variant*4+row+0x243F6A88u)%5];
            for(int dot=0;dot<4;++dot) {
                const unsigned x=start+dot,at=tile*32+row*8+x/2;
                tiles[at]|=ink<<((x&1)*4);
            }
        }
    }
    // Seed from already-consumed source offsets. Each of84 rows gets its own
    // random stream, independent of tile column and neighbouring rows. Choose
    // each4px cell with probability5/11 when its predecessor is empty, giving
    // expected5/16 occupancy (15.625% screen coverage including blank lines).
    u32 seed=0x6A09E667u;
    for(unsigned row=0;row<100;++row) seed=wind_mix(seed^(row*8+s.gust_offsets[row]));
    auto *map=reinterpret_cast<u16*>(lease+wind_new_map);
    const unsigned powers[]={1,3,9,27};
    for(unsigned row=0;row<84;++row) {
        u32 random=wind_mix(seed+(row+16)*0x9E3779B9u)|1;
        bool cells[128],previous=false;
        for(int warmup=0;warmup<32;++warmup) {
            const bool choose=wind_random(random)%11<5;previous=!previous && choose;
        }
        // Reject seam collisions instead of creating8px merged bars. Bound
        // even this one-time cosmetic work; the rare fallback clears one cell.
        unsigned attempt=0;
        do {
            for(auto &cell:cells) {
                const bool choose=wind_random(random)%11<5;cell=!previous && choose;previous=cell;
            }
        } while(cells[0] && cells[127] && ++attempt<16);
        if(cells[0] && cells[127]) cells[127]=false;
        // Randomise the ring origin per row too, so seam rejection cannot
        // bias a fixed screen column. Rotation preserves the blank gaps.
        const unsigned rotation=wind_random(random)&127;
        for(unsigned col=0;col<64;++col) {
            const unsigned left=(col*2+rotation)&127;
            const unsigned position=cells[left] ? 1 : (cells[(left+1)&127] ? 2 : 0);
            map[(col/32)*1024+(3+row/4)*32+col%32]+=position*powers[row%4];
        }
    }
    // Shapes are chosen per row above; colour variants do not affect coverage.
    for(unsigned row=3;row<24;++row) for(unsigned col=0;col<64;++col) {
        auto &entry=map[(col/32)*1024+row*32+col%32];
        entry=TILE_PALETTE(15)|(1+entry*3+wind_mix(seed+row*64+col)%3);
    }
    wind_pattern_ready_=true;wind_tiles_dirty_=true;
}
void SarielView::publish_gust()
{
    if(!gust_mode_) return;
    if(!wind_visible_) {bgHide(g_bg_id_tiles);return;}
    const auto *lease=wind_lease();
    if(wind_map_dirty_) {
        DC_FlushRange(lease+wind_new_map,wind_map_bytes);
        dmaCopyHalfWords(3,lease+wind_new_map,BG_MAP_RAM(8),wind_map_bytes);
        work_.wind_map_bytes+=wind_map_bytes;wind_map_dirty_=false;
    }
    if(wind_tiles_dirty_) {
        DC_FlushRange(lease+wind_new_tiles,wind_tile_bytes);
        dmaCopyHalfWords(3,lease+wind_new_tiles,BG_TILE_RAM(0),wind_tile_bytes);
        work_.wind_tile_bytes+=wind_tile_bytes;wind_tiles_dirty_=false;
    }
    if(wind_palette_state_!=pending_bg_) {
        const auto *cache=data_+offsets_[0];
        const auto *codes=pending_arena_==2 ? reinterpret_cast<const u16*>(cache+dword(cache+12)) : reinterpret_cast<const u16*>(data_+bird_native_)+bird_map_pixels;
        const auto *rgb=pending_arena_==2 ? reinterpret_cast<const u16*>(cache+dword(cache+16))+pending_bg_*dword(cache+8) : reinterpret_cast<const u16*>(data_+bird_rgb_)+pending_bg_*rgb_colors_;
        for(int i=0;i<3;++i) {
            const u16 color=pending_arena_==3 ? word(return_+16+56*48+((pending_bg_&1)*3+i)*2) : rgb[codes[0xCC22+i*0x11]]&0x7FFF;
            BG_PALETTE[241+i]=pending_arena_==3 && (pending_bg_&2) ? video_bomb_indigo(color) : color;
        }
        wind_palette_state_=pending_bg_;work_.wind_palette_writes+=3;
    }
    bgSetPriority(g_bg_id_tiles,3);bgShow(g_bg_id_tiles);wind_installed_=true;
}
void SarielView::end_gust()
{
    if(!wind_owned_) return;
    if(REG_VCOUNT<192) swiWaitForVBlank();
    if(wind_installed_) {
        const auto *lease=wind_lease();
        DC_FlushRange(lease,wind_tile_bytes);dmaCopyHalfWords(3,lease,BG_TILE_RAM(0),wind_tile_bytes);
        DC_FlushRange(lease+wind_saved_map,wind_map_bytes);dmaCopyHalfWords(3,lease+wind_saved_map,BG_MAP_RAM(8),wind_map_bytes);
        const auto *pal=reinterpret_cast<const u16*>(lease+wind_saved_palette);
        for(int i=0;i<16;++i) BG_PALETTE[240+i]=pal[i];
    }
    bgSetPriority(g_bg_id_tiles,wind_old_priority_);
    bgSetPriority(g_bg_id_background,wind_old_bg_priority_);
    if(wind_was_visible_) bgShow(g_bg_id_tiles);else bgHide(g_bg_id_tiles);
    wind_owned_=wind_installed_=false;
    bgSetScrollf(g_bg_id_tiles,camera.left*256,0);
}
void SarielView::draw_birds(const SarielOpeningState &s)
{
    if(s.arena) return; // the copied GRP erased old bird/egg/star graphics
    const bool eggs=!gust_mode_ && s.pattern==2 && s.frame>=50 && s.frame<200;
    for(const auto &b:s.birds) if(b.alive && b.visible) effect_mask(b.x,b.y,b.cel,15);
    if(eggs) for(int i=s.eggs-1;i>=0;--i) effect_mask(s.egg_x[i],s.egg_y[i],0,15);
    if(s.star_visible) effect_mask(s.star_x>>4,s.star_y>>4,gust_mode_ ? wind_star_cel_ : 8+s.frame%2,gust_mode_ ? wind_star_ink_ : 2+s.frame%4);
}
u16 SarielView::effect_color(int ink) const
{
    // SF22 solid tables already include the bomb transform; first-form tables
    // do not. Shared opaque masks/rays must never invert second-form ink twice.
    return !form2_loaded_ && video_bomb_inverted() ? video_bomb_indigo(colors_[ink]) : colors_[ink];
}
void SarielView::effect_mask(int left,int top,int cel,int ink)
{
    const int x0=half_floor(left)-camera.left,y0=half_floor(top)-8;
    const auto *mask=effects_+16+cel*256;const u16 color=effect_color(ink);
    work_.effect_mask_checks+=256;
    for(int y=0;y<16;++y) {
        if(y0+y<24 || y0+y>=192) continue;
        for(int x=0;x<16;) {
            if(!mask[y*16+x]) {++x;continue;}
            const int start=x++;while(x<16 && mask[y*16+x]) ++x;
            const int a=std::max(0,x0+start),b=std::min(256,x0+x);
            if(a>=b) continue;
            canvas_hline(a,y0+y,b-a,color);
            if(form2_loaded_) work_.form2_effect_pixels+=b-a;
            else if(pending_arena_==3) work_.arena4_pixels+=b-a;else work_.bird_pixels+=b-a;
        }
    }
}
void SarielView::draw_spawn_ray(const SarielOpeningState &s)
{
    if(!s.ray_visible) return;
    // Rasterize once at DS resolution: no native byte flush/unput replay,
    // background reads, coverage mixing, per-pixel palette or colour sorting.
    int x=160,y=half_floor(s.ray_center_y),tx=half_floor(s.ray_x),ty=half_floor(s.ray_y);
    const int dx=std::abs(tx-x),dy=-std::abs(ty-y),sx=x<tx ? 1 : -1,sy=y<ty ? 1 : -1;
    int error=dx+dy;const u16 ink=effect_color(7);
    for(;;) {
        if(x>=camera.left && x<camera.left+256 && y>=32 && y<200) canvas_hline(x-camera.left,y-8,1,ink);
        ++work_.arena3_ray_samples;
        if(x==tx && y==ty) break;
        const int twice=2*error;
        if(twice>=dy) {error+=dy;x+=sx;}
        if(twice<=dx) {error+=dx;y+=sy;}
    }
}
void SarielView::vortex(int left,int top,int cel)
{
    // Preserve logical launch alignment instead of the PC-98 byte-snapped X.
    // Odd native coordinates use independently cached source coverage masks.
    const int x0=half_floor(left),y0=half_floor(top)-8;
    const auto *mask=data_+vortex_offset_+(cel*4+(top&1)*2+(left&1))*17*17;
    const auto *codes=reinterpret_cast<const u16*>(data_+bird_native_)+bird_map_pixels;
    const auto *colors=reinterpret_cast<const u16*>(data_+bird_rgb_)+pending_bg_*rgb_colors_;
    for(int y=0;y<17;++y) for(int x=0;x<17;++x) {
        const int wx=x0+x,wy=y0+y,m=mask[y*17+x];
        if(!m || wx<camera.left || wx>=camera.left+256 || wx<0 || wx>=320 || wy<24 || wy>=192) continue;
        const u16 code=(source_quad(wx,wy)&~nibble_masks[m])|(0x7777&nibble_masks[m]);
        canvas_hline(wx-camera.left,wy,1,colors[codes[code]]);
        ++work_.vortex_pixels;
    }
}
void SarielView::prepare_background()
{
    indexed_full_=!indexed_ready_ || indexed_arena_!=pending_arena_;indexed_parts_=0;
    auto *staged=reinterpret_cast<u8*>(quad_scratch());unsigned used=0;
    const auto *indices=indexed_scene();const unsigned arena=pending_arena_==3 ? 0 : pending_arena_;
    auto unpack=[&](unsigned entry) {
        const auto *e=indices+dword(indices+28)+(arena*21+entry)*12;
        unpack_indices(indices+dword(e),dword(e+4),staged+used);used+=dword(e+8);
    };
    if(indexed_full_) {unpack(0);unpack(20);}
    const unsigned first[]={1,9,17};
    for(int part=0;part<3;++part) if((pending_arena_ || part==2 || returned_) && (indexed_full_ || indexed_pose_[part]!=indexed_pending_pose_[part])) {
        indexed_parts_|=1u<<part;
        const int pose=indexed_pending_pose_[part];
        if(returned_ && part==1 && pose<3) {std::memcpy(staged+used,return_+(pose ? 2716+(pose-1)*2688 : 16),2688);used+=2688;}
        else if(returned_ && part==1 && pose==3) unpack(first[part]+7);
        else unpack(first[part]+indexed_pending_pose_[part]);
    }
    work_.background_index_pixels+=used;
}
void SarielView::publish_background()
{
    const auto *staged=reinterpret_cast<const u8*>(quad_scratch());unsigned used=0;
    auto publish=[&](int left,int top,int width,int height) {
        DC_FlushRange(staged+used,width*height);
        for(int y=0;y<height;++y) dmaCopyHalfWords(3,staged+used+y*width,BG_BMP_RAM(4)+(top+y)*256+left/2,width);
        used+=width*height;work_.background_bytes+=width*height;
    };
    if(indexed_full_) {
        publish(0,0,320,192);
        // DS row0 is native row16. Repeat the source's200-row wrap into
        // hardware's256-row margins, supporting signed shake through10px.
        const auto border=used;publish(0,192,320,8);used=border;publish(0,248,320,8);
        for(int y=0;y<2;++y) {
            DC_FlushRange(staged+y*320,320);
            dmaCopyHalfWords(3,staged+y*320,BG_BMP_RAM(4)+(200+y)*256,320);
            DC_FlushRange(staged+(190+y)*320,320);
            dmaCopyHalfWords(3,staged+(190+y)*320,BG_BMP_RAM(4)+(246+y)*256,320);
        }
        work_.background_bytes+=1280;
    }
    for(int part=0;part<3;++part) if(indexed_parts_&(1u<<part)) {
        const auto &r=indexed_rects[part];publish(r[0],r[1],r[2],r[3]);
    }
    for(int part=0;part<3;++part) indexed_pose_[part]=indexed_pending_pose_[part];
    indexed_ready_=true;indexed_arena_=pending_arena_;camera_=camera.left;bg_state_=pending_bg_;arena_=pending_arena_;
}
void SarielView::put_native_pose(int part,const u8 *alpha,unsigned source)
{
    auto *map=reinterpret_cast<u16*>(data_+arena_native_);const auto *native=reinterpret_cast<const u16*>(data_+bird_native_);
    const auto &r=a2_rects[part];const int stride=r[2]/4;
    for(int y=0;y<r[3];++y) for(int group=0;group<stride;++group) {
        const unsigned top=alpha[y*2*stride+group],bottom=alpha[(y*2+1)*stride+group];
        if(!(top|bottom)) continue;
        for(int col=0;col<4;++col) {
            const unsigned a=(top>>(6-col*2))&3,b=(bottom>>(6-col*2))&3;
            const unsigned mask=((a&1)<<1)|(a>>1)|((b&1)<<3)|((b>>1)<<2);
            if(!mask) continue;
            ++work_.arena2_native_checks;const int x=group*4+col,at=(r[1]+y)*320+r[0]+x;
            map[at]=(map[at]&~nibble_masks[mask])|(native[source+y*r[2]+x]&nibble_masks[mask]);
        }
    }
}
void SarielView::prepare_arena2(const SarielOpeningState &s)
{
    auto *map=reinterpret_cast<u16*>(data_+arena_native_);
    auto *lowered=memory_+65536+256*192; // existing unused64-row canvas tail
    if(!a2_ready_) {
        for(int y=0;y<48;++y) for(int x=0;x<48;++x) lowered[y*48+x]=map[(16+y)*320+148+x];
        a2_shield_puts_=s.shield_puts;a2_dress_puts_=s.dress_puts;a2_wand_=0;a2_ready_=true;
    }
    auto change=[&](int x,int y,u16 value) {
        map[y*320+x]=value;
    };
    const unsigned extra=arena_native_-32+127520;
    if(s.shield_puts!=a2_shield_puts_ && s.shield>=0)
        put_native_pose(0,data_+extra+s.shield*288,world_pixels+(4+s.shield)*576);
    if(s.dress_puts!=a2_dress_puts_ && s.dress>=0)
        put_native_pose(1,data_+arena_native_+world_pixels*2+s.dress*1152,vortex_map_pixels+(4+s.dress)*2304);
    if(s.wand!=a2_wand_) {
        if(!s.wand) {
            work_.arena2_native_checks+=48*48;
            for(int y=0;y<48;++y) for(int x=0;x<48;++x) change(148+x,16+y,lowered[y*48+x]);
        } else put_native_pose(2,data_+extra+1152+(s.wand-1)*1152,world_pixels+8*576+s.wand*2304);
    }
    a2_shield_puts_=s.shield_puts;a2_dress_puts_=s.dress_puts;a2_wand_=s.wand;
}
bool SarielView::draw_air_particle(int x,int y,const u8 *native)
{
    const int px=half_floor(x),py=half_floor(y)-8;
    if(x<0 || x>=640 || y<64 || y>=400 || px<camera.left || px>=camera.left+256) return false;
    // Quantize the particle to ONE DS pixel, like A3/A4. Native scenery is
    // only an occlusion mask: any Air sample admits full solid ink, never an
    // average of particle and backdrop RGB. No adjacent fractional coverage.
    const u16 base=native ? word(native+(py*320+px)*2) : source_quad(px,py);
    ++work_.particle_mask_checks;
    if((base&15)!=12 && ((base>>4)&15)!=12 && ((base>>8)&15)!=12 && (base>>12)!=12) return false;
    canvas_hline(px-camera.left,py,1,effect_color(4));++work_.particle_pixels;return true;
}
void SarielView::draw_arena_effects(const SarielOpeningState &s)
{
    const bool third=s.arena==2;
    if(third) {
        for(const auto &p:s.wavy_particles) if(p.alive && p.visible) {
            const int x=polar_y_fast(p.x,16,static_cast<unsigned char>(p.age));
            if(draw_air_particle(x,p.y)) ++work_.arena3_pixels;
        }
        draw_spawn_ray(s);return;
    }
    for(const auto &p:s.particles) if(p.alive && p.visible) {
        const int left=(p.x&7)==7 ? p.x-7 : p.x; // preserve native byte-edge quirk
        if(draw_air_particle(left,p.y)) ++work_.arena2_pixels;
    }
    if(!s.flake.moving && !s.flake.detonating) return;
    auto *quad=quad_scratch();auto *touched=reinterpret_cast<u8*>(quad+256*192);
    auto *pixels=a2_effect_list(memory_);unsigned count=0;
    auto put=[&](int x,int y,int ink) {
        const int px=half_floor(x)-camera.left,py=half_floor(y)-8;
        if(x<0 || x>=640 || y<64 || y>=400 || px<0 || px>=256 || py<24 || py>=192) return;
        const unsigned at=py*256+px,bit=1u<<(at&7),sample=((y&1)*2+(x&1))*4;
        const u16 base=source_quad(px+camera.left,py);
        if(!count) std::memset(touched,0,256*192/8);
        if(!(touched[at/8]&bit)) {quad[at]=base;touched[at/8]|=bit;pixels[count++]=at;}
        quad[at]=(quad[at]&~(15<<sample))|(ink<<sample);
    };
    const auto &f=s.flake;
    auto shape=[&](int x,int y,int cel) {
        if(x<0 || x>=640 || y<0 || y>=400) return;
        const auto *rows=data_+arena_native_-32+127520+3456+cel*8;
        for(int dy=0;dy<8;++dy) for(int dx=0;dx<8;++dx) if(rows[dy]&(128>>dx)) put(x+dx,y+dy,7);
    };
    if(f.moving) shape(TO_PIXEL(f.x),TO_PIXEL(f.y),1);
    const auto *codes=reinterpret_cast<const u16*>(data_+bird_native_)+bird_map_pixels;
    const auto *rgb=reinterpret_cast<const u16*>(data_+bird_rgb_)+pending_bg_*rgb_colors_;
    for(unsigned i=0;i<count;++i) {
        const unsigned at=pixels[i];
        canvas_hline(at%256,at/256,1,rgb[codes[quad[at]]]);
        ++work_.arena2_pixels;++work_.arena2_effect_scan_pixels;
    }
    // Detonation clouds are opaque DS pixels. Preserve the source's ellipse
    // points/grouping and star mask, but never mix their ink with scenery or
    // the already-drawn particles/flake. Later rings/star overwrite earlier ink.
    auto solid=[&](int x,int y,int ink) {
        const int px=half_floor(x)-camera.left,py=half_floor(y)-8;
        if(x<0 || x>=640 || y<64 || y>=400 || px<0 || px>=256) return;
        canvas_hline(px,py,1,effect_color(ink));++work_.arena2_solid_pixels;
    };
    auto ellipse=[&](int rx,int ry,int ink,int step) {
        int previous=-1;unsigned dots=0;
        for(int a=0;a<256;a+=step) {
            const int x=polar_x_fast(TO_PIXEL(f.x),rx,a),y=polar_y_fast(f.center_y,ry,a),offset=y*80+(x>>3);
            if(offset!=previous) {
                if(x>=0 && x<640 && previous>=0 && previous<32000)
                    for(int bit=0;bit<8;++bit) if(dots&(128>>bit)) solid((previous%80)*8+bit,previous/80,ink);
                previous=offset;dots=128>>(x&7);
            } else dots|=128>>(x&7);
        }
    };
    if(f.detonating) {
        ellipse(f.outer1,f.outer2,f.phase<8 ? 6 : 5,8);
        ellipse(f.outer2,f.outer1,f.phase<8 ? 6 : 5,8);ellipse(f.inner,f.inner,7,6);
        if(f.star_visible && f.star_x>=0 && f.star_x<640 && f.star_y>=0 && f.star_y<400) {
            const auto *rows=data_+arena_native_-32+127520+3456;
            for(int y=0;y<8;++y) for(int x=0;x<8;++x) if(rows[y]&(128>>x)) solid(f.star_x+x,f.star_y+y,7);
        }
    }
}
void SarielView::draw_arena4(const SarielOpeningState &s)
{
    if(!s.frame && !s.pattern && !s.patterns_done && (s.phase==7 || s.checkpoint)) return; // copied GRP or legacy isolated limit; active phase8 retains its frozen ink
    for(const auto &p:s.particles) if(p.alive && p.visible && p.x>=0 && p.x<640 && p.y>=64 && p.y<400)
        canvas_hline(half_floor(p.x)-camera.left,half_floor(p.y)-8,1,effect_color(4));
    for(const auto &b:s.birds) if(b.alive && b.visible) effect_mask(b.x,b.y,b.cel,15);
    // Immutable per-side descriptors support both source ray velocities and
    // the initial vortex cels. Never replay native eraser/history work.
    for(const auto &d:s.arena4_debris) if(d.visible) effect_mask(d.x,d.y,d.cel<3 ? 13+d.cel : 7+d.cel,7);
    draw_spawn_ray(s);
}
bool SarielView::present(int death_shake)
{
    if(!active_ || !pending_ || (!intro_ && !canvas_buffer_ready()) || REG_VCOUNT<192 ||
        REG_VCOUNT>=(intro_ && intro_revealed_ ? 263 : 200) || camera.left<0 || camera.left>64) return false;
    if(form_change_hud_) {
        // Hide BG0 text and OBJ in BOTH upper-HUD windows; admit BG2 there.
        // The cached HUD tiles/OAM stay intact, so restoring the exact window
        // state at gameplay's commit cannot leave icons hidden by a cache hit.
        REG_WININ=(form_change_window_&~0x1111)|0x0404;
    }
    if(intro_) {
        // Combat's eight-scanline upload gate is unnecessary here: intro ink
        // is already composed and this commit only changes brightness. A late
        // VBlank IRQ return must not add a second hold to the source timeline.
        REG_MASTER_BRIGHT=brightness_ ? (1<<14)|brightness_ : 0;
        if(!intro_revealed_) {video_stage_reveal(true);intro_revealed_=true;}
        pending_=false;return true;
    }
    if(form2_) {
        const int shake=death_shake<0 ? video_bomb_shake() : death_shake;
        if(!form2_loaded_) camera.snap_center();
        const auto *asset=data_;
        if(form2_loaded_ && form2_install_) {
            g_bg_id_background=bgInitHidden(3,BgType_Bmp8,BgSize_B8_512x256,4,0);
            bgSetPriority(g_bg_id_background,3);bgWrapOn(g_bg_id_background);
            for(int i=0;i<208;++i) BG_PALETTE[i]=0; // never touch HUD208..255
        }
        if(form2_loaded_ && form2_state_!=form2_pending_state_) {
            const unsigned count=dword(asset+56);
            // Supply NORMAL pulse/flash colours to the shared bomb owner; it
            // applies its approved indigo exactly once, as in first-form Bmp8.
            copy_words(BG_PALETTE,asset+dword(asset+52)+(form2_pending_state_&~2)*count*2,count*2);
            video_bomb_palette_changed();work_.palette_writes+=count;
        }
        bgSetScroll(g_bg_id_background,form2_loaded_ ? camera.left : 0,-shake);bgSetScroll(g_bg_id_canvas,0,-shake);
        bgSetScroll(g_bg_id_tiles,camera.left,-shake);
        if(shake) for(int slot=0;slot<128;++slot) {
            if(slot==OAM_SLOT_ORB_ARROW || slot==OAM_SLOT_BOSS_ARROW || (slot>=48 && slot<75)) continue;
            const auto &entry=oamMain.oamMemory[slot];oamSetXY(&oamMain,slot,entry.x,entry.y+shake);
        }
        if(form2_loaded_) restore_form_change_hud(); // first indexed gameplay commit, not the A5/A6 bridge
        video_bomb_commit(true);bgShow(g_bg_id_background);oamUpdate(&oamMain);bgUpdate();video_stage_reveal(true);
        if(form2_loaded_ && form2_install_) {
            const auto *indices=asset+dword(asset+48);DC_FlushRange(indices,320*200);
            auto publish=[&](int src,int dst,int rows) {
                for(int y=0;y<rows;++y) dmaCopyHalfWords(3,indices+(src+y)*320,BG_BMP_RAM(4)+(dst+y)*256,320);
                work_.form2_upload_bytes+=rows*320;
            };
            publish(0,0,200);publish(0,200,2);publish(190,246,10);
            work_.background_index_pixels+=320*200;form2_install_=false;
            canvas_buffer_prepare();
        }
        if(form2_loaded_) form2_state_=form2_pending_state_;
        const bool shown=canvas_buffer_present(true,true);pending_=false;return shown;
    }
    if(!pending_arena_ && !returned_) {
        if(last_shield_!=shield_) {upload_sprite(0,shield_);last_shield_=shield_;}
        if(last_dress_!=dress_) {upload_sprite(1,dress_);last_dress_=dress_;}
    }
    if(!indexed_ready_) {
        g_bg_id_background=bgInitHidden(3,BgType_Bmp8,BgSize_B8_512x256,4,0);
        bgSetPriority(g_bg_id_background,3);bgWrapOn(g_bg_id_background);
    }
    if(!indexed_ready_ || last_flash_!=pending_flash_ || indexed_arena_!=pending_arena_) {
        copy_words(BG_PALETTE,indexed_scene()+32+((pending_arena_==3 ? 0 : pending_arena_)*416+pending_flash_*208)*2,416);
        if(pending_arena_<2) copy_words(SPRITE_PALETTE+112,data_+offsets_[5]+pending_flash_*288,288);
        video_bomb_palette_changed();video_bomb_obj_palette_changed();work_.palette_writes+=pending_arena_>=2 ? 208 : 352;
    }
    video_bomb_commit(true);
    const int shake=death_shake<0 ? shake_+video_bomb_shake() : death_shake;
    if(!gust_mode_ && wind_owned_) {
        end_gust();
        // Restoration DMA uses a different source; keep the canvas's prepared
        // cache range explicit before its own transfer (only on handoff).
        canvas_buffer_prepare();
    }
    video_apply_death_shake(shake,true);
    if(gust_mode_ && wind_visible_) {
        // BG3 scenery masks priority-3 wind. Priority-2 boss OBJ still win
        // their tie with BG3; player, canvas and HUD remain above both.
        bgSetPriority(g_bg_id_background,2);
        // Multiplication avoids the SDK integer helper's signed-negative shift.
        bgSetScrollf(g_bg_id_tiles,wind_x_*256,-shake*256);++work_.wind_scroll_updates;
    }
    // Commit affine references EARLY, before canvas/full hit-flash uploads.
    // Rewriting them after a long DMA restarts scanout mid-screen and looks
    // like violent damage shake even when the requested shake is zero.
    bgShow(g_bg_id_background);oamUpdate(&oamMain);video_stage_reveal(true);
    // A2's whole-pixel particles can be widely separated too. Reuse the same
    // bounded sparse runs as A3/A4 instead of uploading their transparent gaps.
    const bool shown=canvas_buffer_present(true,pending_arena_>=1);publish_background();publish_gust();
    if(shown && intro_handoff_) {
        // Only this complete VBlank commit can remove the opaque intro from
        // the upper strip: indexed scenery and prepared HUD/OAM now agree.
        video_canvas_foreground_end();intro_handoff_=false;
    }
    last_flash_=pending_flash_;pending_=false;return shown;
}
bool sariel_form_change_asset_valid(const void *data,size_t size)
{
    if(!data || size<64 || size>256000) return false;
    const auto *p=static_cast<const u8*>(data);const unsigned a=dword(p+16),b=dword(p+20);
    if(std::memcmp(p,"SFC2",4) || dword(p+4)!=size || dword(p+8)!=256 || dword(p+12)!=192 ||
        !a || a>256 || !b || b>256 || dword(p+52)!=2 || dword(p+56)!=4 || dword(p+60)) return false;
    const unsigned lengths[]={256*192,256*192,4*2*352*2,a*2,b*2,4*352*2,5*48};
    unsigned at=64;
    for(int i=0;i<7;++i) {if(dword(p+24+i*4)!=at || lengths[i]>size-at) return false;at+=lengths[i];}
    if(at!=size) return false;
    for(unsigned i=0;i<256*192;++i) if(p[64+i]>=a || p[64+256*192+i]>=b) return false;
    for(unsigned i=dword(p+32);i<dword(p+36);i+=2) if(word(p+i)&0x8000) return false;
    for(unsigned i=dword(p+36);i<dword(p+44);i+=2) if(!(word(p+i)&0x8000)) return false;
    for(unsigned i=dword(p+48);i<size;++i) if(p[i]>15) return false;
    return true;
}
bool SarielView::load_form_change()
{
    if(!read_cached_asset("nitro:/sariel_form_change.bin",offsets_[0],256000,sariel_form_change_asset_valid)) return false;
    work_.form_change_bytes=asset_diagnostics_.read_bytes;return true;
}
const char *sariel_asset_failure_name(SarielAssetFailure failure)
{
    switch(failure) {
    case SarielAssetFailure::None: return "none";
    case SarielAssetFailure::State: return "invalid view state";
    case SarielAssetFailure::Open: return "file open";
    case SarielAssetFailure::SeekEnd: return "seek end";
    case SarielAssetFailure::Tell: return "file size query";
    case SarielAssetFailure::Size: return "invalid file size";
    case SarielAssetFailure::Capacity: return "asset span capacity";
    case SarielAssetFailure::Allocation: return "asset RAM allocation";
    case SarielAssetFailure::SeekStart: return "file rewind";
    case SarielAssetFailure::Read: return "asset read";
    case SarielAssetFailure::TrailingData: return "unexpected trailing data";
    case SarielAssetFailure::EndRead: return "end-of-file read";
    case SarielAssetFailure::Close: return "file close";
    case SarielAssetFailure::Validation: return "asset validation";
    }
    return "unknown";
}
bool SarielView::asset_failure(SarielAssetFailure failure,int error)
{
    auto &d=asset_diagnostics_;d.failure=failure;d.error_number=error;
    std::snprintf(error_,sizeof(error_),"%s: %s",d.path ? d.path : "Sariel asset",sariel_asset_failure_name(failure));
#ifdef __NDS__
    // Capture before renderer/music cleanup. Close/validation failures have
    // already closed their stream; earlier failures still include its overhead.
    const auto info=mallinfo();d.heap_available=true;
    d.heap_start=reinterpret_cast<uintptr_t>(getHeapStart());
    d.heap_end=reinterpret_cast<uintptr_t>(getHeapEnd());
    d.heap_limit=reinterpret_cast<uintptr_t>(getHeapLimit());
    d.heap_used=info.uordblks;d.heap_free=info.fordblks;
#endif
    return false;
}
bool SarielView::read_cached_asset(const char *path,unsigned offset,unsigned maximum,bool (*valid)(const void *,size_t))
{
    asset_diagnostics_={};auto &d=asset_diagnostics_;d.path=path;d.allocation_bytes=data_size_;error_[0]=0;
    if(!active_ || !data_) return asset_failure(SarielAssetFailure::State);
    if(offset>data_size_) return asset_failure(SarielAssetFailure::Capacity);
    d.capacity=std::min(size_t(maximum),data_size_-offset);
    errno=0;FILE *file=std::fopen(path,"rb");
    if(!file) return asset_failure(SarielAssetFailure::Open,errno);
    auto fail=[&](SarielAssetFailure failure,int error=0) {
        d.stream_error=std::ferror(file)!=0;d.stream_eof=std::feof(file)!=0;
        asset_failure(failure,error);std::fclose(file);return false;
    };
    errno=0;if(std::fseek(file,0,SEEK_END)) return fail(SarielAssetFailure::SeekEnd,errno);
    errno=0;d.file_bytes=std::ftell(file);
    if(d.file_bytes<0) return fail(SarielAssetFailure::Tell,errno);
    if(d.file_bytes<64 || d.file_bytes>long(maximum)) return fail(SarielAssetFailure::Size);
    if(size_t(d.file_bytes)>d.capacity) return fail(SarielAssetFailure::Capacity);
    errno=0;if(std::fseek(file,0,SEEK_SET)) return fail(SarielAssetFailure::SeekStart,errno);
    auto *out=data_+offset;
    errno=0;d.read_bytes=std::fread(out,1,d.file_bytes,file);const int read_error=errno;
    if(d.read_bytes>=4) std::memcpy(d.magic,out,4);
    if(d.read_bytes>=8) d.declared_bytes=dword(out+4);
    if(d.read_bytes!=size_t(d.file_bytes) || std::ferror(file)) return fail(SarielAssetFailure::Read,read_error);
    errno=0;const int extra=std::fgetc(file),end_error=errno;
    if(extra!=EOF) return fail(SarielAssetFailure::TrailingData);
    if(std::ferror(file)) return fail(SarielAssetFailure::EndRead,end_error);
    d.stream_error=false;d.stream_eof=std::feof(file)!=0;
    errno=0;const bool closed=std::fclose(file)==0;const int close_error=errno;
    if(!closed) return asset_failure(SarielAssetFailure::Close,close_error);
    if(!valid(out,d.file_bytes)) return asset_failure(SarielAssetFailure::Validation);
    return true;
}
#ifdef HRTP_HOST_TEST
bool SarielView::begin_form2()
{
    if(!active_ || form2_) return false;
    if(!buffered_) {if(!canvas_buffer_begin(memory_+65536)) return false;buffered_=true;}
    intro_=false;camera.snap_center();canvas_clear();
    return load_form_change() && publish_form2();
}
#endif
bool SarielView::form_change(const SarielOpeningState &s)
{
    if(!active_ || !data_ || form2_ || s.phase!=99 || !s.checkpoint || s.health.hp!=0 || s.arena<0 || s.arena>3) return false;
    auto fail=[&](const char *why) {std::snprintf(error_,sizeof(error_),"%s",why);return false;};
    auto vblank=[]() {do {swiWaitForVBlank();} while(REG_VCOUNT<192 || REG_VCOUNT>=200);};
    // Reproject BEFORE freezing, including initial-A1's independent boss OBJ.
    // Retire transient attacks, not their approved arena/BOS artwork.
    camera.snap_center();video_bomb_reset();music_fade_out_nonblock();
    // Request HUD removal on the first lethal-hit VBlank. Keep it hidden
    // through the whole transition AND the direct-to-indexed staging bridge.
    form_change_window_=REG_WININ;form_change_hud_=true;
    SarielOpeningState frozen=s;frozen.flash=false;frozen.shake=0;frozen.circle=-1;frozen.vortex_cel=-1;
    frozen.ray_visible=frozen.star_visible=frozen.star_departing=false;frozen.flake={};
    for(auto &p:frozen.particles) p.alive=false;
    for(auto &p:frozen.wavy_particles) p.alive=false;
    for(auto &b:frozen.birds) b.alive=false;
    for(auto &d:frozen.arena4_debris) d.visible=false;
    for(auto &laser:frozen.lasers) laser={};
    canvas_begin_frame();if(!compose(frozen)) return fail("Cannot prepare centered form-change scene");
    // Preserve cached HUD OAM underneath the temporary window mask; source
    // blocks gameplay/player drawing during this page animation.
    for(int slot=0;slot<128;++slot) if(slot!=BOSS_OAM_SLOT && slot!=BOSS_OAM_SLOT+1 && !(slot>=48 && slot<75)) oamSetHidden(&oamMain,slot,true);
    canvas_clear();canvas_buffer_prepare();do {vblank();} while(!present());
    // All first-form readers are retired now. BG3/OAM retain the complete old
    // scene in VRAM; reuse ONLY the first256000 bytes of their obsolete RAM.
    if(!load_form_change()) return false;
    auto *asset=data_+offsets_[0];
    const auto *map=asset+dword(asset+24);
    const auto *old=asset+dword(asset+32)+s.arena*2*352*2;
    const auto *incoming=asset+dword(asset+36);
    const auto *masks=data_+offsets_[8];int palette=-1,diagonal=-1;
    SarielFormChange timeline;SarielFormChangeFrame f;
    while(timeline.next(f) && f.phase!=SarielFormChangeFrame::Complete) {
        u32 dirty[24]{};
        auto pixel=[&](int x,int y) {
            if(x<0 || x>=256 || y<0 || y>=192 || !diagonal_new(masks,x+32,y+8,f.diagonal)) return;
            const u16 color=word(incoming+map[y*256+x]*2);
            if(*canvas_at(x,y)!=color) {*canvas_at(x,y)=color;dirty[y/8]|=u32(1)<<(x/8);++work_.form_change_pixels;}
        };
        if(f.phase==SarielFormChangeFrame::Dissolve) {
            // Both images retain independent colours throughout the dissolve.
            // Touch ONLY newly crossed cells, exactly like the intro. Never
            // recolour the outgoing indexed BG/OBJ or already-revealed pixels.
            for(int step=diagonal+1;step<=f.diagonal;++step)
                for(int ty=0;ty<50;++ty) for(int tx:{step-ty,128-step-ty}) {
                    if(tx<0 || tx>=80) continue;
                    for(int y=0;y<4;++y) for(int x=0;x<4;++x) pixel(tx*4+x-32,ty*4+y-8);
                }
            work_.form_change_steps+=f.diagonal-diagonal;diagonal=f.diagonal;
        }
        // Retained canvas pixels are deliberately NOT combat dirty ink: only
        // changed tiles publish, without begin_frame erasing the dissolve.
        int first=24,last=-1;
        for(int row=0;row<24;++row) if(dirty[row]) {first=std::min(first,row);last=row;}
        if(last>=first) DC_FlushRange(canvas_at(0,first*8),(last-first+1)*8*256*2);
        vblank();camera.snap_center();
        bgSetScroll(g_bg_id_background,camera.left,-f.shake);bgSetScroll(g_bg_id_canvas,0,-f.shake);
        if(!s.arena && !s.returned) {
            oamSetXY(&oamMain,BOSS_OAM_SLOT,camera.x(280),Camera::y(192)+f.shake);
            oamSetXY(&oamMain,BOSS_OAM_SLOT+1,camera.x(304),Camera::y(144)+f.shake);
        }
        if(f.phase!=SarielFormChangeFrame::Dissolve && palette!=f.palette) {
            copy_words(BG_PALETTE,old+f.palette*704,416);
            if(!s.arena && !s.returned) copy_words(SPRITE_PALETTE+112,old+f.palette*704+416,288);
            work_.palette_writes+=!s.arena && !s.returned ? 352 : 208;
        }
        bgUpdate();oamUpdate(&oamMain);unsigned uploaded=0;
        for(int row=0;row<24;++row) for(int x=0;x<32;) {
            if(!(dirty[row]&(u32(1)<<x))) {++x;continue;}
            const int start=x++;while(x<32 && (dirty[row]&(u32(1)<<x))) ++x;
            for(int y=row*8;y<row*8+8;++y) dmaCopyHalfWords(3,canvas_at(start*8,y),BG_BMP_RAM(CANVAS_BMP_BLOCK)+y*256+start*8,(x-start)*16);
            uploaded+=(x-start)*128;
        }
        work_.form_change_upload_bytes+=uploaded;work_.form_change_peak_upload=std::max(work_.form_change_peak_upload,uploaded);
        ++work_.form_change_frames;if(f.sound) mdrv2_se_play(SFX_BOMB_ACTIVE);
        palette=f.palette;
    }
    return publish_form2();
}
bool SarielView::publish_form2()
{
    auto fail=[&](const char *why) {std::snprintf(error_,sizeof(error_),"%s",why);return false;};
    auto vblank=[]() {do {swiWaitForVBlank();} while(REG_VCOUNT<192 || REG_VCOUNT>=200);};
    auto *asset=data_+offsets_[0];
    // A5 now fully masks the top screen, including the hidden HUD strip.
    // Stage A6 BEHIND it, then switch BG3
    // and erase the overlay at one VBlank. Never expose a mixed indexed/RGB page.
    auto *staged=quad_scratch();const auto *map6=asset+dword(asset+28),*colors6=asset+dword(asset+40);
    for(unsigned i=0;i<256*192;++i) staged[i]=word(colors6+map6[i]*2);
    DC_FlushRange(staged,256*192*2);vblank();
    dmaCopyHalfWords(3,staged+24*256,BG_BMP_RAM(4)+24*256,256*168*2);
    vblank();DC_FlushRange(staged,256*24*2);
    dmaCopyHalfWords(3,staged,BG_BMP_RAM(4),256*24*2);
    // A5 still covers the complete screen, including the HUD. A6 is now
    // wholly staged in VRAM: no reader/DMA needs the old artwork or scratch.
    // Free the LARGE first-form allocations before Client::load releases
    // TENSI and allocates SHUGEN, leaving large contiguous holes on retries.
    end_gust();
    oamSetHidden(&oamMain,BOSS_OAM_SLOT,true);oamSetHidden(&oamMain,BOSS_OAM_SLOT+1,true);oamUpdate(&oamMain);
    if(shield_gfx_) {oamFreeGfx(&oamMain,shield_gfx_);shield_gfx_=nullptr;}
    std::free(indexed_);indexed_=nullptr;
    std::free(data_);data_=nullptr;data_size_=0;
    if(!music_play_track(NATIVE_SHUGEN)) return fail("Cannot start second-form music");
    // File I/O/IPC can overrun VBlank. Keep the opaque A5 canvas until a fresh
    // safe commit can install A6 and retire the overlay together.
    canvas_clear();canvas_buffer_prepare();vblank();
    g_bg_id_background=bgInitHidden(3,BgType_Bmp16,BgSize_B16_256x256,4,0);
    bgSetPriority(g_bg_id_background,3);bgWrapOn(g_bg_id_background);bgSetScroll(g_bg_id_background,0,0);
    bgSetScroll(g_bg_id_canvas,0,0);bgSetScroll(g_bg_id_tiles,camera.left,0);
    oamSetHidden(&oamMain,BOSS_OAM_SLOT,true);oamSetHidden(&oamMain,BOSS_OAM_SLOT+1,true);oamUpdate(&oamMain);
    bgShow(g_bg_id_background);bgUpdate();
    canvas_buffer_prepare(); // staging flush above must not replace the canvas publication range
    if(!canvas_buffer_present(true,true)) return fail("Cannot publish second-form canvas");
    form2_=true;pending_=false;return true;
}
bool sariel_form2_asset_valid(const void *data,size_t size)
{
    if(!data || size<64 || size>form2_capacity) return false;
    const auto *p=static_cast<const u8*>(data);const unsigned count=dword(p+16);
    const unsigned background_count=dword(p+56);
    if(std::memcmp(p,"SF22",4) || dword(p+4)!=size || dword(p+8)!=320 || dword(p+12)!=200 ||
        !count || count>3876 || dword(p+20)!=77 || dword(p+44)!=4 || background_count<2 || background_count>208 || dword(p+60)) return false;
    const unsigned lengths[]={320*200*2,65536*2,count*77*4*2,16*77*4*2,48};unsigned at=64;
    for(int i=0;i<5;++i) {if(dword(p+24+i*4)!=at || lengths[i]>size-at) return false;at+=lengths[i];}
    if(dword(p+48)!=at || 320*200>size-at) return false;
    at+=320*200;if(dword(p+52)!=at || background_count*77*4*2!=size-at) return false;
    const auto *lookup=p+dword(p+28);
    for(unsigned i=0;i<65536;++i) if(word(lookup+i*2)!=65535 && word(lookup+i*2)>=count) return false;
    for(unsigned i=0;i<320*200;++i) if(word(lookup+word(p+64+i*2)*2)==65535) return false;
    for(unsigned i=dword(p+32);i<dword(p+40);i+=2) if(!(word(p+i)&0x8000)) return false;
    for(unsigned i=dword(p+40);i<dword(p+48);++i) if(p[i]>15) return false;
    for(unsigned i=dword(p+48);i<dword(p+52);++i) if(!p[i] || p[i]>=background_count) return false;
    for(unsigned i=dword(p+52);i<size;i+=2) if(word(p+i)&0x8000) return false;
    return true;
}
bool SarielView::enable_form2()
{
    if(!active_ || !form2_ || form2_loaded_ || data_) {
        asset_diagnostics_={};asset_diagnostics_.path="nitro:/sariel_form2.bin";
        asset_diagnostics_.allocation_bytes=data_size_;return asset_failure(SarielAssetFailure::State);
    }
    // Only the compact second-form asset remains resident; first-form offsets
    // and their former 400000-byte prefix are no longer live storage.
    errno=0;data_=static_cast<u8*>(std::malloc(form2_capacity));
    if(!data_) {
        asset_diagnostics_={};asset_diagnostics_.path="nitro:/sariel_form2.bin";
        asset_diagnostics_.capacity=form2_capacity;
        return asset_failure(SarielAssetFailure::Allocation,errno);
    }
    data_size_=form2_capacity;
    if(!read_cached_asset("nitro:/sariel_form2.bin",0,form2_capacity,sariel_form2_asset_valid)) {
        std::free(data_);data_=nullptr;data_size_=0;return false;
    }
    form2_loaded_=form2_install_=true;form2_state_=-1;work_.form2_bytes+=asset_diagnostics_.read_bytes;return true;
}
bool SarielView::compose_form2(const SarielOpeningState &s)
{
    if(defeated_) return false;
    if((s.phase!=100 && s.phase!=101) || s.pulse_r<0 || s.pulse_r>10 || s.pulse_b<0 || s.pulse_b>6 || camera.left<0 || camera.left>64) return false;
    const auto *asset=data_,*native=asset+dword(asset+24);
    const int state=(s.pulse_r*7+s.pulse_b)*4+int(s.flash)+(video_bomb_inverted() ? 2 : 0);
    const auto *solid=asset+dword(asset+36)+state*32;
    for(int i=0;i<16;++i) colors_[i]=word(solid+i*2);
    form2_pending_state_=state; // no background scan, RGB resolution or camera upload
    // Same whole-pixel Air masking as A2/A3, with the existing per-state solid
    // ink table supplying flash/bomb treatment; no native RGB mixtures.
    for(const auto &p:s.horizontal) if(p.alive && p.visible) {
        int left=int(p.x);if((left&7)==7) left-=7;
        if(draw_air_particle(left,p.y,native)) ++work_.form2_effect_pixels;
    }
    if(s.warning_radius>=0) for(int angle=0;angle<256;++angle) {
        const int x=camera.x(polar_x_fast(320,s.warning_radius,angle)),y=Camera::y(polar_y_fast(185,s.warning_radius,angle));
        if(y>=24) canvas_hline(x,y,1,colors_[7]); // TH01 V_WHITE is7, not15
    }
    draw_spawn_ray(s);
    for(const auto &d:s.rain_debris) if(d.visible) {
        if(d.cel<3 || d.cel>5) return false;
        effect_mask(d.x,d.y,7+d.cel,7);
    }
    for(const auto &p:s.leaves) if(p.visible) {
        if(p.cel<0 || p.cel>5) return false;
        const int size=p.cel<3 ? 4 : 16,offset=p.cel<3 ? 0 : -12;
        const int left=camera.x(p.x/10+offset),top=Camera::y(p.y/10+offset);
        const auto *mask=p.cel<3 ? SarielLeaf_cels[p.cel] : SarielLeafSplash_cels[p.cel-3];
        work_.form2_leaf_checks+=size*size;
        for(int y=0;y<size;++y) if(top+y>=24 && top+y<192) for(int x=0;x<size;++x)
            if(mask[y*size+x] && left+x>=0 && left+x<256) {canvas_hline(left+x,top+y,1,colors_[7]);++work_.form2_effect_pixels;}
    }
    pending_=true;return true;
}
void SarielView::restore_form_change_hud()
{
    if(!form_change_hud_) return;
    REG_WININ=form_change_window_;form_change_hud_=false;
}
bool SarielView::defeat(const SarielOpeningState &s)
{
    if(!active_ || !form2_loaded_ || form2_install_ || defeated_ ||
       s.phase!=101 || !s.checkpoint || s.health.hp!=0) return false;
    music_stop(); // before any setup; source stops SHUGEN on the lethal update
    video_bomb_reset();camera.snap_center();
    const auto *asset=data_,*palette=asset+dword(asset+52);
    const unsigned count=dword(asset+56);
    // State0 already contains the clean GRP palette with pulse6 black. Keep
    // it FIXED throughout the movie: native main-engine brightness owns fading.
    // No signature recovery, background scan/upload, or per-step recolouring.
    const u16 master=REG_MASTER_BRIGHT;
    defeat_window_=REG_WININ;defeat_layers_=REG_DISPCNT&0x0f00;defeat_owned_=true;
    defeated_=true;pending_=false;int brightness=-1;
    SarielDefeat timeline;SarielDefeatFrame f;
    while(timeline.next(f)) {
        do {swiWaitForVBlank();} while(REG_VCOUNT<192 || REG_VCOUNT>=200);
        if(f.frame==1) {
            // Entire source GRP replaces actors and HUD on BOTH pages. Keep
            // cached palettes/leases intact for exact navigation/new-game cleanup.
            for(int slot=0;slot<128;++slot) oamSetHidden(&oamMain,slot,true);
            oamUpdate(&oamMain);bgHide(0);bgHide(g_bg_id_tiles);bgHide(g_bg_id_canvas);
            REG_WININ=(defeat_window_&~0x1f1f)|0x0808;
            for(unsigned i=0;i<count;++i) BG_PALETTE[i]=word(palette+i*2);
            work_.palette_writes+=count;++work_.defeat_palette_steps;
        }
        // Map the source's15-to-black progression onto hardware0..16. The
        // onset, even-step cadence and first fully-black iteration220 stay put.
        const int amount=(std::min(f.fade,15)*16+7)/15;
        if(amount!=brightness) {
            REG_MASTER_BRIGHT=amount ? (2<<14)|amount : 0;
            ++work_.defeat_brightness_steps;brightness=amount;
        }
        bgSetScroll(g_bg_id_background,32,-f.shake);bgShow(g_bg_id_background);bgUpdate();
        ++work_.defeat_frames;++work_.defeat_vblanks;
        if(f.sound) mdrv2_se_play(SFX_BOMB_ACTIVE);
        if(f.music_fade) music_fade_out_nonblock(); // source170, despite already stopped
        for(int hold=1;hold<f.hold;++hold) {swiWaitForVBlank();++work_.defeat_vblanks;}
    }
    // Pin the already-black page once before releasing native darkness, so
    // ending text can be visible without revealing A6. This is not the fade.
    for(unsigned i=0;i<count;++i) BG_PALETTE[i]=0;
    work_.palette_writes+=count;++work_.defeat_palette_steps;
    REG_MASTER_BRIGHT=master; // never alter sub-screen brightness or blend owner
    // Only text returns on the centered black scene. Combat stays retired until
    // end() restores the prior layer/window ownership on navigation/new game.
    REG_WININ=defeat_window_;bgShow(0);return true;
}
void SarielView::end()
{
    if(intro_handoff_) {video_canvas_foreground_end();intro_handoff_=false;}
    restore_form_change_hud(); // also recover exactly after a failed/aborted transition
    if(defeat_owned_) {
        REG_WININ=defeat_window_;
        for(int layer=0;layer<4;++layer) {if(defeat_layers_&(1<<(8+layer))) bgShow(layer);else bgHide(layer);}
        defeat_owned_=false;
    }
    if(active_) {
        end_gust();
        oamSetHidden(&oamMain,BOSS_OAM_SLOT,true);oamSetHidden(&oamMain,BOSS_OAM_SLOT+1,true);oamUpdate(&oamMain);
        video_bomb_reset();if(buffered_) canvas_buffer_end();canvas_clear();
        g_bg_id_background=bgInitHidden(3,BgType_Bmp8,BgSize_B8_512x256,4,0);bgSetPriority(g_bg_id_background,3);
        DC_FlushRange(memory_,128*1024);dmaCopyHalfWords(3,memory_,BG_BMP_RAM(4),128*1024);
        for(int i=0;i<256;++i) BG_PALETTE[i]=saved_palette_[i];
        for(int i=0;i<144;++i) SPRITE_PALETTE[112+i]=saved_obj_[i];
        video_apply_camera();bgShow(g_bg_id_background);active_=pending_=buffered_=false;
    }
    if(shield_gfx_) {oamFreeGfx(&oamMain,shield_gfx_);shield_gfx_=nullptr;}
    std::free(memory_);std::free(data_);std::free(indexed_);memory_=nullptr;data_=nullptr;indexed_=nullptr;data_size_=0;
}
bool sariel_entrance_play(SarielView &view)
{
    CanvasForegroundScope foreground;SarielIntro timeline;SarielIntroFrame f;
    while(timeline.next(f)) {
        if(!view.compose(f)) return false;
        do {swiWaitForVBlank();} while(!view.present());
    }
    return view.prepare_combat();
}
