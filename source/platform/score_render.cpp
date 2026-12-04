#include "score_render.hpp"
#include "score_store.hpp"
#include "asset_file.hpp"
#include "canvas.hpp"
#include "font16x16.hpp"
#include "fonts/font8x16.h"
#include "fonts/ScoreText.h"
#include "backgrounds/NitroError.h"
#include "verdict_render.hpp"
#include "video.hpp"
#include "music.hpp"
#include "sound_effects.hpp"
#include <nds.h>
#include <cstdio>
#include <cstring>
#include <initializer_list>

namespace {
constexpr unsigned controls=KEY_A|KEY_B|KEY_START|KEY_TOUCH|KEY_UP|KEY_DOWN|KEY_LEFT|KEY_RIGHT|KEY_L|KEY_R|KEY_X|KEY_Y|KEY_SELECT;
constexpr unsigned art_bytes=24+32+256*384/2,background_offset=(art_bytes+31)&~31u;
constexpr unsigned staged_offset=background_offset+256*384,staged_stride=6144+32768;
static_assert(staged_offset+2*staged_stride<=256*1024,"score staging must fit exclusive scene workspace");
constexpr u16 white=0x7fff,green=14|(31<<5)|(14<<10),red=31,gray=16|(16<<5)|(16<<10);
char error[192];
bool fail(const char *why) {std::snprintf(error,sizeof(error),"%s",why);return false;}
class ScoreView {
    u8 *data_=nullptr;
    u8 *background_=nullptr;
    int page_x_=0;
    bool armed_=false;
    bool healthy_=true;
    bool staged_=true;
    u16 colors_[16]{};
    uint32_t used_[2][32]{};
    unsigned next_tile_[2]{1,1};
    unsigned tile_limit_[2]{1,1};
    // Per engine: body maps [0,4KiB), footer map [4,6KiB), transparent
    // 4bpp tiles [16,48KiB), stationary bitmap [64,128KiB).
    u16 *maps(bool sub,bool footer=false) {
        if(staged_) return reinterpret_cast<u16*>(data_+staged_offset+sub*staged_stride)+(footer ? 2048 : 0);
        return (sub ? BG_BMP_RAM_SUB(0) : BG_BMP_RAM(0))+(footer ? 2048 : 0);
    }
    u16 *tiles(bool sub) {
        if(staged_) return reinterpret_cast<u16*>(data_+staged_offset+sub*staged_stride+6144);
        return sub ? BG_BMP_RAM_SUB(1) : BG_BMP_RAM(1);
    }
    unsigned allocate_tile(bool sub) {
        for(unsigned attempts=0;attempts<1023;++attempts) {
            const unsigned tile=next_tile_[sub];
            next_tile_[sub]=tile==1023 ? 1 : tile+1;
            const uint32_t bit=1u<<(tile%32);
            if(used_[sub][tile/32]&bit) continue;
            used_[sub][tile/32]|=bit;
            if(tile+1>tile_limit_[sub]) tile_limit_[sub]=tile+1;
            for(unsigned i=0;i<16;++i) tiles(sub)[tile*16+i]=0;
            return tile;
        }
        healthy_=fail("Score text tile capacity exceeded");return 0;
    }
    void clear_map(bool sub,u16 *map) {
        for(unsigned i=0;i<1024;++i) {
            const unsigned tile=map[i]&1023;
            if(tile) used_[sub][tile/32]&=~(1u<<(tile%32));
            map[i]=0;
        }
    }
    void clear_footer() {clear_map(true,maps(true,true));}
    void ink_pixel(int x,int y,unsigned ink) {
        if(unsigned(x)>=256 || unsigned(y)>=384) return;
        const bool sub=y>=192,footer=y>=352;
        const unsigned px=x+(footer ? 0 : page_x_),py=y%192;
        auto &cell=maps(sub,footer)[(px/256)*1024+(py/8)*32+(px%256)/8];
        unsigned tile=cell&1023;
        if(!tile) {if(!ink) return;tile=allocate_tile(sub);if(!tile) return;cell=(2<<12)|tile;}
        auto &bits=tiles(sub)[tile*16+(py%8)*2+(px%8)/4];
        const unsigned shift=(px%4)*4;
        bits=(bits&~(15u<<shift))|(ink<<shift);
    }
    void pixel(int x,int y,u16 color) {ink_pixel(x,y,color==white ? 1 : color==green ? 2 : color==red ? 3 : 4);}
    void erase(int x,int y,int width,int height) {
        for(int row=y;row<y+height;++row) for(int col=x;col<x+width;++col) ink_pixel(col,row,0);
    }
    void glyph(int x,int y,uint16_t jis,u16 color) {
        const auto *rows=font16x16_find(jis);
        if(rows) for(int row=0;row<16;++row) for(int col=0;col<16;++col)
            if(rows[row]&(0x8000>>col)) pixel(x+col,y+row,color);
    }
    void wide(int x,int y,score_text::Text text,u16 color=white) {
        for(unsigned i=0;i<text.length;++i) glyph(x+i*16,y,text.jis[i],color);
    }
    void ascii(int x,int y,const char *text,u16 color=white) {
        for(unsigned i=0;text[i];++i) {
            const unsigned c=unsigned(char(text[i]));
            if(c>=32 && c<127) for(int row=0;row<16;++row) for(int col=0;col<8;++col)
                if(font8x16[c-32][row]&(0x80>>col)) pixel(x+i*8+col,y+row,color);
        }
    }
    void centered(int y,score_text::Text text,u16 color=white) {wide((256-text.length*16)/2,y,text,color);}
    void restore() {
        restore_page(0);restore_page(256);clear_footer();
    }
    void restore_page(int column) {
        // Only hidden text tiles are reclaimed. Reimu's bitmap never changes.
        for(bool sub:{false,true}) clear_map(sub,maps(sub)+column/256*1024);
    }
    void progress(int y,const ScoreEntry &entry,u16 color) {
        using namespace score_text;
        if(entry.cleared) {
            wide(192,y,entry.route==ScoreRoute::Makai ? ClearedMakai : ClearedHell,color);
            ascii(224,y,"-",color);wide(232,y,Clear,color);
        } else {
            char stage[8];std::snprintf(stage,sizeof(stage),"%02u-",unsigned(entry.stage));ascii(208,y,stage,color);
            const auto route=entry.route==ScoreRoute::Shrine ? Shrine : entry.route==ScoreRoute::Makai ? Makai : entry.route==ScoreRoute::Jigoku ? Hell : None;
            wide(232,y,route,color);
        }
    }
    void record(int y,unsigned index,const ScoreEntry &entry,bool highlighted) {
        const u16 color=highlighted ? green : white;
        char number[16];std::snprintf(number,sizeof(number),"%02u",index+1);ascii(8,y,number,color);
        for(unsigned i=0;i<8;++i) glyph(32+i*16,y,entry.name[i],color);
        std::snprintf(number,sizeof(number),"%lu",(unsigned long)entry.score);
        ascii(248-int(std::strlen(number))*8,y,number,color);
        wide(32,y+16,score_text::places[index],color);progress(y+16,entry,color);
    }
public:
    bool good() const {return healthy_;}
    ~ScoreView() {
        if(data_) {REG_MASTER_BRIGHT=0x8010;REG_MASTER_BRIGHT_SUB=0x8010;REG_BLDCNT=0;REG_BLDCNT_SUB=0;video_set_fade(0);}
        scene_workspace_release(this);
    }
    void rearm() {armed_=false;}
    unsigned frame() {
        do {swiWaitForVBlank();} while(REG_VCOUNT<192 || REG_VCOUNT>=200);
        scanKeys();
        if(!(keysHeld()&controls)) armed_=true;
        return armed_ ? keysDown() : 0;
    }
    void consume() {armed_=false;}
    void fade(bool out) {
        for(unsigned step=1;step<=16;++step) {
            frame();const unsigned amount=out ? step : 16-step;
            REG_MASTER_BRIGHT=amount ? 0x8000|amount : 0;
            REG_MASTER_BRIGHT_SUB=REG_MASTER_BRIGHT;
        }
        if(out) frame(); // display full black before the next owner reuses VRAM
        rearm();
    }
    bool begin(bool collapsed) {
        data_=reinterpret_cast<u8*>(scene_workspace_acquire(this));
        if(!data_) return fail("Score render workspace already leased");
        background_=data_+background_offset;
        std::memset(data_+staged_offset,0,2*staged_stride);
        std::memset(background_,0,256*384);
        if(collapsed) {
            for(unsigned i=0;i<16;++i) colors_[i]=(NitroError_palette[i]&0x7bde)>>1;
            for(unsigned y=0;y<unsigned(NitroError_height);++y) for(unsigned x=0;x<unsigned(NitroError_width);++x) {
                const unsigned packed=NitroError_pixels[y*((NitroError_width+3)/4)+x/4];
                background_[(384-NitroError_height+y)*256+(256-NitroError_width)/2+x]=(packed>>((x%4)*4))&15;
            }
        } else {
            AssetFile file;
            const bool okay=file.open("nitro:/verdict.bin",art_bytes,art_bytes) && file.read(data_,art_bytes) && file.finish();
            if(!okay || !verdict_art_asset_valid(data_,art_bytes)) {std::snprintf(error,sizeof(error),"Score background: %s",okay ? "Invalid verdict artwork" : file.error());return false;}
            for(unsigned i=0;i<16;++i) colors_[i]=data_[24+i*2]|(data_[25+i*2]<<8);
            for(unsigned y=0;y<384;++y) for(unsigned x=0;x<256;++x)
                background_[y*256+x]=(data_[56+y*128+x/2]>>((x&1)*4))&15;
        }
        if(!music_play_track(NATIVE_ST7)) {std::snprintf(error,sizeof(error),"Score music: %s",music_error());return false;}
        return true;
    }
    void show(bool fade_in=true) {
        // Build art/maps/glyphs off-screen, then replace the completed view in
        // one VBlank. Only entrances from gameplay/title fade; a verdict
        // handoff retains its already-visible portrait throughout.
        frame();
        sfx_stop();lcdMainOnTop();videoSetMode(MODE_5_2D);videoSetModeSub(MODE_5_2D);
        vramSetBankA(VRAM_A_MAIN_BG_0x06000000);vramSetBankB(VRAM_B_MAIN_BG_0x06020000);vramSetBankC(VRAM_C_SUB_BG);
        for(int slot=0;slot<128;++slot) oamSetHidden(&oamMain,slot,true);
        oamUpdate(&oamMain);oamDisable(&oamMain);
        for(int bg=0;bg<8;++bg) bgHide(bg);
        REG_DISPCNT&=~(DISPLAY_WIN0_ON|DISPLAY_WIN1_ON);REG_BLDCNT=0;REG_BLDCNT_SUB=0;video_set_fade(0);
        // Transparent text pages scroll above the stationary portrait. Both
        // engines fit in their existing 128KiB BG banks, without heap or OAM.
        const int top=bgInit(3,BgType_Bmp8,BgSize_B8_256x256,4,0);
        const int bottom=bgInitSub(3,BgType_Bmp8,BgSize_B8_256x256,4,0);
        bgSetScroll(top,0,0);bgSetScale(top,256,256);bgWrapOff(top);bgSetPriority(top,3);
        bgSetScroll(bottom,0,0);bgSetScale(bottom,256,256);bgWrapOff(bottom);bgSetPriority(bottom,3);
        bgInit(0,BgType_Text4bpp,BgSize_T_512x256,0,1);
        bgInitSub(0,BgType_Text4bpp,BgSize_T_512x256,0,1);
        bgInit(1,BgType_Text4bpp,BgSize_T_256x256,2,1);
        bgInitSub(1,BgType_Text4bpp,BgSize_T_256x256,2,1);
        for(int bg:{0,1,4,5}) {bgSetScroll(bg,0,0);bgSetPriority(bg,bg%4==1 ? 0 : 1);}
        for(unsigned i=0;i<16;++i) {BG_PALETTE[i]=colors_[i];BG_PALETTE_SUB[i]=colors_[i];}
        const u16 ink[]={white,green,red,gray};
        for(unsigned i=0;i<4;++i) {BG_PALETTE[33+i]=ink[i];BG_PALETTE_SUB[33+i]=ink[i];}
        DC_FlushRange(background_,staged_offset+2*staged_stride-background_offset);
        dmaCopyHalfWords(3,background_,BG_BMP_RAM(4),256*192);
        dmaCopyHalfWords(3,background_+256*192,BG_BMP_RAM_SUB(4),256*192);
        for(bool sub:{false,true}) {
            dmaCopyHalfWords(3,maps(sub),sub ? BG_BMP_RAM_SUB(0) : BG_BMP_RAM(0),6144);
            dmaCopyHalfWords(3,tiles(sub),sub ? BG_BMP_RAM_SUB(1) : BG_BMP_RAM(1),tile_limit_[sub]*32);
        }
        staged_=false;REG_MASTER_BRIGHT=fade_in ? 0x8010 : 0;
        REG_MASTER_BRIGHT_SUB=REG_MASTER_BRIGHT;bgUpdate();
        if(fade_in) fade(false);else rearm();
    }
    void navigation(rank_t difficulty) {
        using namespace score_text;
        if(difficulty>RANK_EASY) {const auto previous=ranks[difficulty-1];wide((112-previous.length*16)/2,364,previous,red);}
        ascii(112,364,"EXIT");
        if(difficulty<RANK_LUNATIC) {const auto next=ranks[difficulty+1];wide(144+(112-next.length*16)/2,364,next,red);}
    }
    void charset_tab(const ScoreNameEditor &editor,unsigned page) {
        const char *tabs[]={"abc","ABC","123/SYM"};
        const bool selected=editor.tabs && editor.tab==page;
        const u16 color=selected ? green : editor.page==page ? white : gray;
        ascii(8+page*80+(80-int(std::strlen(tabs[page]))*8)/2,264,tabs[page],color);
        if(selected) for(unsigned x=8+page*80;x<80+page*80;++x) pixel(x,280,green);
    }
    void keyboard_key(const ScoreNameEditor &editor,unsigned key) {
        if(key>=editor.count()) return;
        const int x=8+(key%8)*30,y=288+(key/8)*24;
        const bool selected=!editor.tabs && key==editor.key;
        const u16 color=selected ? green : white,c=editor.character(key);
        if(c==0x2121) ascii(x+7,y+3,"SP",color);
        else if(c==0xfffe) ascii(x+3,y+3,"DEL",color);
        else glyph(x+7,y+3,c==0xffff ? 0x3d2a : c,color);
        if(selected) for(int col=2;col<28;++col) pixel(x+col,y+21,green);
    }
    void update_editor(const ScoreNameEditor &before,const ScoreNameEditor &after,int place) {
        const unsigned old_cursor=before.cursor<8 ? before.cursor : 7,new_cursor=after.cursor<8 ? after.cursor : 7;
        for(unsigned i=0;i<8;++i) {
            const bool changed=before.name[i]!=after.name[i];
            if(changed || (old_cursor!=new_cursor && (i==old_cursor || i==new_cursor))) {
                erase(112+i*16,216,16,16);glyph(112+i*16,216,after.name[i],green);
                if(i==new_cursor) for(unsigned x=112+i*16;x<128+i*16;++x) pixel(x,231,green);
            }
            if(changed) {const int y=32+(place%5)*32;erase(32+i*16,y,16,16);glyph(32+i*16,y,after.name[i],green);}
        }
        for(unsigned page=0;page<3;++page) {
            const auto color=[page](const ScoreNameEditor &e) {return e.tabs && e.tab==page ? green : e.page==page ? white : gray;};
            const bool old_selected=before.tabs && before.tab==page,new_selected=after.tabs && after.tab==page;
            if(color(before)!=color(after) || old_selected!=new_selected) {
                erase(8+page*80,264,80,18);charset_tab(after,page);
            }
        }
        if(before.page!=after.page) {
            erase(8,288,240,96);
            for(unsigned key=0;key<after.count();++key) keyboard_key(after,key);
        } else if(before.key!=after.key || before.tabs!=after.tabs) {
            const unsigned keys[]={before.key,after.key};
            for(unsigned i=0;i<2;++i) {
                const auto key=keys[i];if(i && key==keys[0]) continue;
                if((!before.tabs && key==before.key)!=(!after.tabs && key==after.key)) {
                    erase(8+(key%8)*30,288+(key/8)*24,30,24);keyboard_key(after,key);
                }
            }
        }
    }
    void table_content(rank_t difficulty,int highlight,const ScoreNameEditor *editor=nullptr,const ScoreEntry *pending=nullptr,bool nav=true) {
        using namespace score_text;
        wide(8,0,Heading);const auto rank=ranks[difficulty];wide(248-rank.length*16,0,rank,red);
        wide(8,16,Place);wide(32,16,Name);wide(216,16,Score);
        if(const char *status=score_store_status()) ascii(96,16,status,gray);
        const auto &entries=score_book().entries[difficulty];
        const unsigned start=editor ? unsigned(highlight/5)*5 : 0;
        for(unsigned i=0;i<(editor ? 5u : 10u);++i) {
            const unsigned index=start+i;
            ScoreEntry entry=entries[index];
            if(editor && pending) {
                if(int(index)==highlight) {entry=*pending;std::memcpy(entry.name,editor->name,sizeof(entry.name));}
                else if(int(index)>highlight) entry=entries[index-1];
            }
            record(i<5 ? 32+i*32 : 192+(i-5)*32,index,entry,int(index)==highlight);
        }
        if(editor) {
            wide(8,216,Register,green);
            for(unsigned i=0;i<8;++i) glyph(112+i*16,216,editor->name[i],green);
            const unsigned cursor=editor->cursor<8 ? editor->cursor : 7;
            for(unsigned x=112+cursor*16;x<128+cursor*16;++x) pixel(x,231,green);
            char place[4];std::snprintf(place,sizeof(place),"%02u",unsigned(highlight+1));ascii(8,240,place,gray);
            wide(32,240,places[highlight],gray);if(pending) progress(240,*pending,gray);
            for(unsigned page=0;page<3;++page) charset_tab(*editor,page);
            for(unsigned key=0;key<editor->count();++key) keyboard_key(*editor,key);
        } else if(nav) navigation(difficulty);
    }
    void table(rank_t difficulty,int highlight,const ScoreNameEditor *editor=nullptr,const ScoreEntry *pending=nullptr) {
        restore();table_content(difficulty,highlight,editor,pending);
    }
    void slide(rank_t from,rank_t to,int highlight) {
        const int start=page_x_,direction=to>from ? 1 : -1;
        page_x_=256-page_x_;
        restore_page(page_x_);table_content(to,highlight,nullptr,nullptr,false);
        if(!good()) return;
        for(int step=1;step<=40;++step) {
            frame();
            if(step==1) {clear_footer();ascii(112,364,"EXIT");}
            const int distance=256*step/40; // linear speed; integer rounding only
            const int scroll=(start+direction*distance+512)%512;
            bgSetScroll(0,scroll,0);bgSetScroll(4,scroll,0);bgUpdate();
            if(step==40) navigation(to);
        }
        consume();
    }
    void warning() {
        if(!score_store_warning_pending() || !score_store_warning()[0]) return;
        restore();ascii(72,208,"SCORE STORAGE",red);
        const char *message=score_store_warning();int x=8,y=240;
        for(const char *p=message;*p;) {
            unsigned length=0;while(p[length] && p[length]!=' ') ++length;
            if(x+int(length)*8>248) {x=8;y+=16;}
            for(unsigned i=0;i<length;++i) {char letter[]={*p++,0};ascii(x,y,letter);x+=8;}
            if(*p==' ') {++p;x+=8;}
        }
        ascii(120,352,"OK",green);rearm();
        while(!(frame()&(KEY_A|KEY_B|KEY_START|KEY_TOUCH))) {}
        score_store_ack_warning();consume();
    }
    void continue_menu(bool yes) {
        using namespace score_text;
        page_x_=0;if(!staged_) {bgSetScroll(0,0,0);bgSetScroll(4,0,0);bgUpdate();}
        restore();centered(64,GameOver);
        if(const char *status=score_store_status()) ascii((256-int(std::strlen(status))*8)/2,96,status,gray);
        centered(224,Continue);centered(256,Yes,yes ? green : gray);centered(288,No,yes ? gray : green);
    }
    void continue_selection(bool yes) {
        erase(104,256,48,16);erase(112,288,32,16);
        centered(256,score_text::Yes,yes ? green : gray);centered(288,score_text::No,yes ? gray : green);
    }
};

ScoreScreenResult score_table(ScoreView &view,rank_t difficulty,const ScoreEntry *entry,bool return_after_entry=false,bool fade_in=true) {
    const int entered=entry ? score_book().place(difficulty,entry->score) : -1;
    const rank_t run_difficulty=difficulty;
    ScoreNameEditor editor;bool editing=entered>=0;
    view.table(difficulty,entered,editing ? &editor : nullptr,entry);
    if(!view.good()) {music_stop();return ScoreScreenResult::Error;}
    view.show(fade_in);
    if(score_store_warning_pending()) {view.warning();view.table(difficulty,entered,editing ? &editor : nullptr,entry);}
    while(true) {
        const unsigned down=view.frame();if(!down) continue;
        bool finished=false;
        touchPosition touch{};if(down&KEY_TOUCH) touchRead(&touch);
        if(editing) {
            const auto before=editor;
            if(down&KEY_L) editor.change_page(-1);
            if(down&(KEY_R|KEY_SELECT)) editor.change_page(1);
            if(down&KEY_UP) editor.move(0,-1);
            if(down&KEY_DOWN) editor.move(0,1);
            if(down&KEY_LEFT) editor.move(-1,0);
            if(down&KEY_RIGHT) editor.move(1,0);
            if(down&KEY_X && editor.cursor) --editor.cursor;
            if(down&KEY_Y && editor.cursor<7) ++editor.cursor;
            if(down&KEY_B) editor.backspace();
            if(down&KEY_A) finished=editor.activate();
            if(down&KEY_START) finished=true;
            if(down&KEY_TOUCH) {
                if(touch.py>=24 && touch.py<40 && touch.px>=112 && touch.px<240) editor.cursor=(touch.px-112)/16;
                else if(touch.py>=72 && touch.py<88 && touch.px>=8 && touch.px<248) {
                    editor.tabs=true;editor.tab=editor.page=(touch.px-8)/80;if(editor.key>=editor.count()) editor.key=editor.count()-1;
                } else {
                    const int hit=editor.hit(touch.px,touch.py);
                    if(hit>=0) {editor.tabs=false;editor.key=unsigned(hit);finished=editor.activate();}
                }
            }
            if(finished) {
                ScoreEntry saved=*entry;std::memcpy(saved.name,editor.name,sizeof(saved.name));
                score_book().insert(difficulty,saved);score_store_save();editing=false;view.consume();
                if(score_store_warning_pending()) view.warning();
                if(return_after_entry) return ScoreScreenResult::Done;
                view.table(difficulty,entered);
            } else view.update_editor(before,editor,entered);
        } else {
            if(down&(KEY_B|KEY_START)) break;
            int direction=(down&KEY_R ? 1 : 0)-(down&KEY_L ? 1 : 0);
            if(down&KEY_TOUCH) {
                if(touch.py>=168) {if(touch.px<112) direction=-1;else if(touch.px>=144) direction=1;else break;}
            }
            const int next=int(difficulty)+direction;
            if(direction && next>=RANK_EASY && next<=RANK_LUNATIC) {
                const auto target=rank_t(next);
                view.slide(difficulty,target,target==run_difficulty ? entered : -1);difficulty=target;
            }
        }
        if(!view.good()) {music_stop();return ScoreScreenResult::Error;}
        view.consume();
    }
    return ScoreScreenResult::Done;
}
ContinueResult continue_prompt(ScoreView &view,bool initial) {
    bool yes=true;view.continue_menu(yes);
    if(!view.good()) {music_stop();return ContinueResult::Error;}
    if(initial) view.show();else view.rearm();
    while(true) {
        const unsigned down=view.frame();if(!down) continue;
        const bool previous=yes;
        bool confirmed=false;
        if(down&KEY_B) {yes=false;confirmed=true;}
        if(down&(KEY_A|KEY_START)) confirmed=true;
        if(down&(KEY_UP|KEY_LEFT)) yes=true;
        if(down&(KEY_DOWN|KEY_RIGHT)) yes=false;
        if(down&KEY_TOUCH) {
            touchPosition touch;touchRead(&touch);
            if(touch.px>=64 && touch.px<192 && touch.py>=60 && touch.py<120) {yes=touch.py<88;confirmed=true;}
        }
        if(yes!=previous) view.continue_selection(yes);
        if(confirmed) {
            // Present the chosen green label before the controller changes
            // screens, including one-touch No and held-stylus confirmation.
            for(unsigned i=0;i<6;++i) view.frame();
            view.consume();return yes ? ContinueResult::Retry : ContinueResult::Title;
        }
        view.consume();
        if(!view.good()) {music_stop();return ContinueResult::Error;}
    }
}
bool valid_score(rank_t difficulty,const ScoreEntry *entry) {
    return unsigned(difficulty)<4 && (!entry || score_entry_valid(*entry));
}
}

