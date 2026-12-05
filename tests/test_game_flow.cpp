// Real game/controller/render code on a register model. No image/audio goldens.
#include <nds.h>
#include <filesystem.h>
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <type_traits>
#include <vector>
#include "heap_probe.hpp"
#include "music.hpp"
#include "title_tracks.hpp"
#include "font16x16.hpp"
#include "sound_effects.hpp"
#include "mima_render.hpp"
#include "video.hpp"
#include "canvas.hpp"
#include "main/startup_logo.hpp"

std::vector<int> test_effects;
void mdrv2_se_play(int id) { test_effects.push_back(id); }
void sfx_stop(int) {}
void sfx_stop() {}
static bool playing,paused;
static NativeTrackId active_track=NATIVE_ST0;
static unsigned music_origin;
static bool model_music_heap;
static void *music_heap;
static bool title_track_trace=false,music_enabled_mock=true;
static bool reject_music_play;
static unsigned title_pause_calls,title_resume_calls;
static unsigned music_fade_calls;
static std::vector<NativeTrackId> title_track_calls;
bool music_init() { return true; }
bool music_set_enabled(bool enabled) {music_enabled_mock=enabled;return true;}
bool music_prepare_track(NativeTrackId track) {
    if(model_music_heap && (!music_heap || track!=active_track)) {
        test_heap_release(music_heap);music_heap=nullptr;
        if(track==NATIVE_TENSI || track==NATIVE_SHUGEN) {
            if(track==NATIVE_SHUGEN) {
                // Model slow file/IPC work: the complete transition image,
                // including the masked HUD, must survive until the safe commit.
                assert((REG_WININ&0x1515)==0x0404);
                for(int i=0;i<256*192;++i) assert(BG_BMP_RAM(CANVAS_BMP_BLOCK)[i]&0x8000);
                swiWaitForVBlank();REG_VCOUNT=260;
            }
            std::ifstream file(track==NATIVE_TENSI ? "nitro:/audio/native/tensi.nsq" :
                "nitro:/audio/native/shugen.nsq",std::ios::binary|std::ios::ate);
            assert(file && file.tellg()>0);
            music_heap=test_heap_reserve(size_t(file.tellg()));
            if(!music_heap) {
                std::fprintf(stderr,"PCM allocation failed for %s: %zu resident bytes, %zu requested, %zu heap budget\n",
                    track==NATIVE_TENSI ? "TENSI" : "SHUGEN",test_heap_bytes,size_t(file.tellg()),test_heap_limit);
                playing=paused=false;return false;
            }
        }
        active_track=track;playing=paused=false;
    }
    return true;
}
bool music_play_track(NativeTrackId track) {
    if(title_track_trace) title_track_calls.push_back(track);
    if(reject_music_play) return false;
    if(!music_prepare_track(track)) return false;
    if(!playing || track!=active_track) music_origin=test_vblank_count;
    active_track=track;playing=true;paused=false;return true;
}
bool music_playback_tick(unsigned &tick) {
    if(!playing || paused) return false;
    tick=(test_vblank_count-music_origin)*100;return true;
}
void music_play_scene(int) { music_play_track(NATIVE_ST0); }
void music_pause() { ++title_pause_calls;paused=true; }
void music_resume() { ++title_resume_calls;paused=false; }
void music_stop() { playing=paused=false; }
void music_fade_out_nonblock() {++music_fade_calls;}
const char *music_error() { return ""; }

#define HRTP_GAME_FLOW_TEST
#include "../source/main.cpp"
extern PlayerState player;
extern bool invincible;
#include "test_player_transitions.cpp"

static void startup_filesystem_flow()
{
    const auto modes=test_video_mode_changes,attempts=test_nitrofs_attempts;
    const auto ticks=test_vblank_count,heap=test_heap_attempts,objects=test_obj_attempts;
    const auto main_vram=test_vram_a_mode,sub_vram=test_vram_c_mode;
    // Model the SDK/launcher display-off/forced-white state. Storage can wait
    // several display frames before the logo is ready; every one must be black.
    REG_DISPCNT=REG_DISPCNT_SUB=DISPLAY_SCREEN_OFF;
    REG_MASTER_BRIGHT=REG_MASTER_BRIGHT_SUB=(1<<14)|16;
    BG_PALETTE[0]=BG_PALETTE_SUB[0]=0x7fff;
    test_vblank_hook=[](){
        assert((REG_DISPCNT&DISPLAY_MODE_MASK)==DISPLAY_MODE_NORMAL);
        assert((REG_DISPCNT_SUB&DISPLAY_MODE_MASK)==DISPLAY_MODE_NORMAL);
        assert(!(REG_DISPCNT&(DISPLAY_SCREEN_OFF|0xff00)));
        assert(!(REG_DISPCNT_SUB&(DISPLAY_SCREEN_OFF|0xff00)));
        assert(REG_MASTER_BRIGHT==0x8010 && REG_MASTER_BRIGHT_SUB==0x8010);
        assert(!BG_PALETTE[0] && !BG_PALETTE_SUB[0]);
    };
    test_nitrofs_hook=[](){for(int frame=0;frame<3;++frame) swiWaitForVBlank();};
    assert(startup_filesystem_init());
    test_nitrofs_hook=nullptr;test_vblank_hook=nullptr;
    assert(test_nitrofs_attempts==attempts+1 && test_video_mode_changes==modes+2);
    assert(test_vblank_count==ticks+3); // the simulated I/O, not an added game delay
    assert(test_vram_a_mode==main_vram && test_vram_c_mode==sub_vram);

    // No mounted resource directory and no available heap: the complete screen
    // must still be visible, and only START may release the caller.
    assert(std::rename("nitro:","nitro-unmounted")==0);
    test_nitrofs_available=false;test_heap_fail_after=0;test_file_read_limit=0;
    static size_t first_tick;
    first_tick=test_vblank_count;
    test_vblank_hook=[](){
        const auto elapsed=test_vblank_count-first_tick;
        assert(elapsed<=4);
        assert(test_main_on_top && test_vram_a_mode==VRAM_A_MAIN_BG_0x06000000);
        assert(test_vram_c_mode==VRAM_C_SUB_BG);
        assert(test_bgs[2].type==BgType_Bmp16 && test_bgs[6].type==BgType_Bmp16);
        assert(test_bgs[2].size==BgSize_B16_256x256 && test_bgs[6].size==BgSize_B16_256x256);
        // Visible illustration and readable text through the final prompt;
        // check occupied regions/bounds, never a reference bitmap or hash.
        int artwork=0,text=0,prompt=0;
        bool bottom_ink=false;
        for(int y=0;y<192;++y) for(int x=0;x<256;++x) {
            if(BG_BMP_RAM(0)[y*256+x]!=0x8000) {
                ++artwork;bottom_ink|=y==191;
                assert(x>=8 && x<248 && y>=8);
            }
            if(BG_BMP_RAM_SUB(0)[y*256+x]!=0x8000) {
                ++text;prompt+=y>=152;
                assert(x>=8 && x<248 && y>=8 && y<184);
            }
        }
        assert(artwork && bottom_ink && text && prompt);
        if(elapsed>=2) assert(!REG_MASTER_BRIGHT && !REG_MASTER_BRIGHT_SUB);
        test_keys_down=elapsed==4 ? KEY_START : KEY_A|KEY_B|KEY_SELECT|KEY_X|KEY_Y;
    };
    assert(!startup_filesystem_init());
    test_vblank_hook=nullptr;test_keys_down=0;
    assert(test_vblank_count-first_tick==4 && test_nitrofs_attempts==attempts+2);
    assert(test_heap_attempts==heap && test_obj_attempts==objects && test_file_read_limit==0);
    test_file_read_limit=size_t(-1);test_heap_fail_after=-1;test_nitrofs_available=true;
    assert(std::rename("nitro-unmounted","nitro:")==0);
    std::puts("Startup display: normal black output before blocking filesystem work, no VRAM/heap/OBJ setup, and visible allocation-free filesystem failure passed");
}

