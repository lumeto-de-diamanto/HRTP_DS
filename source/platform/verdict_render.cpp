#include "verdict_render.hpp"
#include "asset_file.hpp"
#include "canvas.hpp"
#include "font16x16.hpp"
#include "fonts/font8x16.h"
#include "fonts/VerdictText.h"
#include "music.hpp"
#include "sound_effects.hpp"
#include "video.hpp"
#include <nds.h>
#include <cstdio>
#include <cstring>
#include <initializer_list>

namespace {
constexpr unsigned art_bytes=24+32+256*384/2;
constexpr unsigned confirm=KEY_A|KEY_B|KEY_START|KEY_TOUCH;
char error[192];
unsigned word(const u8 *p) {return p[0]|(p[1]<<8);}
unsigned dword(const u8 *p) {return word(p)|(word(p+2)<<16);}
bool fail(const char *why) {std::snprintf(error,sizeof(error),"%s",why);return false;}
class VerdictView {
    u8 *data_=nullptr;
    bool skip_=false,armed_=false;
    bool frame() {
        do {swiWaitForVBlank();} while(REG_VCOUNT<192 || REG_VCOUNT>=200);
        scanKeys();
        if(!(keysHeld()&confirm)) armed_=true;
        if(armed_ && (keysDown()&confirm)) {armed_=false;return true;}
        return false;
    }
    void hold(unsigned frames) {
        while(frames-- && !skip_) if(frame()) skip_=true;
    }
    void pixel(int x,int y,u16 color) {
        if(unsigned(x)>=256 || unsigned(y)>=384) return;
        (y<192 ? BG_BMP_RAM(0) : BG_BMP_RAM_SUB(0))[(y%192)*256+x]=0x8000|color;
    }
    void wide(int x,int y,verdict_text::Text text,u16 color=0x7fff,bool type=false,bool heavy=false) {
        for(unsigned i=0;i<text.length;++i) {
            const auto *rows=font16x16_find(text.jis[i]);
            if(rows) for(int row=0;row<16;++row) {
                const u16 bits=rows[row]|(heavy ? u16(rows[row]<<1) : 0);
                for(int col=0;col<16;++col) if(bits&(0x8000>>col)) pixel(x+i*16+col,y+row,color);
            }
            if(type) hold(3);
        }
    }
    void ascii(int x,int y,const char *text,bool type=false) {
        for(unsigned i=0;text[i];++i) {
            const unsigned c=unsigned(char(text[i]));
            if(c>=32 && c<127) for(int row=0;row<16;++row) for(int col=0;col<8;++col)
                if(font8x16[c-32][row]&(0x80>>col)) pixel(x+i*8+col,y+row,0x7fff);
            if(type) hold(3);
        }
    }
    void centered(int y,verdict_text::Text text,u16 color=0x7fff,bool heavy=false) {
        wide((256-text.length*16)/2,y,text,color,false,heavy);
    }
    void centered_ascii(int y,const char *text,bool type=false) {
        // Center visible ink, not the original string's asymmetric padding or
        // font-specific side bearings. Retain its original typing cadence.
        int first=256,last=-1;
        for(unsigned i=0;text[i];++i) {
            const unsigned c=unsigned(char(text[i]));
            if(c<32 || c>=127) continue;
            for(int row=0;row<16;++row) for(int col=0;col<8;++col) if(font8x16[c-32][row]&(0x80>>col)) {
                const int x=int(i)*8+col;
                if(x<first) first=x;
                if(x>last) last=x;
            }
        }
        ascii(last>=first ? (256-(last-first+1))/2-first : 0,y,text,type);
    }
    void number(int y,uint64_t value) {
        char text[24];std::snprintf(text,sizeof(text),"%llu",(unsigned long long)value);
        ascii(248-int(std::strlen(text))*8,y,text);
    }
    void value(int y,verdict_text::Text label,uint64_t value,const char *range=nullptr) {
        wide(8,y,label);
        if(range) ascii(8+label.length*16,y,range);
        number(y,value);hold(30);
    }
public:
    bool keep_visible_=false;
    ~VerdictView() {
        if(data_) {
            if(!keep_visible_) {REG_MASTER_BRIGHT=0x8010;REG_MASTER_BRIGHT_SUB=0x8010;}
            REG_BLDCNT=0;REG_BLDCNT_SUB=0;video_set_fade(0);
        }
        scene_workspace_release(this);
    }
    bool begin() {
        data_=reinterpret_cast<u8*>(scene_workspace_acquire(this));
        if(!data_) return fail("Verdict render workspace already leased");
        REG_MASTER_BRIGHT=0x8010;REG_MASTER_BRIGHT_SUB=0x8010;
        AssetFile input;
        const bool okay=input.open("nitro:/verdict.bin",art_bytes,art_bytes) && input.read(data_,art_bytes) && input.finish();
        if(!okay || !verdict_art_asset_valid(data_,art_bytes)) {
            std::snprintf(error,sizeof(error),"nitro:/verdict.bin\n%s",okay ? "Invalid verdict artwork" : input.error());return false;
        }
        // Idempotent: ST1 continues uninterrupted after good-ending credits.
        if(!music_play_track(NATIVE_ST1)) {std::snprintf(error,sizeof(error),"Verdict music: %s",music_error());return false;}
        sfx_stop();lcdMainOnTop();videoSetMode(MODE_5_2D);videoSetModeSub(MODE_5_2D);
        vramSetBankA(VRAM_A_MAIN_BG_0x06000000);vramSetBankB(VRAM_B_MAIN_BG_0x06020000);vramSetBankC(VRAM_C_SUB_BG);
        for(int slot=0;slot<128;++slot) oamSetHidden(&oamMain,slot,true);
        oamUpdate(&oamMain);oamDisable(&oamMain);
        for(int layer=0;layer<8;++layer) bgHide(layer);
        REG_DISPCNT&=~(DISPLAY_WIN0_ON|DISPLAY_WIN1_ON);
        REG_BLDCNT=0;REG_BLDCNT_SUB=0;video_set_fade(0);
        const int main=bgInit(3,BgType_Bmp16,BgSize_B16_256x256,0,0);
        const int sub=bgInitSub(3,BgType_Bmp16,BgSize_B16_256x256,0,0);
        for(int bg:{main,sub}) {bgSetScroll(bg,0,0);bgSetScale(bg,256,256);bgWrapOff(bg);}
        u16 colors[16];for(unsigned i=0;i<16;++i) colors[i]=0x8000|word(data_+24+i*2);
        for(unsigned y=0;y<384;++y) {
            auto *out=(y<192 ? BG_BMP_RAM(0) : BG_BMP_RAM_SUB(0))+(y%192)*256;
            for(unsigned x=0;x<256;x+=2) {
                const unsigned packed=data_[56+y*128+x/2];out[x]=colors[packed&15];out[x+1]=colors[packed>>4];
            }
        }
        bgUpdate();
        for(int i=1;i<=20;++i) {
            const u16 tone=0x8000|((20-i)*16/20);
            REG_MASTER_BRIGHT=tone;REG_MASTER_BRIGHT_SUB=tone;hold(8);
        }
        return true;
    }
    void present(const VerdictRun &run,unsigned family,bool keep_visible) {
        using namespace verdict_text;
        wide(56,16,Game,0x7fff,true);ascii(136,16," ver1.10",true);hold(30);
        const char *ranks[]={"EASY","NORMAL","HARD","LUNATIC"};
        wide(8,64,Rank);ascii(248-int(std::strlen(ranks[run.difficulty]))*8,64,ranks[run.difficulty]);hold(30);
        value(96,Highest,run.highest);value(128,Score,run.score);
        wide(8,208,Continues);hold(30);
        value(224,Shrine,run.continues[0]," [1-5]");
        const bool makai=run.route==EndingRoute::Makai;
        value(240,makai ? Makai1 : Jigoku1,run.continues[1]," [6-10]");
        value(256,makai ? Makai2 : Jigoku2,run.continues[2]," [11-15]");
        value(272,makai ? Makai3 : Jigoku3,run.continues[3]," [16-20]");
        value(288,makai ? MakaiTotal : JigokuTotal,run.total_continues());
        centered_ascii(320,"    Thank you for Playing !! ",true);
        centered(336,Title,RGB15(31,0,0),true);hold(50);
        centered(352,titles[family][verdict_grade(run).tier],RGB15(31,0,0),true);hold(100);
        // A skip completes the reveal, never acknowledges it. Require release
        // and a second fresh press; no original 2000-frame auto-dismissal.
        armed_=false;
        while(!frame()) {}
        if(keep_visible) {keep_visible_=true;return;}
        music_fade_out_nonblock();
        for(int i=1;i<=20;++i) {
            frame();const u16 tone=0x8000|((i*16+10)/20);
            REG_MASTER_BRIGHT=tone;REG_MASTER_BRIGHT_SUB=tone;
        }
    }
};
}

bool verdict_art_asset_valid(const void *data,size_t size)
{
    if(!data || size!=art_bytes) return false;
    const auto *p=static_cast<const u8*>(data);
    const unsigned w=word(p+12),h=word(p+14),x=word(p+16),y=word(p+18);
    if(std::memcmp(p,"HRVART1\0",8) || word(p+8)!=256 || word(p+10)!=384 || dword(p+20)!=size ||
       !w || w>256 || !h || h>384 || x!=(256-w)/2 || y!=(384-h)/2) return false;
    for(unsigned i=0;i<16;++i) if(word(p+24+i*2)&~0x1ce7u) return false; // quarter-bright RGB555
    return true;
}
bool verdict_run(const VerdictRun &run,unsigned family,bool keep_visible)
{
    error[0]=0;
    if(unsigned(run.difficulty)>=4 || run.players<3 || run.players>7 || family>=3 ||
       (run.route!=EndingRoute::Makai && run.route!=EndingRoute::Jigoku)) return fail("Invalid verdict selection");
    VerdictView view;
    if(!view.begin()) {music_stop();return false;}
    view.present(run,family,keep_visible);music_stop();return true;
}
const char *verdict_error() {return error;}
