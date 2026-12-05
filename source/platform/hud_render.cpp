#include <nds.h>

#include "hud_render.hpp"
#include "sound_effects.hpp"
#include "subscreen.hpp"
#include "canvas.hpp"
#include "camera.hpp"
#include "video.hpp"

#include "main/stage/stageobj.hpp"
#include "main/stage/item.hpp"
#include "main/stage/timer.hpp"
#include "rank.h"
#include "main/player/player.hpp"
#include "main/player/orb.hpp"
#include "main/bullet/pellet.hpp"
#include "main/bullet/missile.hpp"
#include "main/bullet/shootout_laser.hpp"
#include <algorithm>
#include <cstdlib>
#include <cstring>

#include "fonts/font8x16.h"
#include "font16x16.hpp"
#include "sprites/RadarIcons.h"
#include "main/boss/boss.hpp"

// Mockup layout: compact statistics down the left, small upper-right radar,
// native fullwidth stage/rank below. The source-art pattern stays unchanged.

static const char *rank_name()
{
    static const char *names[] = { "EASY", "NORMAL", "HARD", "LUNATIC" };
    int r = (int)rank;
    return (r >= 0 && r < 4) ? names[r] : "?";
}

namespace {
bool initialized;
bool radar_valid;
struct HudValues { int score, hi, combo, maximum, stage, rank; } previous;

void number_if_changed(int x, int y, int value, int old, int digits, bool force)
{
    if (!force && value == old) return;
    subscreen_fill_rect(x, y, digits * 8, 16, SUB_COL_BG);
    subscreen_number(x, y, value, digits, SUB_COL_FG);
}
}

void hud_invalidate() { initialized = false;radar_valid=false; }

void hud_render(int /*lives*/, int stage)
{
    const bool force = !initialized;
    const HudValues now{stage_score, hiscore, stage_cardcombo_cur, stage_cardcombo_max, stage, int(rank)};
    if (force) {
        subscreen_clear(SUB_COL_BG);
        // Static frame and labels are drawn once, not every game frame.
        subscreen_fill_rect(HUD_RADAR_LEFT-1,HUD_RADAR_TOP-1,HUD_RADAR_W+2,1,SUB_COL_ACCENT);
        subscreen_fill_rect(HUD_RADAR_LEFT-1,HUD_RADAR_TOP+HUD_RADAR_H,HUD_RADAR_W+2,1,SUB_COL_ACCENT);
        subscreen_fill_rect(HUD_RADAR_LEFT-1,HUD_RADAR_TOP,1,HUD_RADAR_H,SUB_COL_ACCENT);
        subscreen_fill_rect(HUD_RADAR_LEFT+HUD_RADAR_W,HUD_RADAR_TOP,1,HUD_RADAR_H,SUB_COL_ACCENT);
        subscreen_text(8,16,"SCORE",SUB_COL_DIM);
        subscreen_text(8,56,"HI SCORE",SUB_COL_DIM);
        subscreen_text(8,96,"COMBO",SUB_COL_DIM);
        subscreen_text(8,136,"MAX COMBO",SUB_COL_DIM);
        subscreen_fullwidth_text(104,112,"STAGE",SUB_COL_DIM);
        subscreen_fullwidth_text(104,144,"RANK",SUB_COL_DIM);
    }
    number_if_changed(24,32,now.score,previous.score,7,force);
    number_if_changed(24,72,now.hi,previous.hi,7,force);
    number_if_changed(56,112,now.combo,previous.combo,3,force);
    number_if_changed(56,152,now.maximum,previous.maximum,3,force);
    if (force || now.stage != previous.stage) {
        subscreen_fill_rect(200,128,32,16,SUB_COL_BG);
        subscreen_fullwidth_number(200,128,now.stage,2,SUB_COL_FG);
    }
    if (force || now.rank != previous.rank) {
        subscreen_fill_rect(136,160,112,16,SUB_COL_BG);
        subscreen_fullwidth_text(136,160,rank_name(),SUB_COL_FG);
    }
    previous = now;
    initialized = true;
}