static void startup_logo_flow()
{
    const auto wrapped=StartupLogoAnimation::display_point({639,398},{3,2},true,true);
    const auto backward=StartupLogoAnimation::display_point({3,2},{639,398},true,true);
    const auto exact=StartupLogoAnimation::display_point({639,398},{3,2},false,true);
    const auto halfway=StartupLogoAnimation::display_point({128,320},{120,328},true);
    assert(wrapped.x==2 && wrapped.y==0 && backward.x==2 && backward.y==0);
    assert(exact.x==6 && exact.y==4 && halfway.x==248 && halfway.y==648);
    const auto heap=test_heap_attempts,objects=test_obj_attempts;
    const auto random=irand_state();
    const auto sounds=test_effects.size();
    static size_t origin;
    static int commits,last_page;
    static bool full_brightness,left_edge,right_edge;
    static bool partial_brightness;
    static bool alpha_full,alpha_in,alpha_out,alpha_gone,text_seen;
    static u16 first_logo_inks;
    static u16 last_brightness;
    origin=test_vblank_count;commits=0;last_page=-1;full_brightness=left_edge=right_edge=false;
    partial_brightness=false;last_brightness=0;
    alpha_full=alpha_in=alpha_out=alpha_gone=text_seen=false;first_logo_inks=0;
    test_bg_update_hook=[](){
        assert(REG_MASTER_BRIGHT_SUB==REG_MASTER_BRIGHT);
        const auto *page=static_cast<const u16*>(bgGetGfxPtr(2));
        bool ink=false;
        for(int y=0;y<192;++y) for(int x=0;x<256;++x) if(page[y*256+x]) {
            assert(y>=39 && y<153);
            ink|=(page[y*256+x]&0x7fff)!=0;
            if(page[y*256+x]&0x7fff) {left_edge|=x==0;right_edge|=x==255;}
        }
        if(!ink) return; // setup/cleanup publish black, not an animation step
        assert(test_bgs[2].map==0 || test_bgs[2].map==8);
        assert(test_vram_d_mode==VRAM_D_MAIN_BG_0x06040000);
        assert(test_bgs[3].visible && test_bgs[3].type==BgType_Bmp8 && test_bgs[3].size==BgSize_B8_256x256);
        assert(test_bgs[3].map==16+(test_bgs[2].map/8)*4);
        assert(test_bgs[3].priority<test_bgs[2].priority);
        assert(REG_BLDCNT==(BLEND_ALPHA|BLEND_SRC_BG3|BLEND_DST_BG2) && !REG_BLDCNT_SUB);
        const int opacity=REG_BLDALPHA&31,background_weight=(REG_BLDALPHA>>8)&31;
        assert(opacity<=16 && background_weight==16-opacity);
        const auto *letters=static_cast<const u8*>(bgGetGfxPtr(3));
        bool logo_ink=false;
        u16 logo_inks=0;
        for(int y=0;y<256;++y) for(int x=0;x<256;++x) if(letters[y*256+x]) {
            assert(letters[y*256+x]<16 && y>=88 && y<104);
            logo_ink=true;logo_inks|=u16(1)<<letters[y*256+x];
        }
        if(logo_ink && opacity>0 && !alpha_full) {
            if(!first_logo_inks) first_logo_inks=logo_inks;
            // Native alpha must reveal the SAME ink through the fade-in,
            // not quietly combine the ramp with the old darkened cels.
            assert(logo_inks==first_logo_inks);
        }
        if(logo_ink && opacity>0 && opacity<16 && !REG_MASTER_BRIGHT) {
            if(alpha_full) alpha_out=true;else alpha_in=true;
        }
        text_seen|=logo_ink && opacity>0;
        alpha_full|=logo_ink && opacity==16;
        alpha_gone|=text_seen && opacity==0 && !REG_MASTER_BRIGHT;
        assert(test_bgs[2].map!=last_page);last_page=test_bgs[2].map;
        ++commits;assert(test_vblank_count-origin==size_t(commits));
        assert(REG_VCOUNT>=192 && REG_VCOUNT<263);
        assert(!BG_PALETTE_SUB[0]);
        bool original_credit=false,port_credit=false;
        for(int y=0;y<192;++y) for(int x=0;x<256;++x) if(BG_BMP_RAM_SUB(0)[y*256+x]) {
            assert(x>=8 && x<248 && y>=28 && y<164);
            original_credit|=y<96;port_credit|=y>=96;
        }
        assert(original_credit && port_credit);
        full_brightness|=REG_MASTER_BRIGHT==0;
        partial_brightness|=(REG_MASTER_BRIGHT&31)>0 && (REG_MASTER_BRIGHT&31)<16;
        last_brightness=REG_MASTER_BRIGHT;
    };
    startup_logo_play(1234);
    test_bg_update_hook=nullptr;
    assert(commits==462 && test_vblank_count-origin==462 && full_brightness && left_edge && right_edge);
    assert(partial_brightness && last_brightness==((2<<14)|16));
    assert(alpha_in && alpha_full && alpha_out && alpha_gone);
    assert(!REG_MASTER_BRIGHT && !REG_MASTER_BRIGHT_SUB);
    assert(!REG_BLDCNT && !REG_BLDALPHA && !test_bgs[3].visible);
    for(int page:{0,8}) for(int i=0;i<256*256;++i) assert(!BG_BMP_RAM(page)[i]);
    for(int i=0;i<256*256;++i) assert(!BG_BMP_RAM_SUB(0)[i]);
    for(int i=0;i<128*1024/2;++i) assert(!BG_BMP_RAM(16)[i]);
    for(unsigned button:{KEY_A,KEY_B,KEY_X,KEY_Y,KEY_START,KEY_SELECT,KEY_L,KEY_R,
                         KEY_UP,KEY_DOWN,KEY_LEFT,KEY_RIGHT,KEY_TOUCH}) {
        origin=test_vblank_count;commits=0;
        test_bg_update_hook=[](){
            const auto *page=static_cast<const u16*>(bgGetGfxPtr(2));
            for(int i=0;i<256*192;++i) if(page[i]&0x7fff) {++commits;break;}
        };
        static unsigned skip_button;skip_button=button;
        test_vblank_hook=[](){
            assert(REG_MASTER_BRIGHT_SUB==REG_MASTER_BRIGHT);
            test_keys_held=test_vblank_count-origin<5 ? skip_button : 0;
        };
        startup_logo_play(1234);test_vblank_hook=nullptr;test_bg_update_hook=nullptr;
        assert(test_vblank_count-origin==(button==KEY_TOUCH ? 1u : 5u) && commits==1);
        assert(button==KEY_TOUCH ? test_keys_held==KEY_TOUCH : !test_keys_held);
        test_keys_down=test_keys_held=0;
        assert(!REG_BLDCNT && !REG_BLDALPHA && !test_bgs[3].visible);
    }
    // A later tap also dismisses immediately, without waiting for release.
    for(unsigned tap_at:{123u,460u}) {
        static unsigned touch_frame;touch_frame=tap_at;
        origin=test_vblank_count;commits=0;
        test_bg_update_hook=[](){
            for(int i=0;i<256*192;++i) if(BG_BMP_RAM(test_bgs[2].map)[i]&0x7fff) {++commits;break;}
        };
        test_vblank_hook=[](){
            const auto elapsed=test_vblank_count-origin;
            test_keys_down=elapsed==touch_frame ? KEY_TOUCH : 0;
            test_keys_held=elapsed>=touch_frame && elapsed<touch_frame+3 ? KEY_TOUCH : 0;
        };
        startup_logo_play(1234);test_vblank_hook=nullptr;test_bg_update_hook=nullptr;
        assert(test_vblank_count-origin==tap_at && commits==int(tap_at));
        assert(test_keys_held==KEY_TOUCH && test_keys_down==KEY_TOUCH);
        assert(!REG_BLDCNT && !REG_BLDALPHA && !test_bgs[3].visible);
        test_keys_down=test_keys_held=0;
    }
    const auto after_random=irand_state();
    assert(test_heap_attempts==heap && test_obj_attempts==objects);
    assert(!std::memcmp(&random,&after_random,sizeof(random)));
    assert(test_effects.size()==sounds);
    std::puts("Startup: timed silent ZUN Soft sequence, full-width double-buffered animation/native fades, bottom credits, button skip/release and immediate held-touch dismissal, cleanup and no heap/OAM/game RNG changes passed");
}

