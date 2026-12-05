#include "startup_filesystem.hpp"
#include <filesystem.h>
#include <nds.h>
#include "backgrounds/NitroError.h"
#include "fonts/font8x16.h"

namespace {
constexpr char message[] =
    "ERROR!\n"
    "NitroFS could not be initialized.\n\n"
    "If you are playing using a flashcard, make sure that it supports DLDI, "
    "and that your ROM launcher supports the argv protocol.\n\n"
    "Press START to exit.";

void glyph(int x,int y,unsigned char ch,u16 color)
{
    if(ch<0x20 || ch>=0x80) return;
    for(int row=0;row<16;++row) for(int col=0;col<8;++col)
        if(font8x16[ch-0x20][row]&(0x80>>col))
            BG_BMP_RAM_SUB(0)[(y+row)*256+x+col]=color;
}

void draw_message()
{
    // 30 columns at 8x16, with full-height paragraph gaps: all eleven
    // wrapped lines fit in 176px, keeping an 8px margin on every side.
    int column=0,y=8;
    for(const char *p=message;*p;) {
        if(*p=='\n') {y+=16;column=0;++p;continue;}
        if(*p==' ') {if(column) ++column;++p;continue;}
        int length=0;while(p[length] && p[length]!=' ' && p[length]!='\n') ++length;
        if(column+length>30) {column=0;y+=16;}
        for(int i=0;i<length;++i)
            glyph(8+8*column++,y,static_cast<unsigned char>(*p++),
                  y==8 ? (0x8000|RGB15(31,8,8)) : 0xffff);
    }
}

void show_error()
{
    // This runs BEFORE game/video/audio initialization: no heap, files,
    // sprite allocations, normal HUD, or gameplay resource ownership.
    REG_MASTER_BRIGHT=REG_MASTER_BRIGHT_SUB=(2<<14)|16;
    lcdMainOnTop();
    videoSetMode(MODE_5_2D);videoSetModeSub(MODE_5_2D);
    vramSetBankA(VRAM_A_MAIN_BG_0x06000000);
    vramSetBankC(VRAM_C_SUB_BG);
    REG_BLDCNT=REG_BLDCNT_SUB=0;
    const int top=bgInit(2,BgType_Bmp16,BgSize_B16_256x256,0,0);
    const int bottom=bgInitSub(2,BgType_Bmp16,BgSize_B16_256x256,0,0);
    bgSetScroll(top,0,0);bgSetScale(top,256,256);
    bgSetScroll(bottom,0,0);bgSetScale(bottom,256,256);
    dmaFillHalfWords(0x8000,BG_BMP_RAM(0),256*256*2);
    dmaFillHalfWords(0x8000,BG_BMP_RAM_SUB(0),256*256*2);
    const int left=(256-NitroError_width)/2,top_y=192-NitroError_height;
    for(int y=0;y<NitroError_height;++y) for(int x=0;x<NitroError_width;++x) {
        const u16 packed=NitroError_pixels[y*((NitroError_width+3)/4)+x/4];
        const int index=(packed>>((x%4)*4))&15;
        BG_BMP_RAM(0)[(top_y+y)*256+left+x]=0x8000|NitroError_palette[index];
    }
    draw_message();bgUpdate();
    swiWaitForVBlank();
    REG_MASTER_BRIGHT=REG_MASTER_BRIGHT_SUB=0;
    do {
        swiWaitForVBlank();scanKeys();
    } while(!(keysDown()&KEY_START));
}
}

bool startup_filesystem_init()
{
    // The SDK leaves DISPCNT in display-off mode, which is WHITE on the DS.
    // Claim both displays before NitroFS, FAT/EEPROM reads or other startup
    // work can wait for frames. Brightness alone cannot hide display-off or
    // forced blank: enable normal output with no BG/OBJ layers underneath it.
    REG_MASTER_BRIGHT=REG_MASTER_BRIGHT_SUB=(2<<14)|16;
    BG_PALETTE[0]=BG_PALETTE_SUB[0]=0;
    videoSetMode(MODE_0_2D);videoSetModeSub(MODE_0_2D);
    if(nitroFSInit(nullptr)) return true;
    show_error();return false;
}