namespace {
// Two bounded BSS buffers, no per-frame allocation or framebuffer-sized stack.
// Compose once, then compare tiles: dense patterns never rescan all objects for
// each dirty tile. Only changed tiles reach the halfword-safe VRAM writer.
u8 radar_pixels[HUD_RADAR_H][HUD_RADAR_W],previous_pixels[HUD_RADAR_H][HUD_RADAR_W];

int radar_x(int x) { return (view_clamp(x,PLAYFIELD_LEFT,PLAYFIELD_RIGHT-1)-PLAYFIELD_LEFT)*(HUD_RADAR_W-1)/(PLAYFIELD_W-1); }
int radar_y(int y) { return (view_clamp(y,PLAYFIELD_TOP,PLAYFIELD_BOTTOM-1)-PLAYFIELD_TOP)*(HUD_RADAR_H-1)/(PLAYFIELD_H-1); }

void radar_pixel(int x,int y,u8 color)
{
    if(unsigned(x)<HUD_RADAR_W && unsigned(y)<HUD_RADAR_H) radar_pixels[y][x]=color;
}

void icon_at(int left,int top,RadarIcon shape,u8 color)
{
    const int w=RadarIcons_width[shape],h=RadarIcons_height[shape];
    for(int row=0;row<h;++row) for(int col=0;col<w;++col)
        if(RadarIcons_pixels[RadarIcons_offsets[shape]+row*w+col]) radar_pixel(left+col,top+row,color);
}

void marker(int x,int y,RadarIcon shape,u8 color)
{
    icon_at(radar_x(x)-RadarIcons_width[shape]/2,radar_y(y)-RadarIcons_height[shape]/2,shape,color);
}

void projectile(int left,int top,int w,int h,u8 color,bool missile=false)
{
    // Unlike key-object icons, projectiles outside the world are not pinned to
    // its border. A nearby offscreen camera position never hides world ink.
    if(left+w<=PLAYFIELD_LEFT || left>=PLAYFIELD_RIGHT || top+h<=PLAYFIELD_TOP || top>=PLAYFIELD_BOTTOM) return;
    const int x=radar_x(left+w/2),y=radar_y(top+h/2);
    radar_pixel(x,y,color);radar_pixel(x+1,y,color);
    if(missile) {radar_pixel(x-1,y,color);radar_pixel(x,y-1,color);radar_pixel(x,y+1,color);}
    else {radar_pixel(x,y+1,color);radar_pixel(x+1,y+1,color);}
}

int outcode(int x,int y)
{
    return (x<PLAYFIELD_LEFT ? 1 : x>=PLAYFIELD_RIGHT ? 2 : 0)|
        (y<PLAYFIELD_TOP ? 4 : y>=PLAYFIELD_BOTTOM ? 8 : 0);
}

void radar_line(const HudRadarLine &line)
{
    int x1=line.x1,y1=line.y1,x2=line.x2,y2=line.y2;
    // Clip the segment, not each endpoint independently (which invents ink
    // along the border for lines wholly outside the radar).
    for(;;) {
        const int a=outcode(x1,y1),b=outcode(x2,y2),c=a ? a : b;
        if(a&b) return;
        if(!c) break;
        int x,y;
        if(c&12) {y=c&4 ? PLAYFIELD_TOP : PLAYFIELD_BOTTOM-1;x=x1+int((int64_t(x2)-x1)*(int64_t(y)-y1)/(int64_t(y2)-y1));}
        else {x=c&1 ? PLAYFIELD_LEFT : PLAYFIELD_RIGHT-1;y=y1+int((int64_t(y2)-y1)*(int64_t(x)-x1)/(int64_t(x2)-x1));}
        if(a) {x1=x;y1=y;} else {x2=x;y2=y;}
    }
    x1=radar_x(x1);y1=radar_y(y1);x2=radar_x(x2);y2=radar_y(y2);
    const int dx=std::abs(x2-x1),dy=-std::abs(y2-y1),sx=x1<x2 ? 1 : -1,sy=y1<y2 ? 1 : -1;
    int error=dx+dy;
    for(;;) {
        radar_pixel(x1,y1,SUB_COL_RADAR_LASER);
        if(x1==x2 && y1==y2) break;
        const int twice=2*error;
        if(twice>=dy) {error+=dy;x1+=sx;}
        if(twice<=dx) {error+=dx;y1+=sy;}
    }
}

void laser_pixels(int left,int y,uint16_t dots,void *)
{
    if(y<PLAYFIELD_TOP || y>=PLAYFIELD_BOTTOM) return;
    for(int bit=0;bit<16;++bit) if(dots&(0x8000u>>bit)) {
        const int x=(left&~7)+bit;
        if(x>=PLAYFIELD_LEFT && x<PLAYFIELD_RIGHT) radar_pixel(radar_x(x),radar_y(y),SUB_COL_RADAR_LASER);
    }
}

void radar_projectiles(const HudRadarProjectiles &p)
{
    const CPellets &pellets=Pellets;
    for(int i=0;i<PELLET_COUNT;++i) {
        const auto &pel=pellets.at(i);
        if(pel.cloud_frame) {
            if((pel.cloud_frame>=2 && pel.cloud_frame<=4) || pel.cloud_frame>=6)
                projectile(pel.cur_left.to_pixel()&~7,pel.cur_top.to_pixel(),16,16,SUB_COL_RADAR_PELLET);
        } else if(!pel.cloud_released && pel.moving && !pel.decay_frame)
            projectile(pel.cur_left.to_pixel(),pel.cur_top.to_pixel(),PELLET_W,PELLET_H,SUB_COL_RADAR_PELLET);
    }
    if(p.missiles) for(int i=0;i<MISSILE_COUNT;++i) {
        const auto &m=p.missiles->at(i);
        if(m.visible) projectile(m.draw_x,m.draw_y,MISSILE_W,MISSILE_H,SUB_COL_RADAR_MISSILE,true);
    }
    if(p.lasers) for(unsigned i=0;i<p.laser_count && i<SHOOTOUT_LASER_COUNT;++i)
        shootout_laser_visit(p.lasers[i],laser_pixels,nullptr);
    if(p.lines) for(unsigned i=0;i<p.line_count && i<HUD_RADAR_MAX_LINES;++i) radar_line(p.lines[i]);
}
}