static void startup_touch_title_handoff()
{
    const auto heap=test_heap_bytes,blocks=test_heap_count,objects=test_obj_count;
    const auto random=irand_state();
    static unsigned intro_frames,title_frames,moving;
    static int last_angle;
    intro_frames=title_frames=moving=0;last_angle=-1;
    test_vblank_hook=[](){++intro_frames;test_keys_down=test_keys_held=KEY_TOUCH;test_touch={120,65};};
    startup_logo_play(1234);
    assert(intro_frames==1 && test_keys_held==KEY_TOUCH);
    test_vblank_hook=[](){
        assert(++title_frames<80);
        test_touch={120,65}; // old contact lies directly on START
        test_keys_held=title_frames<40 || (title_frames>=42 && title_frames<45) ? KEY_TOUCH : 0;
        test_keys_down=title_frames==42 ? KEY_TOUCH : 0;
        if(title_frames>=17 && title_frames<=42) {
            // The title is visible and rotating even while the skip tap stays
            // held. Only the new tap at frame42 may start its outgoing fade.
            assert(!REG_MASTER_BRIGHT && !REG_MASTER_BRIGHT_SUB && test_bgs[3].visible);
            if(last_angle>=0 && test_bgs[3].angle!=last_angle) ++moving;
            last_angle=test_bgs[3].angle;
        }
    };
    TitleSettings settings;
    assert(title_menu_run(settings,false)==TitleAction::Start);
    test_vblank_hook=nullptr;test_keys_down=test_keys_held=0;test_touch={};
    assert(title_frames>42 && moving>=20);
    assert(test_heap_bytes==heap && test_heap_count==blocks && test_obj_count==objects);
    const auto after=irand_state();assert(!std::memcmp(&random,&after,sizeof(random)));
    std::puts("Startup touch: held tap dismisses the intro immediately; visible title keeps animating, ignores the old contact and accepts a fresh tap only after release passed");
}

struct TitlePress {
    u16 keys;int x,y,white_x,white_y,white_width;
    TitlePress(u16 key,int px=0,int py=0,int wx=-1,int wy=-1,int width=0)
        :keys(key),x(px),y(py),white_x(wx),white_y(wy),white_width(width) {}
};
static unsigned title_transport_checks;
static TitleAction title_script(std::initializer_list<TitlePress> keys,bool application=true,
                                TitleSettings *settings=nullptr,bool continuation=false)
{
    static std::vector<TitlePress> input;
    static size_t position;
    input.clear();position=0;
    for(auto press:keys) {
        input.push_back(press);
        if(press.keys&KEY_TOUCH) for(int frame=0;frame<6;++frame)
            input.emplace_back(0,0,0,press.white_x,press.white_y,press.white_width);
        input.emplace_back(0);
    }
    test_keys_down=test_keys_held=0;
    test_vblank_hook=[](){
        test_keys_down=test_keys_held=0;
        if(test_bgs[2].map!=0 || REG_MASTER_BRIGHT || REG_MASTER_BRIGHT_SUB) return;
        assert(position<input.size()+4); // fail a broken menu route, not an infinite input wait
        if(position<input.size()) {
            test_keys_down=test_keys_held=input[position].keys;
            test_touch={u16(input[position].x),u16(input[position].y)};
            if(!input[position].keys && input[position].white_x>=0) {
                const auto &step=input[position];int white=0;
                for(int y=step.white_y;y<step.white_y+16;++y)
                    for(int x=step.white_x;x<step.white_x+step.white_width;++x)
                        white+=BG_BMP_RAM_SUB(0)[y*256+x]==0xffff;
                assert(white>0); // tap feedback must actually reach the visible row
            }
        }
        // Main/options/music redraws must never erase original corner orbs
        // or the ZUN notice, or add the removed text outside the box.
        for(int top:{39,147}) for(int left:{35,211}) {
            int ink=0;for(int y=top;y<top+9;++y) for(int x=left;x<left+9;++x)
                ink+=(BG_BMP_RAM_SUB(0)[y*256+x]&0x7fff)!=0;
            assert(ink);
        }
        int notice=0;for(int y=168;y<181;++y) for(int x=80;x<176;++x)
            notice+=(BG_BMP_RAM_SUB(0)[y*256+x]&0x7fff)!=0;
        assert(notice);
        for(int y=0;y<27;++y) for(int x=0;x<256;++x) assert(BG_BMP_RAM_SUB(0)[y*256+x]==0x8000);
        for(int y=182;y<192;++y) for(int x=0;x<256;++x) assert(BG_BMP_RAM_SUB(0)[y*256+x]==0x8000);
        bool transports=true;
        for(int i=0;i<3;++i) {
            const auto box=TitleLayout::transport(i);
            for(int x=box.x;x<box.x+box.w;++x)
                transports&=BG_BMP_RAM_SUB(0)[box.y*256+x]==(0x8000|RGB15(19,4,4));
        }
        if(transports) {
            ++title_transport_checks;
            for(int i=0;i<3;++i) {
                const auto box=TitleLayout::transport(i);
                int left=256,right=-1,top=192,bottom=-1;
                for(int y=box.y+1;y<box.y+box.h-1;++y) for(int x=box.x+1;x<box.x+box.w-1;++x)
                    if(BG_BMP_RAM_SUB(0)[y*256+x]==0xffff) {
                        left=std::min(left,x);right=std::max(right,x);top=std::min(top,y);bottom=std::max(bottom,y);
                    }
                assert(right>=left && bottom>=top);
                if(i!=1) assert(right-left+1>5); // native full-width glyph, not the old tiny triangle
                else {
                    assert(std::abs(left+right-(box.x*2+box.w-1))<=1);
                    assert(std::abs(top+bottom-(box.y*2+box.h-1))<=1);
                }
            }
        }
        ++position;
    };
    const auto result=application ? run_title_screen() : title_menu_run(*settings,continuation);
    test_vblank_hook=nullptr;test_keys_down=test_keys_held=0;test_touch={};
    return result;
}

static void title_controller_flow()
{
    TitleSettings settings;
    TitleMenu menu(settings,false,NATIVE_TRACK_COUNT);
    assert(menu.update({-1})==TitleAction::None && menu.selection==3);
    assert(menu.update({0,0,false,true})==TitleAction::None && menu.selection==3);
    assert(menu.update({0,0,true})==TitleAction::Scores);
    menu.selection=0;menu.update({1});assert(menu.selection==2);
    menu.update({-1});assert(menu.selection==0);
    assert(menu.update({0,0,false,false,1})==TitleAction::None && menu.selection==0);
    menu.selection=1;assert(menu.update({0,0,true})==TitleAction::None);
    menu.selection=2;menu.update({0,0,true});assert(menu.page==TitlePage::Options);
    menu.update({0,-1});assert(settings.rank==RANK_EASY);
    menu.update({0,-1});assert(settings.rank==RANK_LUNATIC);
    menu.update({1,-1});assert(!settings.music);
    menu.update({1,-1});assert(settings.reserve_lives==2);
    menu.update({0,-1});assert(settings.reserve_lives==6);
    menu.update({1,0,true});assert(menu.page==TitlePage::Music);
    menu.update({0,-1});assert(menu.track==NATIVE_TRACK_COUNT-1);
    assert(menu.update({0,0,true})==TitleAction::PlayTrack);
    assert(menu.update({0,0,true})==TitleAction::PauseTrack);
    assert(menu.update({0,0,true})==TitleAction::ResumeTrack);
    assert(menu.update({0,0,false,true})==TitleAction::MusicExit && menu.selection==3);
    menu.update({0,0,false,true});assert(menu.page==TitlePage::Main && menu.selection==2);
    TitleMenu continued(settings,true,NATIVE_TRACK_COUNT);
    assert(continued.update({1,0,true})==TitleAction::Continue);
    menu.page=TitlePage::Options;menu.selection=0;
    menu.update({0,0,true});assert(settings.rank==RANK_EASY);
    assert(TitleLayout::hit(TitlePage::Main,250,190)==-1);
    for(TitlePage page:{TitlePage::Main,TitlePage::Options,TitlePage::Music})
        for(int i=0;i<TitleLayout::count(page);++i) {
            const auto box=TitleLayout::row(page,i);
            assert(TitleLayout::hit(page,box.x+box.w/2,box.y+8)==i);
        }
    for(int i=0;i<3;++i) {
        const auto box=TitleLayout::transport(i);
        assert(TitleLayout::hit(TitlePage::Music,box.x,box.y)==5+i);
    }
    for(const auto &song:title_tracks::songs) for(unsigned i=0;i<song.length;++i)
        assert(font16x16_find(song.jis[i]));
}

