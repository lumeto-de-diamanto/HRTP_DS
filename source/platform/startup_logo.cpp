#include "startup_logo.hpp"
#include "main/startup_logo.hpp"
#include "sprites/StartupLogo.h"
#include "fonts/font8x16.h"
#include <nds.h>
#include <algorithm>
#include <cstring>

namespace {
constexpr int left=0,right=256,top=39,bottom=153;
constexpr int logo_base=16,logo_page_blocks=4;
constexpr unsigned buttons=KEY_A|KEY_B|KEY_X|KEY_Y|KEY_START|KEY_SELECT|KEY_L|KEY_R|
    KEY_UP|KEY_DOWN|KEY_LEFT|KEY_RIGHT;

// Input is Q1 native pixels; project without discarding the halfway position.
int scaled_half(int value) {return value>=0 ? value*2/7 : -((-value*2+6)/7);}

void attribution()
{
    constexpr const char *lines[]={"Original game by","ZUN/Jun'ya Ota","1997","",
        "Unofficial DS port by","Lumeto de Diamanto","2026"};
    for(int line=0;line<7;++line) {
        const int left=(256-int(std::strlen(lines[line]))*8)/2,top=28+line*20;
        for(int ch=0;lines[line][ch];++ch) {
            const auto *glyph=font8x16[static_cast<unsigned char>(lines[line][ch])-0x20];
            for(int y=0;y<16;++y) for(int x=0;x<8;++x)
                if(glyph[y]&(0x80>>x)) BG_BMP_RAM_SUB(0)[(top+y)*256+left+ch*8+x]=0xffff;
        }
    }
}

void span(u16 *page,int x,int y,int count,int ink)
{
    if(y<top || y>=bottom) return;
    const int end=std::min(right,x+count);x=std::max(left,x);
    if(x>=end) return;
    const u16 color=0x8000|StartupLogo_palette[ink];
    // Stars are single pixels: CPU halfword stores avoid hundreds
    // of tiny DMA setups. Circle spans/clears still use DMA fills.
    if(end-x==1) page[y*256+x]=color;
    else dmaFillHalfWords(color,page+y*256+x,(end-x)*2);
}

void render(u16 *page,const StartupLogoFrame &previous,const StartupLogoFrame &current,bool midpoint)
{
    for(int y=top;y<bottom;++y) span(page,left,y,right-left,0);
    for(int i=0;i<50;++i) {
        const auto star=StartupLogoAnimation::display_point(previous.stars[i],current.stars[i],midpoint,true);
        if(star.x>=192 && star.x<1088 && star.y>=200 && star.y<600)
            span(page,scaled_half(star.x-192),top+scaled_half(star.y-200),1,5);
    }
    // Grow the original 448x200 clip proportionally to the full screen width.
    for(int i=3;i>=0;--i) {
        const auto circle=StartupLogoAnimation::display_point(previous.circles[i],current.circles[i],midpoint);
        const int cx=scaled_half(circle.x-192),cy=top+scaled_half(circle.y-200);
        int radius=55;
        for(int y=0;y<=55;++y) {
            while(radius*radius+y*y>55*55) --radius;
            span(page,cx-radius,cy+y,radius*2+1,4-i);
            if(y) span(page,cx-radius,cy-y,radius*2+1,4-i);
        }
    }
}

void render_logo(u16 *page,const StartupLogoFrame &previous,const StartupLogoFrame &current,bool midpoint)
{
    // Separate Bmp8 pages fit in bank D. Palette index 0 is transparent, so
    // native BG3 -> BG2 alpha blending affects lettering, never its backdrop.
    const auto &frame=midpoint ? previous : current;
    // Both sets of legacy fade cels change glyph colors. Always use the
    // full-bright ZUN Soft/Touhou Project pairs; BLDALPHA owns BOTH ramps.
    const int cel=frame.cel<0 ? -1 : frame.cel<8 ? 6 : 8;
    for(int y=0;y<16;++y) {
        u16 row[128]{};
        const int shift=StartupLogoAnimation::wave_shift(y,current);
        const int shift_half=midpoint ? StartupLogoAnimation::wave_shift(y,previous)+shift : shift*2;
        // Lettering stays at its original 128x16 size, independent of scene scale.
        if(cel>=0) for(int part=0;part<2;++part) {
            const int x0=64+part*64+scaled_half(shift_half);
            for(int x=0;x<64;++x) {
                const int dx=x0+x,ink=StartupLogo_cels[cel+part][y][x];
                if(ink && dx>=0 && dx<256) row[dx/2]|=u16(ink)<<((dx&1)*8);
            }
        }
        // Stack rows may live in DTCM: use CPU halfword stores, never DMA.
        for(int x=0;x<128;++x) page[(88+y)*128+x]=row[x];
    }
}
}