HudRadarBoss hud_radar_boss(const BossEntity &entity,bool visible)
{
    return {entity.left+(entity.hit_left+entity.hit_right)/2,
            entity.top+(entity.hit_top+entity.hit_bottom)/2,visible};
}

void hud_radar_render(const HudRadarBoss &boss,const HudRadarProjectiles &projectiles)
{
    hud_radar_render(&boss,1,projectiles);
}

void hud_radar_render(const HudRadarBoss *bosses,unsigned count,const HudRadarProjectiles &projectiles)
{
    std::memset(radar_pixels,SUB_COL_RADAR_BG,sizeof(radar_pixels));
    for(int i=0;i<stage_card_total && i<STAGE_MAX_CELLS;++i) {
        const auto &c=stage_cards[i];
        if(c.flag!=CARD_REMOVED && !(c.flag==CARD_FLIPPING && c.hp==0)) {
            // All panels stay grey; only the final hit hides their marker.
            // Gameplay still owns the30-frame flip and deferred HP decrement.
            marker(c.left+16,c.top+16,RadarIcon_Card,SUB_COL_RADAR_CARD);
        }
    }
    for(int i=0;i<stage_obstacle_total && i<STAGE_MAX_CELLS;++i) {
        const auto &o=stage_obstacles[i];
        if(o.type==OT_PORTAL) marker(o.left+16,o.top+16,RadarIcon_Portal,SUB_COL_RADAR_PORTAL);
        else if(o.type>=OT_TURRET_FIRST && o.type<=OT_TURRET_LAST)
            marker(o.left+16,o.top+16,RadarIcon_Turret,SUB_COL_RADAR_TURRET);
        else if(o.type>=OT_BAR_TOP && o.type<=OT_BAR_RIGHT) {
            const bool horizontal=o.type==OT_BAR_TOP || o.type==OT_BAR_BOTTOM;
            // Keep barriers on their side of the mapped8x8 stage cell.
            const int x=radar_x(o.left+16)-4+(o.type==OT_BAR_RIGHT ? 6 : 0);
            const int y=radar_y(o.top+16)-4+(o.type==OT_BAR_BOTTOM ? 6 : 0);
            const RadarIcon shape=horizontal ? RadarIcon_BarH : RadarIcon_BarV;
            icon_at(x,y,shape,horizontal ? SUB_COL_RADAR_BAR_H : SUB_COL_RADAR_BAR_V);
        } else if(o.type!=OT_NONE) marker(o.left+16,o.top+16,RadarIcon_Obstacle,SUB_COL_RADAR_OBSTACLE);
    }
    for(int i=0;i<ITEM_BOMB_COUNT;++i) if(CItems::is_visible(Items.bomb[i]))
        marker(Items.bomb[i].left+16,Items.bomb[i].top+16,RadarIcon_Item,SUB_COL_RADAR_ITEM);
    for(int i=0;i<ITEM_POINT_COUNT;++i) if(CItems::is_visible(Items.point[i]))
        marker(Items.point[i].left+16,Items.point[i].top+16,RadarIcon_Item,SUB_COL_RADAR_ITEM);
    radar_projectiles(projectiles);
    if(bosses) for(unsigned i=0;i<count && i<HUD_RADAR_MAX_BOSSES;++i)
        if(bosses[i].visible) marker(bosses[i].x,bosses[i].y,RadarIcon_Boss,SUB_COL_RADAR_BOSS);
    const auto &player=player_get_state();const auto &orb=orb_get_state();
    marker(player.x_position+PLAYER_W/2,player.y_position+PLAYER_H/2,RadarIcon_Player,SUB_COL_RADAR_PLAYER);
    if(!orb_get_in_portal()) marker(orb.x_position+ORB_W/2,orb.y_position+ORB_H/2,RadarIcon_Orb,SUB_COL_RADAR_ORB);
    for(int top=0;top<HUD_RADAR_H;top+=8) for(int left=0;left<HUD_RADAR_W;left+=8) {
        const int height=std::min(8,HUD_RADAR_H-top);
        bool changed=!radar_valid;
        for(int y=0;y<height && !changed;++y)
            changed=std::memcmp(&radar_pixels[top+y][left],&previous_pixels[top+y][left],8)!=0;
        if(!changed) continue;
        u8 tile[64];
        for(int y=0;y<height;++y) {
            std::memcpy(tile+y*8,&radar_pixels[top+y][left],8);
            std::memcpy(&previous_pixels[top+y][left],tile+y*8,8);
        }
        subscreen_put_indexed(HUD_RADAR_LEFT+left,HUD_RADAR_TOP+top,8,height,tile,0);
    }
    radar_valid=true;
}