static void title_art_errors()
{
    TitleSettings settings;
    const char *path="nitro:/title.bin";
    std::ifstream input(path,std::ios::binary);
    std::vector<char> asset((std::istreambuf_iterator<char>(input)),{});input.close();
    constexpr size_t menu_palette=28+512+256*192;
    assert(asset.size()>menu_palette+32);
    auto write=[&](const std::vector<char> &data){
        std::ofstream output(path,std::ios::binary);output.write(data.data(),data.size());assert(output.good());
    };
    const auto heap=test_heap_bytes,blocks=test_heap_count,objects=test_obj_count;
    auto rejected=[&](){
        assert(title_menu_run(settings,false)==TitleAction::Error && title_error()[0]);
        assert(REG_MASTER_BRIGHT==((2<<14)|16) && REG_MASTER_BRIGHT_SUB==((2<<14)|16));
        assert(test_heap_bytes==heap && test_heap_count==blocks && test_obj_count==objects);
    };
    assert(std::rename(path,"nitro:/title-hidden.bin")==0);rejected();
    assert(std::rename("nitro:/title-hidden.bin",path)==0);
    for(size_t length:{size_t(0),size_t(27),size_t(40),size_t(1000),menu_palette-1,asset.size()-1}) {
        write(std::vector<char>(asset.begin(),asset.begin()+length));rejected();
    }
    for(size_t offset:{size_t(0),size_t(8),size_t(12),size_t(16),size_t(18),size_t(20),
                      size_t(22),size_t(24),size_t(29),menu_palette+1,size_t(28+33*2)}) {
        auto bad=asset;bad[offset]=char(0xff);write(bad);rejected();
    }
    auto trailing=asset;trailing.push_back(0);write(trailing);rejected();write(asset);
}

static void title_orb_flow()
{
    const char *path="nitro:/title.bin";
    std::ifstream input(path,std::ios::binary);
    std::vector<char> asset((std::istreambuf_iterator<char>(input)),{});input.close();
    static unsigned elapsed,first_angle;
    static size_t heap_attempts,obj_attempts,copy_bytes;
    elapsed=0;
    test_keys_down=test_keys_held=0;
    test_vblank_hook=[](){
        test_keys_down=test_keys_held=0;
        if(REG_MASTER_BRIGHT || REG_MASTER_BRIGHT_SUB) return;
        assert(test_bgs[2].type==BgType_Bmp8 && test_bgs[2].priority<test_bgs[3].priority);
        const auto &orb=test_bgs[3];
        assert(orb.visible && !orb.wrap && orb.size==BgSize_B8_512x512 && orb.map==4);
        assert(orb.sx==780 && orb.sy==780 && orb.x==256 && orb.y==256 && orb.cx==128 && orb.cy==96);
        assert(test_vram_d_mode==VRAM_D_MAIN_BG_0x06040000);
        if(elapsed==0) {
            first_angle=orb.angle;
            heap_attempts=test_heap_attempts;obj_attempts=test_obj_attempts;copy_bytes=test_dma_copy_bytes;
            const auto *lettering=reinterpret_cast<const u8 *>(BG_BMP_RAM(0));
            int ink=0;
            for(int i=0;i<256*192;++i) {
                assert(lettering[i]==0 || lettering[i]==1 || lettering[i]==32);
                ink+=lettering[i]==32;
            }
            assert(ink>0 && BG_PALETTE[0]==0 && BG_PALETTE[1]==0 && BG_PALETTE[32]==0x7fff);
            const auto *texture=reinterpret_cast<const u8 *>(BG_BMP_RAM(4));
            for(int i=0;i<512*512;++i) assert(texture[i]>=33 && texture[i]<=36);
            // The asset is no longer available. Rotation must remain fully
            // functional for a complete turn without any more file reads.
            FILE *out=std::fopen("nitro:/title.bin","wb");assert(out && !std::fclose(out));
        } else if(elapsed<=720) {
            // Only affine registers change: no texture rewrites, frame stream,
            // heap cache, DMA uploads, or changes to resident OBJ leases.
            assert(test_heap_attempts==heap_attempts && test_obj_attempts==obj_attempts);
            assert(test_dma_copy_bytes==copy_bytes);
            if(elapsed==360) assert(orb.angle!=int(first_angle));
            if(elapsed==720) assert(orb.angle==int(first_angle));
        }
        if(elapsed==721) test_keys_down=test_keys_held=KEY_B;
        if(elapsed==723) test_keys_down=test_keys_held=KEY_A;
        assert(++elapsed<730);
    };
    const auto random=irand_state();TitleSettings settings;
    assert(title_menu_run(settings,false)==TitleAction::Start);
    test_vblank_hook=nullptr;test_keys_down=test_keys_held=0;
    const auto after=irand_state();assert(!std::memcmp(&random,&after,sizeof(random)));
    assert(!test_bgs[3].visible);
    std::ofstream output(path,std::ios::binary);output.write(asset.data(),asset.size());assert(output.good());
}

static void title_start_flow()
{
    assert(title_requested && !game_resources_ready && !continue_available);
    const auto random=irand_state();
    TitleSettings settings;
    title_track_trace=true;title_track_calls.clear();
    // Unavailable Continue is skipped; audition remains independent of BGM OFF.
    assert(title_script({KEY_DOWN,KEY_A,KEY_RIGHT,KEY_DOWN,KEY_RIGHT,KEY_DOWN,KEY_RIGHT,
        KEY_DOWN,KEY_A,KEY_LEFT,KEY_A,KEY_A,KEY_A,KEY_B,KEY_B,KEY_DOWN,KEY_DOWN,KEY_A},false,&settings)==TitleAction::Start);
    assert(settings.rank==RANK_HARD && !settings.music && settings.reserve_lives==4);
    assert(std::find(title_track_calls.begin(),title_track_calls.end(),NATIVE_IRIS)!=title_track_calls.end());
    assert(!music_enabled_mock && !playing);
    const auto after_random=irand_state();assert(!std::memcmp(&random,&after_random,sizeof(random)));
    assert(music_set_enabled(true));
    title_track_trace=false;
    assert(title_script({KEY_A})==TitleAction::Start);
    assert(game_resources_ready && continue_available && current_scene==0 && current_stage==0);
    assert(test_oam_init_calls==1 && !REG_MASTER_BRIGHT && !REG_MASTER_BRIGHT_SUB);
}

static void title_touch_flow()
{
    TitleSettings settings;title_track_trace=true;title_track_calls.clear();
    const auto pauses=title_pause_calls,resumes=title_resume_calls;
    const auto transport_checks=title_transport_checks;
    assert(title_script({{KEY_TOUCH,120,95},{KEY_TOUCH,250,190},{KEY_TOUCH,120,115},
        {KEY_TOUCH,170,55},{KEY_TOUCH,170,75},{KEY_TOUCH,170,95},{KEY_TOUCH,90,115},
        {KEY_TOUCH,180,120},{KEY_TOUCH,100,92},{KEY_TOUCH,128,120},{KEY_TOUCH,128,120},
        {KEY_TOUCH,76,120},{KEY_TOUCH,128,120},{KEY_TOUCH,76,120},{KEY_TOUCH,128,120},
        {KEY_TOUCH,128,144},{KEY_TOUCH,90,135},{KEY_TOUCH,120,65}},false,&settings)==TitleAction::Start);
    assert(settings.rank==RANK_HARD && !settings.music && settings.reserve_lives==4);
    assert(title_pause_calls==pauses+1 && title_resume_calls==resumes+1);
    assert(title_transport_checks>transport_checks);
    assert(std::find(title_track_calls.begin(),title_track_calls.end(),NATIVE_ST7)!=title_track_calls.end());
    assert(std::find(title_track_calls.begin(),title_track_calls.end(),NATIVE_IRIS)!=title_track_calls.end());
    assert(!playing && !music_enabled_mock);title_track_trace=false;
    assert(music_set_enabled(true));
    // A held stylus generates one action, never a per-frame rank increment.
    static unsigned frame;frame=0;
    test_vblank_hook=[](){
        if(REG_MASTER_BRIGHT || REG_MASTER_BRIGHT_SUB) return;
        test_keys_down=0;test_keys_held=0;
        if(frame==0) {test_keys_down=test_keys_held=KEY_TOUCH;test_touch={120,115};}
        if(frame>=8 && frame<=12) {test_keys_held=KEY_TOUCH;test_touch={170,55};if(frame==8) test_keys_down=KEY_TOUCH;}
        if(frame==14) test_keys_down=KEY_B;
        if(frame==16) test_keys_down=KEY_UP;
        if(frame==18) test_keys_down=KEY_A;
        ++frame;assert(frame<24);
    };
    settings=TitleSettings{};
    assert(title_menu_run(settings,false)==TitleAction::Start && settings.rank==RANK_HARD);
    test_vblank_hook=nullptr;test_keys_down=test_keys_held=0;test_touch={};
}

