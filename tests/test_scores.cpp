// Score behavior and native-font rendering; included by the application harness.
#include <filesystem>
#include <string>
#include <climits>
#include "fonts/ScoreText.h"

enum class ScoreIoFault {None,ShortWrite,Flush,Close,Readback};
static ScoreIoFault score_io_fault=ScoreIoFault::None;
extern "C" size_t __real_fwrite(const void*,size_t,size_t,FILE*);
extern "C" int __real_fflush(FILE*);
extern "C" int __real_fclose(FILE*);
extern "C" size_t __wrap_fwrite(const void *data,size_t size,size_t count,FILE *file) {
    if(score_io_fault==ScoreIoFault::ShortWrite) {
        score_io_fault=ScoreIoFault::None;return __real_fwrite(data,size,count ? count-1 : 0,file);
    }
    if(score_io_fault==ScoreIoFault::Readback) {score_io_fault=ScoreIoFault::None;test_file_read_limit=0;}
    return __real_fwrite(data,size,count,file);
}
extern "C" int __wrap_fflush(FILE *file) {
    const int result=__real_fflush(file);
    if(score_io_fault==ScoreIoFault::Flush) {score_io_fault=ScoreIoFault::None;errno=EIO;return EOF;}
    return result;
}
extern "C" int __wrap_fclose(FILE *file) {
    const int result=__real_fclose(file);
    if(score_io_fault==ScoreIoFault::Close) {score_io_fault=ScoreIoFault::None;errno=EIO;return EOF;}
    return result;
}

