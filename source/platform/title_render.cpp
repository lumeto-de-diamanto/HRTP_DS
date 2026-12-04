#include "title_render.hpp"
#include "font16x16.hpp"
#include "fonts/font8x16.h"
#include "music.hpp"
#include "title_tracks.hpp"
#include <nds.h>
#include <cstdio>
#include <cstring>

namespace {
char error[192];
constexpr int frame_left=24,frame_top=27,frame_width=208,frame_height=154;
constexpr unsigned buttons=KEY_A|KEY_B|KEY_START|KEY_UP|KEY_DOWN|KEY_LEFT|KEY_RIGHT|KEY_TOUCH;
constexpr int orb_source=512,orb_display=168,orb_turn_ticks=720;
constexpr int orb_scale=(orb_source*256+orb_display/2)/orb_display; // inverse Q8 scale, 780
constexpr long artwork_bytes=28+512+256*192+32+frame_width*frame_height/2+orb_source*orb_source/4;
int orb_background=-1,orb_tick=0;
unsigned word(const unsigned char *p) {return p[0]|(p[1]<<8);}
unsigned dword(const unsigned char *p) {return word(p)|(word(p+2)<<16);}
bool fail(const char *why) {std::snprintf(error,sizeof(error),"%s",why);return false;}

// Decode packed rows straight into halfword-safe bitmap VRAM. No heap cache,
// DMA from a DTCM stack, or persistent title artwork allocation is needed.
bool read_image(FILE *file,int width,int height,u16 *target,int x,int y)
{
    unsigned char raw[128],palette[32];u16 colors[16];
    if(std::fread(palette,1,sizeof(palette),file)!=sizeof(palette)) return fail("Title palette read failed");
    for(int i=0;i<16;++i) {colors[i]=word(palette+i*2);if(colors[i]&0x8000) return fail("Invalid title palette");}
    for(int row=0;row<height;++row) {
        if(std::fread(raw,1,width/2,file)!=size_t(width/2)) return fail("Title artwork read failed");
        for(int col=0;col<width;++col)
            target[(y+row)*256+x+col]=0x8000|colors[(raw[col/2]>>((col&1)*4))&15];
    }
    return true;
}

bool read_indexed(FILE *file,int width,int height,u16 *target)
{
    unsigned char row[256];
    for(int y=0;y<height;++y) {
        if(std::fread(row,1,width,file)!=size_t(width)) return fail("Title artwork read failed");
        // Bitmap VRAM does not support byte writes, and the stack may be DTCM.
        for(int x=0;x<width;x+=2) target[y*width/2+x/2]=row[x]|(row[x+1]<<8);
    }
    return true;
}

bool read_orb(FILE *file)
{
    unsigned char row[orb_source/4];
    u16 *target=BG_BMP_RAM(4);
    for(int y=0;y<orb_source;++y) {
        if(std::fread(row,1,sizeof(row),file)!=sizeof(row)) return fail("Title orb read failed");
        for(int x=0;x<orb_source;x+=4) {
            const unsigned bits=row[x/4];
            u16 *out=target+(y*orb_source+x)/2;
            out[0]=u16(33+(bits&3))|u16(33+((bits>>2)&3))<<8;
            out[1]=u16(33+((bits>>4)&3))|u16(33+(bits>>6))<<8;
        }
    }
    return true;
}

bool load_art()
{
    FILE *file=std::fopen("nitro:/title.bin","rb");
    if(!file) return fail("Cannot open nitro:/title.bin");
    unsigned char header[28];
    bool okay=std::fread(header,1,sizeof(header),file)==sizeof(header) &&
        !std::memcmp(header,"HTITLE5\0",8) && word(header+8)==256 && word(header+10)==192 &&
        word(header+12)==frame_width && word(header+14)==frame_height &&
        word(header+16)==orb_source && word(header+18)==orb_source &&
        word(header+20)==1 && word(header+22)==2 && dword(header+24)==artwork_bytes;
    if(!okay) fail("Invalid title artwork header");
    if(okay && (std::fseek(file,0,SEEK_END) || std::ftell(file)!=artwork_bytes ||
                std::fseek(file,sizeof(header),SEEK_SET))) okay=fail("Invalid title artwork length/seek");
    unsigned char palette[512];
    if(okay && std::fread(palette,1,sizeof(palette),file)!=sizeof(palette)) okay=fail("Title palette read failed");
    if(okay) for(int i=0;i<256;++i) {
        const u16 color=word(palette+i*2);
        if(color&0x8000 || (i==0 && color)) {okay=fail("Invalid title palette");break;}
        if(i>=33 && i<=36 && color!=(i==33 ? 0 : i==34 ? 4 : i==35 ? 8 : 14)) {
            okay=fail("Invalid title orb palette");break;
        }
        BG_PALETTE[i]=color;
    }
    if(okay) okay=read_indexed(file,256,192,BG_BMP_RAM(0));
    if(okay) okay=read_image(file,frame_width,frame_height,BG_BMP_RAM_SUB(0),frame_left,frame_top);
    if(okay) okay=read_orb(file);
    if(okay && (std::fgetc(file)!=EOF || std::ferror(file))) okay=fail("Invalid title artwork length/read");
    if(std::fclose(file)!=0) okay=fail("Title artwork close failed");
    return okay;
}

void vblank() {
    do {swiWaitForVBlank();} while(REG_VCOUNT<192 || REG_VCOUNT>=200);
    if(orb_background>=0) {
        orb_tick=(orb_tick+1)%orb_turn_ticks;
        bgSetRotateScale(orb_background,orb_tick*32768/orb_turn_ticks,orb_scale,orb_scale);
        bgUpdate();
    }
}
void release_input() {
    scanKeys();while(keysHeld()&buttons) {vblank();scanKeys();}
}

struct TitleOrbLease {
    int bg;
    ~TitleOrbLease() {orb_background=-1;bgHide(bg);}
};

void clear_menu()
{
    // Original five-row text area, not the entire interior: the four corner
    // orbs and the copyright notice are persistent artwork, never erased.
    for(int y=48;y<144;++y) dmaFillHalfWords(0x8000,BG_BMP_RAM_SUB(0)+y*256+42,180*2);
    // Music BACK now sits below the transport. Keep the lower corner orbs
    // outside this narrower clearing strip, and retain the frame/copyright.
    for(int y=144;y<156;++y) dmaFillHalfWords(0x8000,BG_BMP_RAM_SUB(0)+y*256+58,140*2);
}

void text(int x,int y,const char *s,u16 color,bool full=false)
{
    for(;*s;++s,x+=full ? 16 : 8) {
        const unsigned char ch=*s;
        if(ch==' ') continue;
        const u16 *wide=full ? font16x16_find(ch=='.' ? 0x2125 : 0x2300+ch) : nullptr;
        if(full && !wide) continue;
        for(int row=0;row<16;++row) for(int col=0;col<(full ? 16 : 8);++col) {
            const bool ink=full ? (wide[row]&(0x8000>>col)) : (font8x16[ch-0x20][row]&(0x80>>col));
            if(ink && unsigned(x+col)<256 && unsigned(y+row)<192)
                BG_BMP_RAM_SUB(0)[(y+row)*256+x+col]=color;
        }
    }
}
void japanese(int x,int y,const uint16_t *jis,unsigned count,u16 color)
{
    for(unsigned i=0;i<count;++i,x+=16) {
        const u16 *glyph=font16x16_find(jis[i]);if(!glyph) continue;
        for(int row=0;row<16;++row) for(int col=0;col<16;++col)
            if(glyph[row]&(0x8000>>col)) BG_BMP_RAM_SUB(0)[(y+row)*256+x+col]=color;
    }
}

void transport_button(int button,bool pause,u16 color)
{
    const auto box=TitleLayout::transport(button);
    auto pixel=[](int x,int y,u16 ink){BG_BMP_RAM_SUB(0)[y*256+x]=ink;};
    for(int x=box.x;x<box.x+box.w;++x) {pixel(x,box.y,color);pixel(x,box.y+box.h-1,color);}
    for(int y=box.y;y<box.y+box.h;++y) {pixel(box.x,y,color);pixel(box.x+box.w-1,y,color);}
    const int cx=box.x+box.w/2,cy=box.y+box.h/2;
    if(button!=1) {
        // font.bmp cells [2,42] / [2,43]: right / left, JIS 0x222a / 0x222b.
        const uint16_t arrow=button==0 ? 0x222b : 0x222a;
        japanese(box.x+(box.w-16)/2,box.y+(box.h-16)/2,&arrow,1,0xffff);
    } else if(pause) {
        for(int y=cy-4;y<=cy+4;++y) for(int x=cx-4;x<=cx+4;++x)
            if(x<cx-1 || x>cx+1) pixel(x,y,0xffff);
    } else {
        for(int y=-4;y<=4;++y) for(int x=0;x<=4-(y<0 ? -y : y);++x)
            pixel(cx-2+x,cy+y,0xffff);
    }
}

void draw(const TitleMenu &menu)
{
    clear_menu();
    const u16 inactive=0x8000|RGB15(19,4,4),disabled=0x8000|RGB15(10,10,10);
    if(menu.page==TitlePage::Main) {
        const char *labels[]={"START","CONTINUE","OPTION","SCORE"};
        const int left[]={82,58,74,82};
        for(int i=0;i<4;++i) text(left[i],TitleLayout::row_y(menu.page,i),labels[i],
            i==1 && !menu.can_continue ? disabled : i==menu.selection ? 0xffff : inactive,true);
    } else if(menu.page==TitlePage::Options) {
        const char *ranks[]={" EASY ","NORMAL"," HARD ","LUNATIC"};
        char lives[]="   0  ";lives[3]='0'+menu.settings.reserve_lives+1;
        const char *labels[]={"RANK","MUSIC","PLAYER","MUSIC TEST","BACK"};
        const int left[]={58,50,42,48,96};
        const char *values[]={ranks[menu.settings.rank],menu.settings.music ? "  FM  " : "  OFF ",lives};
        for(int i=0;i<5;++i) {
            const u16 color=i==menu.selection ? 0xffff : inactive;
            const int top=TitleLayout::row_y(menu.page,i);
            text(left[i],top,labels[i],color,true);
            if(i<3) text(146,top,values[i],color);
        }
    } else {
        const u16 color=menu.selection==0 ? 0xffff : inactive;
        text(42,68,"MUSIC No.",color,true);
        char number[]={char('0'+menu.track/10),char('0'+menu.track%10),0};text(186,68,number,color);
        const auto &song=title_tracks::songs[menu.track];
        if(song.english) text(42+song.indent,88,song.english,color);
        else japanese(42+song.indent,88,song.jis,song.length,color);
        if(song.suffix) text(42+song.indent+int(song.length)*16,88,song.suffix,color);
        text(96,TitleLayout::row_y(TitlePage::Music,1),"BACK",menu.selection==1 ? 0xffff : inactive,true);
        for(int i=0;i<3;++i) transport_button(i,menu.audition==menu.track && !menu.audition_paused,inactive);
    }
}

void fade(bool out)
{
    for(int step=1;step<=16;++step) {
        vblank();
        const int amount=out ? step : 16-step;
        const u16 brightness=amount ? (2<<14)|amount : 0;
        REG_MASTER_BRIGHT=brightness;REG_MASTER_BRIGHT_SUB=brightness;
    }
}
}