static void title_tap_feedback()
{
    TitleSettings settings;
    assert(title_script({{KEY_TOUCH,120,105,74,98,96}, // OPTION
        {KEY_TOUCH,120,115,48,108,160}, // MUSIC TEST
        {KEY_TOUCH,128,144,96,136,64}, // music BACK below the buttons
        {KEY_TOUCH,128,135,96,128,64}, // centered option BACK
        {KEY_TOUCH,120,65,82,58,80}},false,&settings)==TitleAction::Start);
    assert(title_script({{KEY_TOUCH,120,85,58,78,128}},false,&settings,true)==TitleAction::Continue);
    assert(font16x16_find(0x222a) && font16x16_find(0x222b));
    assert(title_tracks::songs[11].id==NATIVE_KAMI2 && title_tracks::songs[11].suffix);
}

static const BossHealth *attempt_boss_health()
{
    if(stage_has_singyoku(current_scene,current_stage)) return &singyoku_state().health;
    if(stage_has_yuugenmagan(current_scene,current_stage)) return &yuugenmagan.state().health;
    if(stage_has_mima(current_scene,current_stage)) return &mima.state().health;
    if(stage_has_kikuri(current_scene,current_stage)) return &kikuri.state().health;
    if(stage_has_elis(current_scene,current_stage)) return &elis.state().health;
    if(stage_has_sariel(current_scene,current_stage)) return &sariel.state().health;
    if(stage_has_konngara(current_scene,current_stage)) return &konngara.state().health;
    return nullptr;
}

static void assert_fresh_attempt(unsigned timer)
{
    assert(!stage_score && score_extends.next_score()==SCORE_PER_EXTEND);
    assert(!point_value && !frame && stage_timer==timer);
    assert(!stage_cardcombo_cur && !stage_cardcombo_max && !stage_cards_removed_count);
    for(int i=0;i<stage_card_count();++i) assert(stage_card(i).flag==CARD_ALIVE);
    assert(!player_is_hit && !player_is_sliding() && !player_is_deflecting());
    assert(!player_is_invincible() && !player_bomb().active() && !player_bomb().pending());
    assert(player_get_state().x_position==PLAYER_LEFT_START && !orb_get_in_portal());
    assert(!Pellets.alive_count());
    for(bool alive:shots_get_state().alive) assert(!alive);
    for(const auto &item:Items.point) assert(item.flag==IF_FREE);
    for(const auto &item:Items.bomb) assert(item.flag==IF_FREE);
    if(const auto *health=attempt_boss_health()) assert(health->hp==health->total && health->hp>0);
}

static void dirty_attempt()
{
    stage_score=900000;point_value=9000;frame=123;stage_timer=100;
    stage_cardcombo_cur=7;stage_cardcombo_max=9;
    while(score_extends.next_score()<=stage_score) score_extends.update(stage_score,lives);
    player_update(KEY_LEFT|KEY_A,KEY_A);
    shots_add(100,100);Pellets.add_single(100,100,0,TO_SP(1));Items.add_point(100,100);
    orb_set_in_portal(true);
    if(const auto *health=attempt_boss_health()) const_cast<BossHealth *>(health)->hp=1;
    // Every regular layout has more than one card, so this cannot accidentally
    // turn the subsequent lethal-hit probe into the stage-clear-wins path.
    if(stage_card_count()>1) {stage_cards[0].flag=CARD_REMOVED;stage_cards_removed_count=1;}
}

static void title_continue_handoffs()
{
    start_new_game();
    const auto heap=test_heap_bytes,blocks=test_heap_count,objects=test_obj_count,used=test_obj_used;
    for(int scene=0;scene<SCENES;++scene) for(int stage=0;stage<scene_stage_count(scene);++stage) {
        stage_load(scene,stage);
        const unsigned timer=stage_timer;
        for(bool touch:{false,true}) {
            dirty_attempt();pellet_speed=17;pellet_speed_frame=1099;
            const auto high=hiscore;
            assert((touch ? title_script({{KEY_TOUCH,120,95}}) : title_script({KEY_DOWN,KEY_A}))==TitleAction::Continue);
            assert_fresh_attempt(timer);
            assert(lives==title_settings.reserve_lives && rem_bombs==2 && rank==title_settings.rank);
            assert(pellet_speed==-4 && pellet_speed_frame==1099 && hiscore==high);
        }
        assert(current_scene==scene && current_stage==stage && !jigoku_cleared);
        assert(!REG_MASTER_BRIGHT && !REG_MASTER_BRIGHT_SUB);
        // Empty panel cells must be transparent after bitmap -> tile reuse.
        for(int i=0;i<16;++i) assert(BG_TILE_RAM(0)[i]==0);
        gameplay_tick(0,0);
        assert(!REG_MASTER_BRIGHT && !REG_MASTER_BRIGHT_SUB);
        stage_load(0,0);
        assert(!g_canvas_target && test_heap_bytes==heap && test_heap_count==blocks);
        assert(test_obj_count==objects && test_obj_used==used && test_oam_init_calls==1);
    }
    lives=0;rem_bombs=0;point_value=999;
    assert(title_script({KEY_DOWN,KEY_DOWN,KEY_A,KEY_RIGHT,KEY_DOWN,KEY_RIGHT,
        KEY_DOWN,KEY_RIGHT,KEY_B,KEY_UP,KEY_A})==TitleAction::Continue);
    assert(rank==RANK_HARD && lives==4 && rem_bombs==2 && point_value==0);
    assert(!title_settings.music && !music_enabled_mock);
    title_settings=TitleSettings{};
    assert(title_script({KEY_A})==TitleAction::Start);
    assert(rank==RANK_NORMAL && lives==START_LIVES && rem_bombs==2 && music_enabled_mock);
    assert(!pellet_speed_frame && pellet_speed==-4);
    assert(title_script({KEY_A})==TitleAction::Start);
    assert(!g_canvas_target && test_heap_bytes==heap && test_heap_count==blocks);
    assert(prepare_game_video());start_new_game();
    // Reinitialize the atlas over dirty VRAM independently of the title owner.
    dmaFillHalfWords(0x1234,BG_TILE_RAM(0),32);tiles_init();
    for(int i=0;i<16;++i) assert(!BG_TILE_RAM(0)[i]);
    start_new_game();
    std::puts("Title: original alignment/artwork, skip-disabled navigation, touch options/play-pause, Japanese songs, every-stage Start/Continue and flat heap/OAM ownership passed");
}

#include "test_scores.cpp"
#include "test_score_polish.cpp"

static void gameover_choose(bool return_title,unsigned expected_clock)
{
    static bool fresh,confirmed;
    static unsigned ticks,clock;
    fresh=return_title;confirmed=false;ticks=0;clock=expected_clock;
    ScoreAutoInput::ticks=0;
    test_vblank_hook=[](){
        test_keys_down=test_keys_held=0;
        // The fatal animation and prompt cannot advance the gameplay clock.
        assert(pellet_speed_frame==clock);
        assert(++ticks<2500);
        if(confirmed || player_death_frame) return;
        if(ScoreAutoInput::tick(fresh)) confirmed=true;
    };
    gameplay_tick(0,0);
    test_vblank_hook=nullptr;test_keys_down=test_keys_held=0;
    assert(confirmed);
}