namespace {
constexpr u16 score_green=0x8000|14|(31<<5)|(14<<10);
u16 score_text_pixel(bool sub,int x,int y) {
    const auto *vram=sub ? BG_BMP_RAM_SUB(0) : BG_BMP_RAM(0);
    const auto *palette=sub ? BG_PALETTE_SUB : BG_PALETTE;
    u16 result=0;
    // Compose the scrolling transparent body, then the fixed footer, using
    // the actual DS tilemap/4bpp/palette data rather than a renderer shortcut.
    for(int layer:{sub ? 4 : 0,sub ? 5 : 1}) {
        const auto &text=test_bgs[layer];if(!text.visible) continue;
        const int width=text.size==BgSize_T_512x256 ? 512 : 256;
        const unsigned sx=(x+text.x)%width,sy=(y+text.y)%256;
        const u16 entry=vram[text.map*1024+(sx/256)*1024+(sy/8)*32+(sx%256)/8];
        const unsigned tx=(entry&0x400) ? 7-sx%8 : sx%8,ty=(entry&0x800) ? 7-sy%8 : sy%8;
        const auto *data=reinterpret_cast<const u8*>(vram+text.tile*8192);
        const unsigned ink=(data[(entry&1023)*32+ty*4+tx/2]>>((tx%2)*4))&15;
        if(ink) result=0x8000|palette[(entry>>12)*16+ink];
    }
    return result;
}
bool score_ink(const u16 *screen,int x,int y,int width,int height,u16 ink) {
    for(int row=y;row<y+height;++row) for(int col=x;col<x+width;++col)
        if(score_text_pixel(screen==BG_BMP_RAM_SUB(0),col,row)==ink) return true;
    return false;
}
// Screen-aware bounded driver for real final-hit/ending handoffs. START saves
// a registration, B exits browsing, then a fresh input answers Continue.
struct ScoreAutoInput {
    static inline unsigned ticks;
    static bool active() {return test_bgs[3].visible && test_bgs[7].visible && test_bgs[0].visible && test_bgs[4].visible &&
        !test_bgs[2].visible && !test_bgs[6].visible && test_bgs[3].type==BgType_Bmp8 && test_bgs[7].type==BgType_Bmp8 &&
        test_bgs[3].size==BgSize_B8_256x256 && test_bgs[7].size==BgSize_B8_256x256;}
    static bool visible() {return active() && !REG_MASTER_BRIGHT && !REG_MASTER_BRIGHT_SUB;}
    static bool settled() {return visible() && !(test_bgs[0].x%256) && !(test_bgs[4].x%256);}
    static bool tick(bool no=false) {
        test_keys_down=test_keys_held=0;
        if(!visible()) return false;
        assert(++ticks<1000);
        if(ticks%3) return false;
        const bool editing=score_ink(BG_BMP_RAM_SUB(0),8,24,16,8,score_green);
        const bool table=score_ink(BG_BMP_RAM(0),8,0,80,16,0xffff);
        assert(!score_store_warning_pending()); // production fallback is nonmodal
        test_keys_down=test_keys_held=editing ? KEY_START : table ? KEY_B : no ? KEY_B : KEY_START;
        return !editing && !table;
    }
};

std::vector<uint8_t> score_bytes(const std::string &path) {
    std::ifstream in(path,std::ios::binary);return std::vector<uint8_t>((std::istreambuf_iterator<char>(in)),{});
}
void score_write(const std::string &path,const std::vector<uint8_t> &bytes) {
    std::ofstream out(path,std::ios::binary);out.write(reinterpret_cast<const char*>(bytes.data()),bytes.size());assert(out.good());
}
ScoreEntry score_test_entry(uint32_t points=123456) {
    ScoreEntry e;e.score=points;e.stage=20;e.route=ScoreRoute::Makai;e.cleared=true;
    for(auto &c:e.name) c=0x2341;
    return e;
}
struct ScoreUiScript {
    static inline std::vector<TitlePress> input;
    static inline size_t position;
    static inline unsigned ticks;
    static inline void (*inspect)()=nullptr;
    static void tick() {
        test_keys_down=test_keys_held=0;
        if(!ScoreAutoInput::settled()) return;
        assert(++ticks<200);
        if(ticks%3) return;
        if(position==input.size()) return; // an exit fade may observe one last fully lit frame
        if(!position && inspect) inspect();
        const auto &press=input[position++];test_keys_down=test_keys_held=press.keys;test_touch={u16(press.x),u16(press.y)};
    }
    static void prepare(std::initializer_list<TitlePress> presses) {input=presses;position=ticks=0;test_vblank_hook=tick;}
    static void finished() {assert(position==input.size());inspect=nullptr;test_vblank_hook=nullptr;test_keys_down=test_keys_held=0;test_touch={};}
};

// Check semantic regions and colors, not reconstructed font/artwork frames.
// Reading only the text layers also avoids imposing palette rules on HDI art.
struct ScoreRegions {
    static void table(rank_t rank,int selected=-1,const ScoreEntry *pending=nullptr) {
        assert(score_ink(BG_BMP_RAM(0),8,0,80,16,0xffff));
        assert(score_ink(BG_BMP_RAM(0),248-score_text::ranks[rank].length*16,0,score_text::ranks[rank].length*16,16,0x801f));
        if(score_store_status()) assert(score_ink(BG_BMP_RAM(0),96,16,96,16,0xc210));
        const unsigned start=pending ? unsigned(selected/5)*5 : 0,count=pending ? 5 : 10;
        for(unsigned i=0;i<count;++i) {
            const unsigned index=start+i;
            const int y=i<5 ? 32+i*32 : 192+(i-5)*32;
            const auto *screen=y>=192 ? BG_BMP_RAM_SUB(0) : BG_BMP_RAM(0);
            const u16 color=int(index)==selected ? score_green : 0xffff;
            assert(score_ink(screen,8,y%192,16,16,color)); // row number
            assert(score_ink(screen,168,y%192,80,16,color)); // points
            assert(score_ink(screen,208,y%192+16,48,16,color)); // stage/route
            assert(score_ink(screen,8,y%192,240,32,score_green)==(int(index)==selected));
        }
        if(pending) {
            assert(score_ink(BG_BMP_RAM_SUB(0),8,24,96,16,score_green));
            assert(score_ink(BG_BMP_RAM_SUB(0),112,39,16,1,score_green));
        } else {
            assert(score_ink(BG_BMP_RAM_SUB(0),112,172,32,16,0xffff));
            assert(score_ink(BG_BMP_RAM_SUB(0),0,172,112,16,0x801f)==(rank>RANK_EASY));
            assert(score_ink(BG_BMP_RAM_SUB(0),144,172,112,16,0x801f)==(rank<RANK_LUNATIC));
        }
    }
};

struct ScoreNavigationProbe {
    struct Step {u16 keys;int x,y,next;};
    static inline constexpr Step actions[]={
        {KEY_UP,0,0,1},{KEY_DOWN,0,0,1},{KEY_TOUCH,120,80,1}, // rows are inert
        {KEY_L,0,0,0},{KEY_L,0,0,0},{KEY_TOUCH,8,176,0}, // Easy cannot wrap
        {KEY_R,0,0,1},{KEY_TOUCH,240,176,2},{KEY_R,0,0,3},
        {KEY_R,0,0,3},{KEY_TOUCH,240,176,3}, // Lunatic cannot wrap
        {KEY_L,0,0,2},{KEY_TOUCH,8,176,1},{KEY_TOUCH,8,176,0},{KEY_START,0,0,0}
    };
    static inline unsigned ticks,idle,step,transitions,middle,elapsed;
    static inline int current,next,start,direction,highlight;
    static inline bool moving,watched,halfway;
    static inline size_t copies;
    static int highlighted(int difficulty) {return difficulty==RANK_NORMAL ? highlight : -1;}
    static void prepare(int row=-1) {
        ticks=idle=step=transitions=middle=0;
        current=RANK_NORMAL;highlight=row;moving=watched=halfway=false;test_vblank_hook=tick;
    }
    static void tick() {
        test_keys_down=test_keys_held=0;if(!ScoreAutoInput::visible()) return;
        if(step==std::size(actions) && !moving) return;
        assert(++ticks<700);
        // Drive registration first when this is a just-finished run.
        assert(!score_store_warning_pending());
        const bool editing=score_ink(BG_BMP_RAM_SUB(0),8,24,16,8,score_green);
        if(editing) {
            if(ticks%3==0) test_keys_down=test_keys_held=KEY_START;
            return;
        }
        assert(test_bgs[0].x==test_bgs[4].x && test_bgs[0].y==0 && test_bgs[4].y==0);
        for(int bg:{3,7}) assert(test_bgs[bg].x==0 && test_bgs[bg].y==0 && !test_bgs[bg].wrap && test_bgs[bg].sx==256);
        assert(test_bgs[1].x==0 && test_bgs[5].x==0); // stationary footer
        if(moving) {
            if(!watched) {copies=test_dma_copy_bytes;watched=true;}
            assert(test_dma_copy_bytes==copies); // no full-frame uploads during the slide
            const int distance=(direction*(test_bgs[0].x-start)+512)%512;
            assert(elapsed<=40 && distance==int(256*elapsed/40));++elapsed;
            if(distance>0 && distance<256) {
                ++middle;halfway|=distance==128;
                assert(score_ink(BG_BMP_RAM_SUB(0),112,172,32,16,0xffff));
                assert(!score_ink(BG_BMP_RAM_SUB(0),0,172,112,16,0x801f));
                assert(!score_ink(BG_BMP_RAM_SUB(0),144,172,112,16,0x801f));
            }
            if(distance!=256) return;
            assert(middle==39 && elapsed==41 && halfway);moving=false;current=next;++transitions;
        }
        if(++idle%3) return;
        ScoreRegions::table(rank_t(current),highlighted(current));
        assert(step<std::size(actions));const auto action=actions[step++];
        if(action.next!=current) {
            next=action.next;
            start=test_bgs[0].x;direction=next>current ? 1 : -1;
            elapsed=middle=0;halfway=watched=false;moving=true;
        }
        test_touch={u16(action.x),u16(action.y)};test_keys_down=test_keys_held=action.keys;
    }
    static void finished() {
        assert(step==std::size(actions) && transitions==7 && !moving);
        test_vblank_hook=nullptr;test_keys_down=test_keys_held=0;test_touch={};
    }
};
}