void startup_logo_play(unsigned seed)
{
    REG_MASTER_BRIGHT=REG_MASTER_BRIGHT_SUB=(2<<14)|16;
    lcdMainOnTop();
    videoSetMode(MODE_5_2D);videoSetModeSub(MODE_5_2D);
    vramSetBankA(VRAM_A_MAIN_BG_0x06000000);
    vramSetBankB(VRAM_B_MAIN_BG_0x06020000);vramSetBankC(VRAM_C_SUB_BG);
    vramSetBankD(VRAM_D_MAIN_BG_0x06040000);
    REG_BLDCNT=REG_BLDCNT_SUB=0;BG_PALETTE[0]=BG_PALETTE_SUB[0]=0;
    dmaFillHalfWords(0,BG_BMP_RAM(0),256*256*2);
    dmaFillHalfWords(0,BG_BMP_RAM(8),256*256*2);
    dmaFillHalfWords(0,BG_BMP_RAM(logo_base),128*1024);
    dmaFillHalfWords(0,BG_BMP_RAM_SUB(0),256*256*2);
    const int background=bgInit(2,BgType_Bmp16,BgSize_B16_256x256,0,0);
    const int logo=bgInit(3,BgType_Bmp8,BgSize_B8_256x256,logo_base,0);
    const int credits=bgInitSub(2,BgType_Bmp16,BgSize_B16_256x256,0,0);
    bgSetScale(background,256,256);bgSetScroll(background,0,0);
    bgSetScale(logo,256,256);bgSetScroll(logo,0,0);
    bgSetPriority(logo,0);bgSetPriority(background,1);
    bgSetScale(credits,256,256);bgSetScroll(credits,0,0);
    for(int i=0;i<16;++i) BG_PALETTE[i]=StartupLogo_palette[i];
    REG_BLDCNT=BLEND_ALPHA|BLEND_SRC_BG3|BLEND_DST_BG2;
    REG_BLDALPHA=16<<8;
    attribution();bgUpdate();
    StartupLogoAnimation animation(seed);StartupLogoFrame frame,previous;
    bool first=true,skipped=false;
    int back=1;
    while(animation.next(frame)) {
        if(first) {previous=frame;first=false;}
        for(int half=0;half<2;++half) {
            const bool midpoint=half==0;
            render(BG_BMP_RAM(back*8),previous,frame,midpoint);
            render_logo(BG_BMP_RAM(logo_base+back*logo_page_blocks),previous,frame,midpoint);
            swiWaitForVBlank();
            // Keep source fade/cel updates at the original even-VBlank points;
            // only continuous motion gets the extra halfway presentation.
            const int tone=midpoint ? previous.tone : frame.tone;
            const int fade=16-(tone*16+50)/100;
            REG_MASTER_BRIGHT=REG_MASTER_BRIGHT_SUB=fade ? (2<<14)|fade : 0;
            const auto &shown=midpoint ? previous : frame;
            const int opacity=shown.cel<0 ? 0 :
                std::clamp(std::min(shown.frame-49,170-shown.frame),0,16);
            REG_BLDALPHA=opacity|((16-opacity)<<8);
            bgSetMapBase(background,back*8);
            bgSetMapBase(logo,logo_base+back*logo_page_blocks);
            bgUpdate();back^=1;
            scanKeys();if(keysHeld()&(buttons|KEY_TOUCH)) {skipped=true;break;}
        }
        previous=frame;
        if(skipped) break;
    }
    // Keep button release gating, but dismiss a touch skip immediately. The
    // title's existing release guard consumes the stylus AFTER revealing its
    // animated screen, rather than freezing the last intro frame under a tap.
    scanKeys();while(keysHeld()&buttons) {swiWaitForVBlank();scanKeys();}
    REG_MASTER_BRIGHT=REG_MASTER_BRIGHT_SUB=(2<<14)|16;
    dmaFillHalfWords(0,BG_BMP_RAM(0),256*256*2);
    dmaFillHalfWords(0,BG_BMP_RAM(8),256*256*2);
    dmaFillHalfWords(0,BG_BMP_RAM(logo_base),128*1024);
    dmaFillHalfWords(0,BG_BMP_RAM_SUB(0),256*256*2);
    bgHide(logo);REG_BLDCNT=REG_BLDALPHA=0;
    for(int i=0;i<16;++i) BG_PALETTE[i]=0;
    bgUpdate();REG_MASTER_BRIGHT=REG_MASTER_BRIGHT_SUB=0;
}
