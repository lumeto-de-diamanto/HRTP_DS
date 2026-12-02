#include "ending_render.hpp"
#include "asset_file.hpp"
#include "canvas.hpp"
#include "video.hpp"
#include "music.hpp"
#include "sound_effects.hpp"
#include "font16x16.hpp"
#include "main/ending_subtitles.hpp"
#include "fonts/font8x16.h"
#include <nds.h>
#include <cstdio>
#include <cstring>

namespace {
constexpr unsigned width=256,height=160,top=16,picture_bytes=width*height/2;
constexpr unsigned asset_bytes=24+32+4*picture_bytes;
constexpr unsigned confirm=KEY_A|KEY_B|KEY_START|KEY_TOUCH;
char error[192];
unsigned word(const u8 *p) {return p[0]|(p[1]<<8);}
unsigned dword(const u8 *p) {return word(p)|(word(p+2)<<16);}
bool fail(const char *why) {std::snprintf(error,sizeof(error),"%s",why);return false;}
u16 brightness(int tone) {
    const int amount=tone<100 ? 100-tone : tone-100;
    return amount ? ((tone<100 ? 2 : 1)<<14)|((amount*16+50)/100) : 0;
}

class EndingView {
    u8 *data_=nullptr;
    int loaded_=-1,drawn_=-1,quarter_=-1,page_=0,pending_page_=0;
    int tone_=0,shake_=0;
    EndingSubtitle subtitle_=EndingSubtitle::None,pending_subtitle_=EndingSubtitle::None;
    bool pending_=false;
    void picture_effect() {
        // BLDY targets only opaque BG2 picture pixels. Transparent margins
        // expose the black backdrop, which is not a brightness target. No
        // horizontal windows are needed to cover the full 256-pixel width.
        const unsigned amount=(unsigned(tone_<100 ? 100-tone_ : tone_-100)*16+50)/100;
        REG_MASTER_BRIGHT=0;
        REG_BLDCNT=tone_==100 ? 0 : (tone_<100 ? BLEND_FADE_BLACK : BLEND_FADE_WHITE)|BLEND_SRC_BG2;
        video_set_fade(amount);
    }
    void tick() {
        do {swiWaitForVBlank();} while(REG_VCOUNT<192 || REG_VCOUNT>=200);
        if(pending_) {page_=pending_page_;bgSetMapBase(2,page_);pending_=false;}
        if(subtitle_!=pending_subtitle_) {
            // Commit with the picture flip, without extending the original
            // holds. This band is separate from credits and the title prompt.
            subtitle_=pending_subtitle_;
            dmaFillHalfWords(0x8000,BG_BMP_RAM_SUB(0)+8*256,48*256*2);
            for(unsigned line=0;line<3;++line) {
                const auto &text=ending_subtitles::lines[unsigned(subtitle_)][line];
                const int left=(256-int(text.length)*16)/2;
                for(unsigned i=0;i<text.length;++i) {
                    const auto *rows=font16x16_find(text.jis[i]);
                    for(int row=0;row<16;++row) for(int col=0;col<16;++col)
                        if(rows && (rows[row]&(0x8000>>col)))
                            BG_BMP_RAM_SUB(0)[(8+line*16+row)*256+left+i*16+col]=0xffff;
                }
            }
        }
        bgSetScroll(2,0,-shake_);picture_effect();bgUpdate();
    }
    void hold(int frames) {while(frames-->0) tick();}
    void glyph(int x,int y,unsigned char c) {
        if(c<0x20 || c>=0x7f) return;
        const auto *rows=font8x16[c-0x20];
        for(int row=0;row<16;++row) for(int col=0;col<8;++col)
            if(rows[row]&(0x80>>col)) BG_BMP_RAM_SUB(0)[(y+row)*256+x+col]=0xffff;
    }
    bool picture(unsigned sheet,unsigned quarter) {
        if(sheet>=unsigned(EndingSheet::Count) || quarter>=4) return fail("Invalid ending picture selection");
        if(loaded_!=int(sheet)) {
            char path[64];std::snprintf(path,sizeof(path),"nitro:/ending_%s.bin",ending_sheet_names[sheet]);
            AssetFile input;
            const bool okay=input.open(path,asset_bytes,asset_bytes) && input.read(data_,asset_bytes) && input.finish();
            if(!okay || !ending_art_asset_valid(data_,asset_bytes)) {
                std::snprintf(error,sizeof(error),"%s\n%s",path,okay ? "Invalid ending artwork" : input.error());
                return false;
            }
            loaded_=sheet;
        }
        if(drawn_==int(sheet) && quarter_==int(quarter)) return true;
        // Decode only into the non-displayed 128KiB VRAM page. A complete
        // opaque picture is switched at the next cue's VBlank, never mid-read.
        pending_page_=page_==0 ? 8 : 0;
        u16 *out=BG_BMP_RAM(pending_page_)+top*256;
        const u8 *pixels=data_+56+quarter*picture_bytes;
        u16 colors[16];for(unsigned i=0;i<16;++i) colors[i]=0x8000|word(data_+24+i*2);
        for(unsigned i=0;i<width*height;i+=2) {
            const unsigned packed=pixels[i/2];out[i]=colors[packed&15];out[i+1]=colors[packed>>4];
        }
        drawn_=sheet;quarter_=quarter;pending_=true;return true;
    }
public:
    ~EndingView() {
        if(data_) {
            // No BLDY lease may leak into title or an error console.
            // Hold both displays black while the next owner rebuilds them.
            REG_MASTER_BRIGHT=(2<<14)|16;REG_MASTER_BRIGHT_SUB=(2<<14)|16;
            REG_BLDCNT=0;video_set_fade(0);
            REG_DISPCNT&=~(DISPLAY_WIN0_ON|DISPLAY_WIN1_ON);
        }
        scene_workspace_release(this);
    }
    bool begin() {
        data_=reinterpret_cast<u8 *>(scene_workspace_acquire(this));
        if(!data_) return fail("Ending render workspace already leased");
        music_stop();sfx_stop();
        REG_MASTER_BRIGHT=(2<<14)|16;REG_MASTER_BRIGHT_SUB=(2<<14)|16;
        lcdMainOnTop();videoSetMode(MODE_5_2D);videoSetModeSub(MODE_5_2D);
        vramSetBankA(VRAM_A_MAIN_BG_0x06000000);vramSetBankB(VRAM_B_MAIN_BG_0x06020000);
        vramSetBankC(VRAM_C_SUB_BG);
        // Never reinitialize OAM or disturb bank E's resident graphics.
        for(int slot=0;slot<128;++slot) oamSetHidden(&oamMain,slot,true);
        oamUpdate(&oamMain);oamDisable(&oamMain);
        REG_DISPCNT&=~(DISPLAY_WIN0_ON|DISPLAY_WIN1_ON);
        BG_PALETTE[0]=0;
        REG_BLDCNT=0;REG_BLDCNT_SUB=0;REG_BLDALPHA=0;
        for(int layer=0;layer<4;++layer) bgHide(layer);
        dmaFillHalfWords(0,BG_BMP_RAM(0),256*1024);
        dmaFillHalfWords(0x8000,BG_BMP_RAM_SUB(0),128*1024);
        const int main=bgInit(2,BgType_Bmp16,BgSize_B16_256x256,0,0);
        const int sub=bgInitSub(2,BgType_Bmp16,BgSize_B16_256x256,0,0);
        bgSetScroll(main,0,0);bgSetScale(main,256,256);bgWrapOff(main);
        bgSetScroll(sub,0,0);bgSetScale(sub,256,256);bgWrapOff(sub);
        bgHide(4);bgHide(5);bgHide(7);bgShow(main);bgShow(sub);
        picture_effect();REG_MASTER_BRIGHT_SUB=0;bgUpdate();return true;
    }
    bool operator()(EndingCue cue) {
        switch(cue.kind) {
        case EndingKind::Picture:
            if(!picture(cue.value,cue.detail)) return false;
            pending_subtitle_=ending_picture_subtitle(EndingSheet(cue.value),cue.detail);
            shake_=cue.shake;break;
        case EndingKind::Tone:
            if(cue.value>200) return fail("Invalid ending brightness");
            tone_=cue.value;
            if(cue.detail) {tick();REG_MASTER_BRIGHT_SUB=brightness(tone_);hold(cue.frames ? cue.frames-1 : 0);return true;}
            break;
        case EndingKind::Wait: break;
        case EndingKind::Shake: shake_=cue.shake;break;
        case EndingKind::Caption: {
            if(cue.value>=unsigned(EndingText::Count) || cue.detail>1) return fail("Invalid ending caption");
            const char *text=ending_text[cue.value];const unsigned length=std::strlen(text);
            if(length>32) return fail("Ending caption exceeds screen width");
            const int left=(256-int(length)*8)/2,y=64+cue.detail*32;
            for(unsigned i=0;i<length;++i) {tick();glyph(left+i*8,y,text[i]);hold(2);}
            return true;
        }
        case EndingKind::Clear:
            // The script clears only under native black, between sequences.
            dmaFillHalfWords(0,BG_BMP_RAM(0),256*1024);
            dmaFillHalfWords(0x8000,BG_BMP_RAM_SUB(0),128*1024);
            subtitle_=pending_subtitle_=EndingSubtitle::None;
            drawn_=quarter_=-1;pending_=false;shake_=0;break;
        case EndingKind::Music:
            music_stop();
            if(!music_play_track(cue.value==unsigned(EndingSong::Iris) ? NATIVE_IRIS : NATIVE_ST1)) {
                std::snprintf(error,sizeof(error),"Ending music: %s",music_error());return false;
            }
            break;
        case EndingKind::MusicFade: music_fade_out_nonblock();break;
        }
        hold(cue.frames);return true;
    }
    void acknowledge() {
        tick();
        constexpr char prompt[]="A/B/START or touch: TITLE";
        constexpr int left=(256-(sizeof(prompt)-1)*8)/2;
        for(unsigned i=0;i<sizeof(prompt)-1;++i) glyph(left+i*8,168,prompt[i]);
        bool released=false;
        while(true) {
            tick();scanKeys();
            if(!(keysHeld()&confirm)) released=true;
            if(released && (keysDown()&confirm)) break;
        }
        music_fade_out_nonblock();
        for(int i=1;i<=20;++i) {tone_=100-i*5;tick();REG_MASTER_BRIGHT_SUB=brightness(tone_);}
    }
};
}

bool ending_art_asset_valid(const void *data,size_t size)
{
    if(!data || size!=asset_bytes) return false;
    const auto *p=static_cast<const u8 *>(data);
    if(std::memcmp(p,"HREND1\0\0",8) || word(p+8)!=width || word(p+10)!=height ||
       word(p+12)!=320 || word(p+14)!=200 || word(p+16)!=4 || word(p+18)!=4 || dword(p+20)!=size) return false;
    for(int i=0;i<16;++i) if(word(p+24+i*2)&0x8000) return false;
    return true;
}

bool ending_run(EndingRoute route,bool good)
{
    error[0]=0;
    if(route!=EndingRoute::Makai && route!=EndingRoute::Jigoku) return fail("Invalid ending route");
    EndingView view;
    if(!view.begin() || !ending_sequence(route,good,view)) {music_stop();return false;}
    view.acknowledge();music_stop();return true;
}
const char *ending_error() {return error;}