static void score_model_and_storage()
{
    ScoreBook book;book.defaults();
    for(int difficulty=0;difficulty<4;++difficulty) {
        auto rank=rank_t(difficulty);
        assert(book.place(rank,99)==-1 && book.place(rank,100)==9 && book.place(rank,1000)==0);
        for(int row=0;row<10;++row) {
            const auto &e=book.entries[difficulty][row];
            assert(e.score==unsigned(1000-row*100) && e.stage==10-row && !e.cleared && e.route==ScoreRoute::None);
            assert(!std::memcmp(e.name,score_default_name,sizeof(e.name)));
        }
        auto e=score_test_entry(1000);assert(book.insert(rank,e));
        assert(book.entries[difficulty][0].cleared && book.entries[difficulty][1].score==1000);
        assert(!book.insert(rank,score_test_entry(0)));
    }
    assert(book.place(rank_t(4),1000)==-1 && !book.insert(rank_t(-1),score_test_entry()));
    for(auto c:score_symbols) assert(score_name_char(c) && font16x16_find(c));
    ScoreNameEditor editor;
    for(unsigned page=0;page<3;++page) {
        editor.page=page;
        for(unsigned key=0;key<editor.count();++key) {
            editor.key=key;
            for(auto direction:{-1,1}) {editor.move(direction,0);assert(editor.key<editor.count());editor.key=key;
                editor.move(0,direction);assert(editor.key<editor.count());editor.key=key;}
            const auto c=editor.character(key);
            if(c<0xfffe) assert(score_name_char(c) && font16x16_find(c));
        }
    }
    editor=ScoreNameEditor{};
    for(int i=0;i<8;++i) {editor.key=i;assert(!editor.activate());}
    assert(editor.cursor==8 && editor.key==28 && editor.activate());
    editor.backspace();assert(editor.cursor==7 && editor.name[7]==0x2121 && editor.name[6]==0x2367);
    editor.cursor=3;editor.backspace();assert(editor.cursor==2 && editor.name[2]==0x2121);
    editor.change_page(-1);assert(editor.page==2);editor.change_page(1);assert(editor.page==0);
    assert(editor.hit(8,96)==0 && editor.hit(247,191)==-1 && editor.hit(248,96)==-1 && editor.hit(8,95)==-1);

    uint8_t encoded[score_file_size];score_encode(book,UINT32_MAX,encoded);
    ScoreBook decoded;uint32_t gen=0;assert(score_decode(encoded,sizeof(encoded),decoded,gen) && gen==UINT32_MAX);
    uint8_t roundtrip[score_file_size];score_encode(decoded,gen,roundtrip);assert(!std::memcmp(encoded,roundtrip,sizeof(encoded)));
    for(unsigned i=0;i<score_file_size;++i) {encoded[i]^=1;assert(!score_decode(encoded,sizeof(encoded),decoded,gen));encoded[i]^=1;}
    for(unsigned length=0;length<score_file_size;++length) assert(!score_decode(encoded,length,decoded,gen));
    assert(!score_decode(nullptr,score_file_size,decoded,gen));
    auto invalid=[&](unsigned offset,uint8_t value) {
        const auto before=encoded[offset];encoded[offset]=value;score_put32(encoded+20,score_crc(encoded));
        assert(!score_decode(encoded,sizeof(encoded),decoded,gen));encoded[offset]=before;score_put32(encoded+20,score_crc(encoded));
    };
    invalid(8,2);invalid(24+4,0);invalid(24+20,0);invalid(24+21,4);invalid(24+22,2);invalid(24+23,1);

    namespace fs=std::filesystem;
    char directory[]="score-fixtures-XXXXXX";assert(mkdtemp(directory));
    const std::string root=directory,rom=root+"/game.nds",s0=rom+".scores0",s1=rom+".scores1";
    const std::vector<uint8_t> sentinel={'N','D','S','!'};score_write(rom,sentinel);
    score_write(s0,{1});score_write(s1,{2}); // ignored legacy sidecars, not a legacy backend test
    // The production raw-image backend uses the very same journal as EEPROM.
    // Loading blank storage is read-only; legacy sidecars are not migrated.
    const auto image=root+"/scores.sav";
    score_store_open_image(image.c_str());assert(!score_store_stubbed() && !score_store_status());
    assert(!fs::exists(image) && !score_store_warning_pending());
    assert(score_book().insert(RANK_NORMAL,score_test_entry(2234)) && score_store_save());
    auto raw=score_bytes(image);assert(raw.size()==8192 && score_decode(raw.data(),score_file_size,decoded,gen) && gen==1);
    assert(decoded.entries[RANK_NORMAL][0].score==2234);
    score_store_open_image(image.c_str());assert(score_book().entries[RANK_NORMAL][0].score==2234);
    assert(score_bytes(image)==raw && !score_store_warning_pending());
    assert(score_book().insert(RANK_HARD,score_test_entry(3468)) && score_store_save());
    raw=score_bytes(image);raw[2048+40]^=1;score_write(image,raw);
    score_store_open_image(image.c_str());assert(!score_store_stubbed() && !score_store_warning_pending());
    assert(!std::strcmp(score_store_status(),"RECOVERED") && score_book().entries[RANK_HARD][0].score==1000);
    assert(score_book().insert(RANK_LUNATIC,score_test_entry(4702)) && score_store_save());
    const auto recovered=score_bytes(image);
    assert(std::equal(raw.begin()+2048,raw.begin()+4096,recovered.begin()+2048));
    assert(score_decode(recovered.data()+4096,score_file_size,decoded,gen) && gen==2 && decoded.entries[RANK_LUNATIC][0].score==4702);
    assert(!score_store_status());
    for(auto fault:{ScoreIoFault::ShortWrite,ScoreIoFault::Flush,ScoreIoFault::Close,ScoreIoFault::Readback}) {
        const auto file=root+"/raw-failure"+std::to_string(int(fault))+".sav";
        score_store_open_image(file.c_str());assert(score_store_save());const auto previous=score_bytes(file);
        assert(score_book().insert(RANK_EASY,score_test_entry(8888)));
        score_io_fault=fault;assert(!score_store_save() && score_io_fault==ScoreIoFault::None);
        assert(score_store_stubbed() && !score_store_warning_pending() && !std::strcmp(score_store_status(),"RAM ONLY"));
        assert(score_book().entries[0][0].score==8888);
        test_file_read_limit=size_t(-1);const auto failed=score_bytes(file);
        assert(std::equal(previous.begin(),previous.begin()+2048,failed.begin()));
        const auto unchanged=failed;assert(!score_store_save() && score_bytes(file)==unchanged); // no blind retry
        score_store_open_image(file.c_str());assert(!score_store_stubbed());
    }
    // Invalid-size/all-corrupt files, directories and linked ROMs are preserved.
    for(const auto &bytes:{std::vector<uint8_t>{1,2,3},std::vector<uint8_t>(8192,0)}) {
        const auto file=root+"/damaged.sav";score_write(file,bytes);score_store_open_image(file.c_str());
        assert(score_store_stubbed() && !score_store_save() && score_bytes(file)==bytes && !score_store_warning_pending());
    }
    const auto link=root+"/linked.sav";fs::create_symlink("game.nds",link);
    score_store_open_image(link.c_str());assert(score_store_stubbed() && !score_store_save() && score_bytes(rom)==sentinel);
    fs::remove(link);fs::create_hard_link(rom,link);score_store_open_image(link.c_str());assert(score_store_stubbed() && !score_store_save());
    fs::create_directory(root+"/folder.sav");score_store_open_image((root+"/folder.sav").c_str());assert(score_store_stubbed());
    const auto appeared=root+"/appeared.sav";score_store_open_image(appeared.c_str());score_write(appeared,std::vector<uint8_t>(8192,0));
    assert(!score_store_save() && score_bytes(appeared)==std::vector<uint8_t>(8192,0));
    score_store_open_image((root+"/missing/scores.sav").c_str());assert(!score_store_save() && score_store_stubbed());
    const auto wrap=root+"/wrap.sav";
    std::vector<uint8_t> wrapping(8192,0xff);ScoreBook old_book;old_book.defaults();
    score_encode(old_book,UINT32_MAX,wrapping.data());score_write(wrap,wrapping);
    score_store_open_image(wrap.c_str());
    assert(score_book().insert(RANK_HARD,score_test_entry(9999)) && score_store_save());
    score_store_open_image(wrap.c_str());assert(score_book().entries[RANK_HARD][0].score==9999);
    assert(score_bytes(rom)==sentinel && score_bytes(s0)==std::vector<uint8_t>({1}) && score_bytes(s1)==std::vector<uint8_t>({2}));
    score_store_init(nullptr);
    fs::remove_all(root); // only this test's uniquely-created fixture directory
    std::puts("Scores: seeds/all ranks/ties/keyboard, bounded production image, journal/wrap recovery, partial/flush/close/readback failures, corrupt preservation, nonmodal RAM fallback and ROM/link safety passed");
}