static void continue_state_flow()
{
    start_new_game();
    const auto heap=test_heap_bytes,blocks=test_heap_count,objects=test_obj_count,used=test_obj_used;
    // The first active tick after title Continue must use the retained phase:
    // 1800 - 3*200 - 2*50 = 1100, so it immediately raises -4 to -3.
    stage_load(2,1);pellet_speed_frame=1099;
    const auto before_title=irand_state();
    assert(title_script({KEY_DOWN,KEY_A})==TitleAction::Continue);
    const auto random=irand_state();
    assert(!std::memcmp(&before_title,&random,sizeof(random)));
    gameplay_tick(0,0); // serving freezes both clocks and the random stream
    const auto after=irand_state();
    assert(wait_for_shot && !frame && pellet_speed_frame==1099 && pellet_speed==-4);
    assert(!std::memcmp(&random,&after,sizeof(random)));
    gameplay_tick(KEY_B,KEY_B);
    assert(!wait_for_shot && frame==1 && pellet_speed_frame==1100 && pellet_speed==-3);

    // Exercise the real lethal-hit -> prompt -> reload path at every reachable
    // checkpoint, including both routes and every boss renderer/asset owner.
    for(int scene=0;scene<SCENES;++scene) for(int stage=0;stage<scene_stage_count(scene);++stage) {
        stage_load(scene,stage);
        const unsigned timer=stage_timer;
        dirty_attempt();
        stage_score=123456;lives=0;rem_bombs=4;pellet_speed=7;pellet_speed_frame=619;
        const auto high=hiscore;
        wait_for_shot=false;player_is_hit=true;
        const unsigned clock=stage_has_singyoku(scene,stage) ? 619 : 620;
        gameover_choose(false,clock);
        assert(current_scene==scene && current_stage==stage && continue_available);
        assert(continue_scene==scene && continue_stage==stage && !jigoku_cleared);
        assert_fresh_attempt(timer);
        assert(lives==title_settings.reserve_lives && rem_bombs==1);
        assert(pellet_speed==-2 && pellet_speed_frame==clock && hiscore>=high);
        if(REG_MASTER_BRIGHT || REG_MASTER_BRIGHT_SUB) std::fprintf(stderr,"Retry %d/%d brightness %x/%x\n",scene,stage,REG_MASTER_BRIGHT,REG_MASTER_BRIGHT_SUB);
        assert(!REG_MASTER_BRIGHT && !REG_MASTER_BRIGHT_SUB);
        stage_load(0,0);
        assert(test_heap_bytes==heap && test_heap_count==blocks && test_obj_count==objects && test_obj_used==used);
    }
    // Below the continue ceiling, subtract five raw units and clamp at -15.
    for(int speed:{-2,-4,-14,-15}) {
        stage_load(0,1);lives=0;rem_bombs=4;pellet_speed=speed;pellet_speed_frame=619;
        const auto before=irand_state();irand(); // only the fatal animation's pose draw
        const auto expected=irand_state();irand_restore(before);
        player_is_hit=true;gameover_choose(false,619); // serving: no active tick
        const auto after=irand_state();assert(!std::memcmp(&expected,&after,sizeof(after)));
        assert(pellet_speed==std::max(-15,speed-5) && pellet_speed_frame==619);
    }
    stage_load(0,1);lives=0;rem_bombs=4;pellet_speed=-4;pellet_speed_frame=1149;
    player_is_hit=true;gameover_choose(false,1149);
    assert(pellet_speed==-9 && pellet_speed_frame==1149);
    gameplay_tick(KEY_B,KEY_B); // restored 3 reserves + 1 bomb => cycle 1150
    assert(pellet_speed==-8 && pellet_speed_frame==1150);
    // A reset score must re-earn the FIRST extend, not retain the old cursor.
    stage_score=SCORE_PER_EXTEND-1;
    assert(!score_extend_update());++stage_score;
    const int reserves=lives;
    assert(score_extend_update() && lives==reserves+1 && !score_extend_update());
    stage_load(0,2,false,true);
    assert(stage_score==SCORE_PER_EXTEND && score_extends.next_score()==2*SCORE_PER_EXTEND);
    assert(pellet_speed_frame==1150); // ordinary progression and dev jumps retain the clock
    assert(stage_navigate(KEY_SELECT,KEY_RIGHT) && pellet_speed_frame==1150);
    assert(!stage_score && score_extends.next_score()==SCORE_PER_EXTEND);

    // NO returns to title without silently starting a new run. Only an explicit
    // title START clears history/checkpoint and resets the run clock.
    stage_load(4,2);dirty_attempt();lives=0;stage_score=123456;pellet_speed_frame=619;
    const auto high=hiscore;
    player_is_hit=true;gameover_choose(true,619);
    assert(title_requested && current_scene==4 && current_stage==2 && !stage_score);
    assert(continue_scene==4 && continue_stage==2 && continue_available && pellet_speed_frame==619);
    assert(!run_history.good_ending());
    assert(title_script({KEY_A})==TitleAction::Start);
    assert(current_scene==0 && current_stage==0 && continue_scene==0 && continue_stage==0);
    assert(lives==title_settings.reserve_lives && rem_bombs==2 && pellet_speed==-4 && !pellet_speed_frame);
    assert(hiscore>=high && !stage_score && score_extends.next_score()==SCORE_PER_EXTEND);
    assert(test_heap_bytes==heap && test_heap_count==blocks && test_obj_count==objects && test_obj_used==used);
    std::puts("Continue: both routes/all checkpoints, fatal registration/Yes-No/title flow, resource/score/extend resets, retained HI and pellet cadence, frozen serve/death/menu and flat ownership passed");
}

static void input_and_miss_flow()
{
    start_new_game();
    static int modal,modal_frame;
    for(modal=0;modal<2;++modal) {
        modal_frame=0;
        test_vblank_hook=[](){
            ++modal_frame;test_keys_down=test_keys_held=0;
            if(modal<2 && (modal_frame==2 || (modal==1 && modal_frame==23))) {
                test_keys_down=test_keys_held=KEY_TOUCH;
                test_touch={u16(modal==0 ? 100 : modal_frame==2 ? 164 : 180),80};
            }
            assert(modal_frame<=24);
        };
        assert(pause_menu_run()==(modal==1));
        test_vblank_hook=nullptr;test_keys_down=test_keys_held=0;test_touch={};
    }
    const auto before=orb_get_state();const auto timer=stage_timer;
    gameplay_tick(0,0);
    assert(wait_for_shot && !frame && stage_timer==timer);
    assert(orb_get_state().x_position==before.x_position && orb_get_state().y_position==before.y_position);
    gameplay_tick(KEY_B,KEY_B);assert(!wait_for_shot && frame==1);
    const auto frozen_frame=frame,frozen_timer=stage_timer;
    const auto frozen_player=player_get_state();
    test_vblank_hook=[](){test_keys_down=KEY_B;};
    assert(!pause_menu_run());test_vblank_hook=nullptr;test_keys_down=0;
    assert(frame==frozen_frame && stage_timer==frozen_timer);
    assert(player_get_state().x_position==frozen_player.x_position);
    lives=3;stage_timer=100;player_is_hit=true;invincible=false;
    gameplay_tick(0,0);
    assert(lives==2 && !player_is_hit && player_is_invincible() && stage_timer>=300);
    stage_score=399999;score_extends.reset();lives=3;
    assert(!score_extend_update());++stage_score;
    assert(score_extend_update() && lives==4 && !score_extend_update());
    stage_load(0,1,false,true);assert(stage_score==400000 && lives==4);
    assert(stage_navigate(KEY_SELECT,KEY_RIGHT) && current_stage==2);
    check_player_transitions();
    check_bomb_buttons();
}

static void visible_title_mask()
{
    if(test_bgs[g_bg_id_canvas].sy!=32) return;
    const int x=test_bgs[g_bg_id_canvas].x;
    bool window=false,mask=false;
    for(int y=0;y<24;++y) for(int col=0;col<32;++col) {
        const u16 pixel=*canvas_at(x+col,CANVAS_H+y);
        window|=pixel==0;mask|=pixel!=0;
    }
    assert(window && mask);
}

static void intro_continuity()
{
    start_new_game();
    static int holds,commits;
    holds=commits=0;
    test_bg_update_hook=[](){
        if(test_bgs[g_bg_id_canvas].sy!=32) return;
        // A completed mask must already contain a window onto scenery. This
        // catches an intervening all-black frame without freezing glyph art.
        visible_title_mask();++commits;
    };
    // Observe between clear/put operations too, not only the completed frame:
    // preparing the NEXT glyph must never blank the CURRENT visible window.
    test_dma_fill_hook=visible_title_mask;
    test_vblank_hook=[](){
        if(test_bgs[g_bg_id_canvas].sy==32) {
            visible_title_mask();
            assert(test_bgs[g_bg_id_background].visible);
            assert(++holds<=48);
        } else if(holds==48) {
            // The black boss banner must hide scenery before retiring the
            // last kanji mask, not flash a complete old background in between.
            assert(!test_bgs[g_bg_id_background].visible);
        }
    };
    stage_entrance_animate(15,true,true);
    test_vblank_hook=nullptr;test_bg_update_hook=nullptr;test_dma_fill_hook=nullptr;
    assert(holds==48 && commits>=6);
    assert(REG_WININ==0x1919 && !g_canvas_target);
    start_new_game();
}