ScoreScreenResult score_screen_run(rank_t difficulty,const ScoreEntry *entry,bool game_over,ScoreEntrance entrance) {
    error[0]=0;
    if(!valid_score(difficulty,entry)) {fail("Invalid score entry");return ScoreScreenResult::Error;}
    ScoreView view;
    if(!view.begin(game_over)) {music_stop();return ScoreScreenResult::Error;}
    const auto result=score_table(view,difficulty,entry,false,entrance==ScoreEntrance::FadeIn);
    if(result==ScoreScreenResult::Done) view.fade(true);
    return result;
}
ContinueResult score_gameover_run(rank_t difficulty,const ScoreEntry &entry) {
    error[0]=0;
    if(!valid_score(difficulty,&entry)) {fail("Invalid score entry");return ContinueResult::Error;}
    ScoreView view;
    if(!view.begin(true)) {music_stop();return ContinueResult::Error;}
    if(score_table(view,difficulty,&entry,true)==ScoreScreenResult::Error) return ContinueResult::Error;
    const auto result=continue_prompt(view,false);
    if(result!=ContinueResult::Error) view.fade(true);
    return result;
}
ContinueResult score_continue_run() {
    error[0]=0;ScoreView view;
    if(!view.begin(true)) {music_stop();return ContinueResult::Error;}
    const auto result=continue_prompt(view,true);
    if(result!=ContinueResult::Error) view.fade(true);
    return result;
}
const char *score_screen_error() {return error;}