static void score_screens()
{
    start_new_game();video_stage_fade_out(REG_MASTER_BRIGHT,REG_MASTER_BRIGHT_SUB);release_scene_renderers();
    const auto heap=test_heap_bytes,blocks=test_heap_count,objects=test_obj_count,used=test_obj_used;
    const auto random=irand_state();const auto clock=frame,speed=pellet_speed_frame;
    score_store_init(nullptr);
    static unsigned ticks,step;
    ticks=step=0;
    const auto attempts=test_heap_attempts,obj_attempts=test_obj_attempts;
    test_heap_fail_after=0;
    title_track_calls.clear();title_track_trace=true;
    ScoreNavigationProbe::prepare();
    assert(score_screen_run(RANK_NORMAL)==ScoreScreenResult::Done);ScoreNavigationProbe::finished();
    assert(title_track_calls==std::vector<NativeTrackId>({NATIVE_ST7}));
    auto entered=score_test_entry(550);
    assert(music_set_enabled(false));
    ScoreUiScript::prepare({KEY_A,KEY_RIGHT,KEY_A,KEY_B,KEY_R,KEY_A,KEY_L,KEY_X,
        {KEY_TOUCH,168,28},{KEY_TOUCH,200,76},{KEY_TOUCH,16,100},
        {KEY_TOUCH,76,148},{KEY_TOUCH,136,172},{KEY_TOUCH,166,172},{KEY_TOUCH,196,172},
        KEY_A,{KEY_TOUCH,128,176}});
    ScoreUiScript::inspect=[]() {const auto entry=score_test_entry(550);ScoreRegions::table(RANK_NORMAL,5,&entry);};
    assert(score_screen_run(RANK_NORMAL,&entered)==ScoreScreenResult::Done);
    ScoreUiScript::finished();
    const auto &name=score_book().entries[RANK_NORMAL][5];
    const uint16_t expected_name[]={0x2361,0x2342,0x2121,0x212a,0x2330,0x2121,0x2121,0x2121};
    assert(name.score==550 && !std::memcmp(name.name,expected_name,sizeof(expected_name)) && !music_enabled_mock);
    assert(music_set_enabled(true));
    entered=score_test_entry();
    ScoreUiScript::prepare({KEY_A,KEY_A,KEY_A,KEY_A,KEY_A,KEY_A,KEY_A,KEY_A,
        KEY_B,KEY_R,KEY_UP,KEY_A,KEY_START,KEY_A,KEY_B});
    assert(score_screen_run(RANK_EASY,&entered)==ScoreScreenResult::Done);ScoreUiScript::finished();
    const auto &full=score_book().entries[RANK_EASY][0];
    for(unsigned i=0;i<7;++i) assert(full.name[i]==0x2361);
    assert(full.name[7]==0x2355); // eighth character can be deleted/replaced, not the seventh
    for(bool game_over:{true,false}) {
        entered=score_test_entry(game_over ? 450 : 350);
        const int place=score_book().place(RANK_NORMAL,entered.score);assert(place>=0);
        ScoreNavigationProbe::prepare(place);
        assert(score_screen_run(RANK_NORMAL,&entered,game_over)==ScoreScreenResult::Done);
        ScoreNavigationProbe::finished();
    }
    // Stress both live text pages with eight fullwidth letters, ten-digit
    // values and the wider cleared-route annotation on every record. Repeated
    // transitions must reclaim hidden tiles without corrupting the live page.
    const auto saved_book=score_book();
    for(auto &table:score_book().entries) for(unsigned row=0;row<10;++row) {
        table[row]=score_test_entry(UINT32_MAX-row);
        for(auto &letter:table[row].name) letter=0x2357; // Ｗ fills all four glyph tiles
    }
    ScoreNavigationProbe::prepare();
    assert(score_screen_run(RANK_NORMAL)==ScoreScreenResult::Done);ScoreNavigationProbe::finished();
    score_book()=saved_book;
    // Game Over can register/ask Continue even when verdict artwork is missing.
    assert(std::rename("nitro:/verdict.bin","nitro:/verdict.score-hidden")==0);
    for(bool no:{false,true}) {
        ticks=step=0;
        test_vblank_hook=[]() {
            test_keys_down=test_keys_held=0;if(!ScoreAutoInput::visible()) return;
            assert(++ticks<12);
            if(ticks==1) {
                assert(score_ink(BG_BMP_RAM(0),56,64,144,16,0xffff));
                assert(score_ink(BG_BMP_RAM_SUB(0),56,32,144,16,0xffff));
                test_keys_held=KEY_A; // no fresh press: may not choose
            }
            if(ticks==4) {test_keys_down=test_keys_held=KEY_TOUCH;test_touch={128,u16(step ? 104 : 72)};}
        };
        step=no;
        assert(score_continue_run()==(no ? ContinueResult::Title : ContinueResult::Retry));
        test_vblank_hook=nullptr;test_keys_down=test_keys_held=0;
    }
    auto entry=score_test_entry();ScoreAutoInput::ticks=0;
    test_vblank_hook=[]() {ScoreAutoInput::tick();};
    assert(score_screen_run(RANK_HARD,&entry,true)==ScoreScreenResult::Done);
    test_vblank_hook=nullptr;test_keys_down=test_keys_held=0;
    assert(score_book().entries[RANK_HARD][0].score==entry.score && score_store_warning()[0]);
    assert(score_screen_run(RANK_NORMAL)==ScoreScreenResult::Error && score_screen_error()[0]);
    assert(std::rename("nitro:/verdict.score-hidden","nitro:/verdict.bin")==0);
    const auto portrait=score_bytes("nitro:/verdict.bin");
    for(unsigned failure=0;failure<5;++failure) {
        auto bad=portrait;
        if(failure==0) bad[0]='!';
        if(failure==1) bad[25]|=0x80;
        if(failure==2) bad.pop_back();
        if(failure==3) bad.push_back(0);
        score_write("nitro:/verdict.bin",bad);
        if(failure==4) test_file_read_limit=0;
        assert(score_screen_run(RANK_NORMAL)==ScoreScreenResult::Error && score_screen_error()[0] && !playing);
        assert(REG_MASTER_BRIGHT==0x8010 && REG_MASTER_BRIGHT_SUB==0x8010);
    }
    score_write("nitro:/verdict.bin",portrait);
    int owner;assert(scene_workspace_acquire(&owner));
    assert(score_screen_run(RANK_NORMAL)==ScoreScreenResult::Error);scene_workspace_release(&owner);
    assert(scene_workspace_acquire(&owner));scene_workspace_release(&owner);
    assert(score_screen_run(rank_t(4))==ScoreScreenResult::Error);
    assert(frame==clock && pellet_speed_frame==speed);
    const auto after=irand_state();assert(!std::memcmp(&random,&after,sizeof(random)));
    assert(test_heap_bytes==heap && test_heap_count==blocks && test_obj_count==objects && test_obj_used==used);
    assert(test_heap_attempts==attempts && test_obj_attempts==obj_attempts);test_heap_fail_after=-1;
    title_track_trace=false;music_stop();score_store_init(nullptr);
    assert(prepare_game_video());start_new_game();
    // SCORE from the real application returns to title without changing the
    // selected gameplay rank; selecting NEW GAME remains a separate action.
    static unsigned title_ticks,title_phase;
    title_ticks=title_phase=0;
    test_vblank_hook=[]() {
        test_keys_down=test_keys_held=0;
        if(title_phase==5) return;
        if(REG_MASTER_BRIGHT || REG_MASTER_BRIGHT_SUB) return;
        if(title_phase==4 && ScoreAutoInput::active()) return; // wait for the title, not the score exit fade
        if(ScoreAutoInput::visible() && !ScoreAutoInput::settled()) return;
        assert(++title_ticks<40);if(title_ticks%3) return;
        const unsigned keys[]={KEY_UP,KEY_A,KEY_R,KEY_B,KEY_A};
        assert(title_phase<5);test_keys_down=test_keys_held=keys[title_phase++];
    };
    const auto difficulty=title_settings.rank;
    assert(run_title_screen()==TitleAction::Start && title_phase==5 && rank==difficulty && title_settings.rank==difficulty);
    test_vblank_hook=nullptr;test_keys_down=test_keys_held=0;
    std::puts("Score screens: inert rows/recent-run highlight, bounded navigation, 40-frame linear text slides over stationary artwork/EXIT with hidden difficulty options, dense-page tile reuse, registration/Continue, ST7 and flat ownership passed");
}