static void sariel_hud_handoff()
{
    start_new_game();
    const auto heap=test_heap_bytes,blocks=test_heap_count;
    static int seen,hud_commits;
    static u16 strip[256*UPPER_HUD_H];
    seen=hud_commits=0;
    test_oam_update_hook=[](){
        if(seen<761 || (REG_WININ&0x0404)==0x0404) return;
        assert(sariel_view.work().background_bytes>0 && test_bgs[3].visible);
        assert(REG_WININ==0x1919 && REG_VCOUNT>=192 && REG_VCOUNT<263);
        ++hud_commits;
    };
    test_vblank_hook=[](){
        if(current_scene!=5 || current_stage!=4 || !playing || active_track!=NATIVE_TENSI) return;
        assert(++seen<800 && !sariel.state().frame && !frame);
        if(seen==761) {
            std::copy(BG_BMP_RAM(CANVAS_BMP_BLOCK),BG_BMP_RAM(CANVAS_BMP_BLOCK)+256*UPPER_HUD_H,strip);
            REG_VCOUNT=260;
        } else if(seen>=762) {
            assert((REG_WININ&0x0404)==0x0404 && !test_bgs[3].visible && !hud_commits);
            // Targeted regression exception: keep the CURRENT intro strip
            // intact until combat can publish; no saved frame/golden image.
            assert(std::equal(std::begin(strip),std::end(strip),BG_BMP_RAM(CANVAS_BMP_BLOCK)));
            if(seen==762) REG_VCOUNT=205;
        }
    };
    stage_load(5,4);test_vblank_hook=nullptr;test_oam_update_hook=nullptr;
    assert(seen==763 && hud_commits==1 && REG_WININ==0x1919);
    assert(!sariel.state().checkpoint && sariel.state().health.hp>0);
    stage_load(0,0);
    assert(!g_canvas_target && test_heap_bytes==heap && test_heap_count==blocks);
}

static void boss_scene_lifetimes()
{
    start_new_game();const auto heap=test_heap_bytes,blocks=test_heap_count,objects=test_obj_count;
    for(int scene:{0,1,2,3,4,5,6}) {
        stage_load(scene,4);invincible=true;orb_set_position(10000,10000);
        for(int tick=0;tick<3;++tick) gameplay_tick(0,0);
        const auto f=frame,timer=stage_timer;
        test_vblank_hook=[](){test_keys_down=KEY_B;};
        assert(!pause_menu_run());test_vblank_hook=nullptr;test_keys_down=0;
        assert(frame==f && stage_timer==timer);
        stage_load(0,0);
        assert(!g_canvas_target && test_heap_bytes==heap && test_heap_count==blocks && test_obj_count==objects);
    }
}

static void sariel_form_change_lifetimes()
{
    start_new_game();
    const auto heap=test_heap_bytes,blocks=test_heap_count,objects=test_obj_count;
    // Include actual packaged PCM sizes, unlike the ordinary no-allocation
    // music fake. Both forms must work under a DS-sized shared heap budget.
    model_music_heap=true;test_heap_limit=heap+1800000;
    size_t second_form_heap=0,second_form_blocks=0;
    for(int arena=0;arena<4;++arena) {
        stage_load(5,4);
        const auto first_form_heap=test_heap_bytes;
        auto &s=const_cast<SarielOpeningState&>(sariel.state());
        s.arena=arena;s.phase=arena*2+1;s.checkpoint=false;s.health.hp=0;
        gameplay_tick(0,0); // real lethal checkpoint -> movie/music -> form2
        assert(s.phase==100 && !s.checkpoint && active_track==NATIVE_SHUGEN && playing);
        assert(test_heap_bytes+300000<first_form_heap);
        if(arena) assert(test_heap_bytes==second_form_heap && test_heap_count==second_form_blocks);
        second_form_heap=test_heap_bytes;second_form_blocks=test_heap_count;
        assert(test_bgs[3].type==BgType_Bmp8 && REG_WININ==0x1919);
        for(int tick=0;tick<3;++tick) gameplay_tick(0,0);
        if(arena==3) {
            s.health.hp=0;gameplay_tick(0,0);
            assert(s.phase==101 && jigoku_cleared);
        }
        // The next iteration retries Sariel DIRECTLY, still holding SHUGEN.
        // Its preloaded TENSI must replace that PCM before new artwork loads.
    }
    stage_load(0,0);
    assert(!g_canvas_target && !music_heap);
    assert(test_heap_bytes==heap && test_heap_count==blocks && test_obj_count==objects);
    // Allocation and short-read failures must release a candidate cache and
    // allow a later load or normal stage cleanup without dangling ownership.
    for(bool allocation:{true,false}) {
        stage_load(5,4);
        auto &s=const_cast<SarielOpeningState&>(sariel.state());
        s.phase=99;s.checkpoint=true;s.health.hp=0;
        assert(sariel_view.form_change(s));sariel.start_form2();
        const auto before=test_heap_bytes,count=test_heap_count;
        if(allocation) test_heap_fail_after=0;else test_file_read_limit=0;
        assert(!sariel_view.enable_form2());
        test_heap_fail_after=-1;test_file_read_limit=size_t(-1);
        assert(sariel_view.asset_diagnostics().failure==
            (allocation ? SarielAssetFailure::Allocation : SarielAssetFailure::Read));
        assert(test_heap_bytes==before && test_heap_count==count);
        assert(sariel_view.enable_form2());render_frame();
        stage_load(0,0);
        assert(!g_canvas_target && !music_heap);
        assert(test_heap_bytes==heap && test_heap_count==blocks && test_obj_count==objects);
    }
    // A failed music allocation happens AFTER retiring the old art. Cleanup
    // must not try to restore its freed scratch or free its buffers twice.
    stage_load(5,4);
    auto &s=const_cast<SarielOpeningState&>(sariel.state());
    s.phase=99;s.checkpoint=true;s.health.hp=0;
    test_heap_fail_after=0;assert(!sariel_view.form_change(s));test_heap_fail_after=-1;
    assert(!std::strcmp(sariel_view.error(),"Cannot start second-form music"));
    stage_load(0,0);
    assert(!g_canvas_target && !music_heap);
    assert(test_heap_bytes==heap && test_heap_count==blocks && test_obj_count==objects);
    test_heap_limit=size_t(-1);model_music_heap=false;
    std::puts("Sariel memory: four-arena lethal handoffs/retries with resident PCM under 1.8MB direct heap plus fixed workspace, hidden staging through slow audio, compact form2/defeat and allocation/read/music failure cleanup passed");
}

template<class Boss> static void complete_controller()
{
    player_initialize();invincible=true;orb_set_position(10000,10000);shots_initialize();
    Boss boss;boss.reset_full();bool done=false;
    for(int tick=0;tick<30000 && !done;++tick) {
        Pellets.init();boss.update(tick>500 && tick%100==0);
        const auto &state=boss.state();
        assert(state.health.hp>=0 && state.health.hp<=state.health.total);
        if constexpr(std::is_same_v<Boss,SarielOpening>) {
            if(state.checkpoint && state.phase==99) {assert(!state.health.hp);boss.start_form2();continue;}
        }
        if(state.checkpoint) {assert(!state.health.hp);done=true;}
    }
    assert(done);
    const auto phase=boss.state().phase,frame=boss.state().frame,score=stage_score;
    boss.update(true);
    assert(!boss.state().health.hp && boss.state().phase==phase && boss.state().frame==frame && stage_score==score);
}

static void missile_behavior()
{
    player_initialize();invincible=true;MissilePool missiles;
    for(int i=0;i<MISSILE_COUNT;++i) assert(missiles.add(100,100,0,0));
    assert(!missiles.add(100,100,0,0) && missiles.alive_count()==MISSILE_COUNT);
    missiles.reset();assert(!missiles.alive_count());
    assert(missiles.add(100,100,0.25,-0.5));
    for(unsigned tick=0;tick<4;++tick) {
        assert(!missiles.update(tick));
        assert(missiles.at(0).x==1600+int(tick+1)*4 && missiles.at(0).y==1600-int(tick+1)*8);
    }
    for(int dx:{-8,-7,23,24}) {
        missiles.reset();invincible=false;
        assert(missiles.add(player_get_state().x_position+dx,player_top,0,0));
        assert(missiles.update(0)==(dx>-8 && dx<24));
    }
    invincible=true;
}