// ReC98's banners (harryup_animate, stage_num_animate): blocking two-phase
// giant letters over the playfield, with fixed pauses between phases. The
// original's "HARRY UP" typo is fixed per the quirk policy (docs/
// ds-port-plan.md section 5).

// PC-98 glyphs carry 2-3 columns of left padding, so text centered by
// advance width sits visibly right of center. Center on the ink instead.
static int ink_span(const char *s, int scale, int &left_pad)
{
    int min_x = 8, max_x = -1, i = 0;
    for (; *s; s++, i++) {
        const unsigned char *glyph = font8x16[(unsigned char)*s - 0x20];
        for (int y = 0; y < 16; y++) {
            unsigned char bits = glyph[y];
            for (int x = 0; x < 8; x++) {
                if (bits & (0x80 >> x)) {
                    int gx = i * 8 + x;
                    if (gx < min_x)
                        min_x = gx;
                    if (gx > max_x)
                        max_x = gx;
                }
            }
        }
    }
    left_pad = min_x * scale;
    return (max_x - min_x + 1) * scale;
}

static void banner_line(const char *s)
{
    int left_pad;
    int w = ink_span(s, 6, left_pad);
    canvas_text_scaled((CANVAS_W - w) / 2 - left_pad, 48, s, 6, RGB15(31, 0, 0));
}

void banner_two_phase(const char *line1, const char *line2, int pause_frames)
{
    CanvasForegroundScope foreground;
    canvas_playfield_clip(false);
    canvas_clear_rect(0, UPPER_HUD_H, VIEW_W, VIEW_PLAY_H);
    banner_line(line1);
    for (int i = 0; i < pause_frames; i++) {
        if (i==0 && g_canvas_target) {
            canvas_buffer_prepare();
            do { swiWaitForVBlank(); } while(!canvas_buffer_present());
        } else swiWaitForVBlank();
    }

    canvas_clear_rect(0, UPPER_HUD_H, VIEW_W, VIEW_PLAY_H);
    banner_line(line2);
    for (int i = 0; i < pause_frames; i++) {
        if (i==0 && g_canvas_target) {
            canvas_buffer_prepare();
            do { swiWaitForVBlank(); } while(!canvas_buffer_present());
        } else swiWaitForVBlank();
    }

    canvas_clear_rect(0, UPPER_HUD_H, VIEW_W, VIEW_PLAY_H);
}