static void score_difficulty_hi()
{
    const auto book=score_book();const auto difficulty=rank,tracked=hi_difficulty;
    const int old_hi=hiscore;int peaks[4];std::memcpy(peaks,difficulty_session_hi,sizeof(peaks));
    score_book().defaults();std::fill(std::begin(difficulty_session_hi),std::end(difficulty_session_hi),0);hiscore=0;
    for(unsigned r=0;r<4;++r) assert(score_book().insert(rank_t(r),score_test_entry(r==3 ? UINT32_MAX : (r+1)*10000)));
    for(unsigned r=0;r<4;++r) {
        rank=rank_t(r);select_difficulty_hi();assert(hiscore==(r==3 ? INT_MAX : int((r+1)*10000)));
        if(r<3) hiscore+=50;
    }
    for(unsigned r=0;r<4;++r) {rank=rank_t(r);select_difficulty_hi();assert(hiscore==(r==3 ? INT_MAX : int((r+1)*10000+50)));}
    score_book()=book;rank=difficulty;hi_difficulty=tracked;hiscore=old_hi;std::memcpy(difficulty_session_hi,peaks,sizeof(peaks));
    std::puts("Score HI: saved leaders/session peaks remain difficulty-specific; unsigned save scores clamp safely for the legacy HUD passed");
}