static void asset_workspace_and_backgrounds()
{
    start_new_game();
    const auto heap=test_heap_bytes,blocks=test_heap_count,attempts=test_heap_attempts,objects=test_obj_count;
    int owner,other;
    test_heap_fail_after=0;
    assert(!scene_workspace_acquire(nullptr));
    u16 *memory=scene_workspace_acquire(&owner);
    assert(memory && !(reinterpret_cast<uintptr_t>(memory)&31));
    memory[0]=0x1234;memory[2*256*256-1]=0xabcd;
    assert(!scene_workspace_acquire(&other));
    scene_workspace_release(&other);
    assert(scene_workspace_acquire(&owner)==memory && memory[0]==0x1234 && memory[2*256*256-1]==0xabcd);
    assert(canvas_buffer_begin(memory+256*256));
    KikuriView blocked;assert(!blocked.begin());blocked.end();
    assert(g_canvas_target==memory+256*256 && !scene_workspace_acquire(&other));
    canvas_buffer_end();scene_workspace_release(&owner);
    assert(scene_workspace_acquire(&other)==memory);
    scene_workspace_release(&owner); // a stale owner cannot return the new lease
    assert(!scene_workspace_acquire(&owner));
    scene_workspace_release(&other);

    // Every plain scenery upload works even when ALL direct heap allocations
    // fail; padding and HUD palette reservations remain intact.
    for(int scene=0;scene<9;++scene) {
        for(int i=208;i<256;++i) BG_PALETTE[i]=0x4321;
        assert(scene<7 ? load_background(scene) : scene==7 ? load_boss_background() : load_mima_background());
        assert(test_bgs[g_bg_id_background].visible && !background_error()[0]);
        const auto *pixels=reinterpret_cast<const u8 *>(bgGetGfxPtr(g_bg_id_background));
        for(int y=0;y<256;++y) for(int x=0;x<512;++x)
            assert(x<320 && y<192 ? pixels[y*512+x]<208 : pixels[y*512+x]==0);
        for(int i=208;i<256;++i) assert(BG_PALETTE[i]==0x4321);
    }
    const char *path="nitro:/st0.bin";
    std::ifstream input(path,std::ios::binary);
    std::vector<char> asset((std::istreambuf_iterator<char>(input)),{});input.close();
    auto write=[&](const std::vector<char> &data) {
        std::ofstream out(path,std::ios::binary);out.write(data.data(),data.size());assert(out.good());
    };
    u16 palette[256];std::memcpy(palette,BG_PALETTE,sizeof(palette));
    auto rejected=[&](const char *scenario) {
        const bool loaded=load_background(0);
        if(loaded || !background_error()[0] || !std::strstr(background_error(),path))
            std::fprintf(stderr,"Background fault %s: loaded=%d, error=%s, read limit=%zu\n",scenario,loaded,background_error(),test_file_read_limit);
        assert(!loaded && background_error()[0] && std::strstr(background_error(),path));
        assert(!test_bgs[g_bg_id_background].visible);
        assert(!std::memcmp(palette,BG_PALETTE,sizeof(palette)));
    };
    assert(std::rename(path,"nitro:/st0.saved")==0);rejected("missing");
    assert(std::rename("nitro:/st0.saved",path)==0);
    auto damaged=asset;damaged.pop_back();write(damaged);rejected("truncated");
    damaged=asset;damaged.push_back(0);write(damaged);rejected("oversized");
    damaged=asset;damaged.back()=char(255);write(damaged);rejected("last index"); // fails AFTER almost the entire upload
    write(asset);test_file_read_limit=0;rejected("short read");
    assert(test_file_read_limit==size_t(-1));
    assert(load_background(0));
    assert(test_heap_attempts==attempts && test_heap_bytes==heap && test_heap_count==blocks && test_obj_count==objects);
    test_heap_fail_after=-1;start_new_game();
    std::puts("Assets: exclusive fixed render workspace under heap failure, foreign/stale-owner cleanup, all scenery without allocations, hidden invalid/missing/truncated/short-read scenery and reload recovery passed");
}

static void controller_progression()
{
    for(int difficulty=0;difficulty<4;++difficulty) {
        rank=rank_t(difficulty);initialize_irand(600+difficulty);
        complete_controller<MimaPhase1>();complete_controller<KikuriPhase1>();
        complete_controller<YuugenMaganPhase1>();complete_controller<ElisPhase1>();
        complete_controller<SarielOpening>();
    }
    rank=RANK_NORMAL;start_new_game();
}

static void rejected_assets_release_ownership()
{
    const auto heap=test_heap_bytes,blocks=test_heap_count,objects=test_obj_count;
    MimaView view;
    test_heap_fail_after=0;assert(!view.begin());test_heap_fail_after=-1;
    assert(test_heap_bytes==heap && test_heap_count==blocks && test_obj_count==objects);
    const char *path="nitro:/mima_art.bin";
    std::ifstream input(path,std::ios::binary);
    std::vector<char> asset((std::istreambuf_iterator<char>(input)),{});input.close();assert(!asset.empty());
    auto write=[&](){std::ofstream output(path,std::ios::binary);output.write(asset.data(),asset.size());assert(output.good());};
    const char magic=asset[0];asset[0]='?';write();assert(!view.begin());
    asset[0]=magic;write();assert(view.begin());view.end();view.end();
    assert(test_heap_bytes==heap && test_heap_count==blocks && test_obj_count==objects);
}

static void boss_allocation_recovery()
{
    start_new_game();
    const auto heap=test_heap_bytes,blocks=test_heap_count,objects=test_obj_count;
    int probe;
    auto clean=[&]() {
        assert(!g_canvas_target && test_heap_bytes==heap && test_heap_count==blocks && test_obj_count==objects);
        assert(scene_workspace_acquire(&probe));scene_workspace_release(&probe);
    };
    auto exercise=[&](auto &view) {
        bool success=false;
        // Fail each successive real artwork allocation, then succeed. This
        // covers partial candidates without assuming a renderer's source layout
        // or exact number of allocations. Cleanup/retry must always be possible.
        for(int fail=0;fail<8 && !success;++fail) {
            test_heap_fail_after=fail;success=view.begin();test_heap_fail_after=-1;
            view.end();view.end();clean();
        }
        assert(success);
        test_file_read_limit=0;assert(!view.begin());
        view.end();view.end();clean();assert(test_file_read_limit==size_t(-1));
        assert(view.begin());view.end();clean();start_new_game();
    };
    MimaCombatView m;exercise(m);
    YuugenMaganCombatView y;exercise(y);
    KikuriView k;exercise(k);
    ElisView e;exercise(e);
    KonngaraCombatView c;exercise(c);
    SarielView s;exercise(s);
    // The two transient OBJ leases fail AFTER artwork/workspace acquisition.
    test_obj_fail_after=0;assert(!c.begin());c.end();test_obj_fail_after=-1;clean();
    test_obj_fail_after=0;assert(!s.begin());s.end();test_obj_fail_after=-1;clean();
    bool intro=false;
    for(int fail=0;fail<4 && !intro;++fail) {
        test_heap_fail_after=fail;intro=konngara_intro_play();test_heap_fail_after=-1;clean();
    }
    assert(intro);start_new_game();
    std::puts("Boss assets: every artwork allocation failure, short reads, late OBJ failures, repeated cleanup and successful retry return all heap/workspace/OBJ ownership passed");
}

#include "test_konngara_intro.cpp"
#include "test_konngara_outro.cpp"
#include "test_boss_fades.cpp"
#include "test_boss_ofuda.cpp"
#include "test_radar.cpp"
#include "test_endings.cpp"

int main()
{
    startup_filesystem_flow();
    score_store_init(nullptr);
    startup_logo_flow();
    startup_touch_title_handoff();
    title_controller_flow();title_art_errors();title_orb_flow();title_touch_flow();title_tap_feedback();title_start_flow();
    initialize_irand(1234);rank=RANK_NORMAL;
    asset_workspace_and_backgrounds();
    input_and_miss_flow();intro_continuity();sariel_hud_handoff();
    boss_scene_lifetimes();sariel_form_change_lifetimes();missile_behavior();controller_progression();rejected_assets_release_ownership();
    boss_allocation_recovery();
    konngara_intro_light_and_errors();
    konngara_outro_light_and_errors();
    singyoku_fades();mima_fades();
    boss_ofuda_regions();
    radar_behavior();radar_boss_adapters();bomb_item_color();
    title_continue_handoffs();
    score_model_and_storage();score_screens();score_ui_polish();score_persistent_handoff();score_difficulty_hi();
    continue_state_flow();
    verdict_math_rules();ending_script_rules();ending_lifecycles();ending_dev_previews();ending_asset_failures();verdict_previews_and_failures();
    assert(test_vram.before==0xDEADBEEF && test_vram.after==0xDEADBEEF);
    assert(test_sub_vram.before==0xC0FFEE11 && test_sub_vram.after==0xC0FFEE11);
    std::puts("Game flow: input/serve/miss/extend, full boss controllers, all boss resource handoffs, rejected assets, kanji continuity and Sariel HUD-strip regressions passed");
}