void harryup_animate()
{
    mdrv2_se_play(SFX_HURRY_UP);
    banner_two_phase("HURRY", "UP", 27);
}

static void prepare_title_mask(int page, u16 jis)
{
    // BG2's invisible rows 192..255 are already allocated VRAM. Two compact
    // 32x24 masks fit side by side there. Hardware magnification turns each
    // source pixel into an 8x8 screen block, with a centered 16x16 glyph.
    // Prepare only the INACTIVE mask; never black out the displayed glyph.
    const u16 *glyph = font16x16_find(jis);
    for (int y = 0; y < 24; ++y) {
        u16 *out = canvas_at(page * 32, CANVAS_H + y);
        for (int x = 0; x < 32; ++x) {
            const bool ink = glyph && x >= 8 && x < 24 && y >= 4 && y < 20 &&
                (glyph[y - 4] & (0x8000 >> (x - 8)));
            out[x] = ink ? 0 : 0x8000;
        }
    }
}

static void touhou_reiiden_animate()
{
    // Original: each 16x16 CG-ROM glyph is expanded to 256x256 in PC-98
    // TRAM. The DS backend is 50%, so scale 8 reproduces its 128x128 size.
    // Reverse-video spaces mask the screen while the glyph's ink acts as a
    // cut-out to the stage beneath; on BG2, opaque black + transparent glyph
    // pixels reproduces that composition directly.
    // Repainting a full visible black field before punching the next window
    // could expose the reported blank fields even with valid glyphs. Flip a small
    // affine source window instead: each complete mask follows the last one
    // directly at the VBlank ending its 8-frame hold. No DMA/cache or RAM buffer.
    prepare_title_mask(0, JIS_TOUHOU_REIIDEN[0]);
    bgSetScale(g_bg_id_canvas, 32, 32); // inverse scale: 256/8
    for (int i = 0; i < 6; i++) {
        bgSetScroll(g_bg_id_canvas, (i % 2) * 32, CANVAS_H);
        if(i==0) video_stage_reveal();
        else bgUpdate();
        mdrv2_se_play(SFX_TITLE_GLYPH);
        if (i + 1 < 6)
            prepare_title_mask((i + 1) % 2, JIS_TOUHOU_REIIDEN[i + 1]);
        for (int frame = 0; frame < 8; frame++)
            swiWaitForVBlank();
    }
}

void stage_num_animate(int stage_num, bool show_title, bool black_banner)
{
    CanvasForegroundScope foreground;
    canvas_playfield_clip(false);
    if (show_title) {
        // Scene entrances in ReC98 contain only the background/stage field.
        // Suppress stale OAM from the previous scene while the BG2 windows
        // reveal the layers underneath; later stage banners intentionally
        // retain the player, matching the original's alternate path.
        // Hide gameplay only, not the fixed HUD icons/HP OAM at slots48+.
        for (int slot = 0; slot < 48; ++slot) oamSetHidden(&oamMain, slot, true);
        oamUpdate(&oamMain);
        touhou_reiiden_animate();
    }
    if(black_banner) {
        // The last glyph is still masking BG3, and its final wait ended in
        // VBlank. Hide scenery BEFORE clearing/resetting that mask so no full
        // bitmap frame can flash between the kanji and the black STAGE field.
        bgHide(g_bg_id_background);
        BG_PALETTE[0]=0;
    }
    if(show_title) {
        // Clear normal effects while they are still offscreen, then restore
        // the usual 1:1 canvas before STAGE text. Camera/HUD layers never move.
        canvas_clear();
        bgSetScale(g_bg_id_canvas, 256, 256);
        bgSetScroll(g_bg_id_canvas, 0, 0);
        bgUpdate();
    }
    char digits[3];
    digits[0] = '0' + ((stage_num / 10) % 10);
    digits[1] = '0' + (stage_num % 10);
    digits[2] = '\0';
    banner_two_phase("STAGE", digits, 35);
}