TitleAction title_menu_run(TitleSettings &settings,bool can_continue)
{
    error[0]=0;
    orb_background=-1;orb_tick=0;
    REG_MASTER_BRIGHT=(2<<14)|16;REG_MASTER_BRIGHT_SUB=(2<<14)|16;
    lcdMainOnTop();videoSetMode(MODE_5_2D);videoSetModeSub(MODE_5_2D);
    vramSetBankA(VRAM_A_MAIN_BG_0x06000000);vramSetBankB(VRAM_B_MAIN_BG_0x06020000);
    vramSetBankD(VRAM_D_MAIN_BG_0x06040000);
    vramSetBankC(VRAM_C_SUB_BG);
    REG_BLDCNT=0;REG_BLDCNT_SUB=0;REG_BLDALPHA=0;
    BG_PALETTE[0]=0;BG_PALETTE_SUB[0]=0;
    // Lettering: 64KiB; one 512x512 Bmp8 orb: 256KiB, in A+B+D. Bank E's
    // resident sprite graphics are never remapped or reinitialized.
    dmaFillHalfWords(0,BG_BMP_RAM(0),320*1024);
    dmaFillHalfWords(0x8000,BG_BMP_RAM_SUB(0),256*256*2);
    const int top=bgInit(2,BgType_Bmp8,BgSize_B8_256x256,0,0);
    const int orb=bgInit(3,BgType_Bmp8,BgSize_B8_512x512,4,0);
    TitleOrbLease orb_lease{orb};
    const int bottom=bgInitSub(2,BgType_Bmp16,BgSize_B16_256x256,0,0);
    bgSetScroll(top,0,0);bgSetScale(top,256,256);
    bgSetPriority(top,0);bgSetPriority(orb,1);bgWrapOff(orb);
    // Pin source (256,256) to screen (128,96); inverse scale downsamples the
    // high-resolution texture to ~168px. Only this BG matrix changes per frame.
    bgSetCenter(orb,128,96);bgSetScroll(orb,256,256);bgSetRotateScale(orb,0,orb_scale,orb_scale);
    bgSetScroll(bottom,0,0);bgSetScale(bottom,256,256);
    if(!load_art()) return TitleAction::Error;
    if(!music_set_enabled(settings.music) || !music_play_track(NATIVE_REIMU)) {
        fail(music_error());return TitleAction::Error;
    }
    orb_background=orb;
    TitleMenu menu(settings,can_continue,title_tracks::count);draw(menu);bgUpdate();
    fade(false);release_input();
    for(;;) {
        vblank();
        scanKeys();const unsigned down=keysDown();
        TitleInput input{int(bool(down&KEY_DOWN))-int(bool(down&KEY_UP)),
            int(bool(down&KEY_RIGHT))-int(bool(down&KEY_LEFT)),bool(down&(KEY_A|KEY_START)),bool(down&KEY_B)};
        if(down&KEY_TOUCH) {
            touchPosition touch;touchRead(&touch);
            input.tapped=TitleLayout::hit(menu.page,touch.px,touch.py);
        }
        const bool navigation_tap=input.tapped>=0 &&
            ((menu.page==TitlePage::Main && input.tapped<4 && (input.tapped!=1 || menu.can_continue)) ||
             (menu.page==TitlePage::Options && input.tapped>=3 && input.tapped<5) ||
             (menu.page==TitlePage::Music && input.tapped==1));
        if(navigation_tap) {
            // Show the selected row in white BEFORE changing pages/fading.
            // Six display frames minimum, longer while the stylus stays down;
            // consume the press so it cannot activate the destination menu.
            TitleMenu highlighted=menu;highlighted.selection=input.tapped;draw(highlighted);
            for(int frames=0;frames<6 || (keysHeld()&KEY_TOUCH);++frames) {
                vblank();
                scanKeys();
            }
        }
        const TitleAction action=menu.update(input);
        bool okay=true;
        if(action==TitleAction::MusicChanged) okay=music_set_enabled(settings.music);
        if(action==TitleAction::MusicEnter) {music_stop();okay=music_set_enabled(true);}
        if(action==TitleAction::MusicExit) okay=music_set_enabled(settings.music) && music_play_track(NATIVE_REIMU);
        if(action==TitleAction::PlayTrack) okay=music_play_track(title_tracks::songs[menu.track].id);
        if(action==TitleAction::PauseTrack) music_pause();
        if(action==TitleAction::ResumeTrack) music_resume();
        if(!okay || music_error()[0]) {fail(music_error());return TitleAction::Error;}
        if(action==TitleAction::Start || action==TitleAction::Continue || action==TitleAction::Scores) {
            fade(true);release_input();music_stop();return action;
        }
        if(input.vertical || input.horizontal || input.confirm || input.cancel || input.tapped>=0) draw(menu);
    }
}
const char *title_error() {return error;}
