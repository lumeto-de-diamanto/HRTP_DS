// Included by the real application harness. Expected ink comes from the selected
// font and portrait, not screenshots, vendor hashes or golden frames.
#include "fonts/VerdictText.h"

namespace {
struct VerdictProbe {
    static inline VerdictRun run;
    static inline int family;
    static inline unsigned frames,ready_frames,skip_at,wait_ready;
    static inline bool checked;
    static inline std::vector<u16> background,expected;
    static u16 pixel(int x,int y) {return (y<192 ? BG_BMP_RAM(0) : BG_BMP_RAM_SUB(0))[(y%192)*256+x];}
    static void prepare(const VerdictRun &input,int group=-1,unsigned skip=0,unsigned wait=0) {
        run=input;family=group;skip_at=skip;wait_ready=wait;
        frames=ready_frames=0;checked=false;
        std::ifstream file("nitro:/verdict.bin",std::ios::binary);
        std::vector<unsigned char> blob((std::istreambuf_iterator<char>(file)),{});
        assert(verdict_art_asset_valid(blob.data(),blob.size()));
        background.resize(256*384);
        for(unsigned i=0;i<background.size();++i) {
            const unsigned index=(blob[56+i/2]>>((i&1)*4))&15;
            background[i]=0x8000|blob[24+index*2]|(blob[25+index*2]<<8);
        }
    }
    static void wide(int x,int y,verdict_text::Text text,u16 color=0x7fff,bool heavy=false) {
        assert(x>=0 && x+int(text.length)*16<=256 && y>=0 && y%192<=176);
        for(unsigned i=0;i<text.length;++i) {
            const auto *rows=font16x16_find(text.jis[i]);assert(rows);
            assert(std::any_of(rows,rows+16,[](u16 bits) {return bits!=0;}));
            for(int row=0;row<16;++row) {
                const u16 bits=rows[row]|(heavy ? u16(rows[row]<<1) : 0);
                for(int col=0;col<16;++col) if(bits&(0x8000>>col)) expected[(y+row)*256+x+i*16+col]=0x8000|color;
            }
        }
    }
    static void ascii(int x,int y,const char *text) {
        assert(x>=0 && x+std::strlen(text)*8<=256);
        for(unsigned i=0;text[i];++i) for(int row=0;row<16;++row) for(int col=0;col<8;++col)
            if(font8x16[unsigned(text[i])-32][row]&(0x80>>col)) expected[(y+row)*256+x+i*8+col]=0xffff;
    }
    static void value(int y,verdict_text::Text text,uint64_t number,const char *range="") {
        wide(8,y,text);char buf[24];std::snprintf(buf,sizeof(buf),"%llu",(unsigned long long)number);
        ascii(8+text.length*16,y,range);
        assert(8+text.length*16+std::strlen(range)*8<=248-std::strlen(buf)*8); // no label/range/value overlap, even at maximum counts
        ascii(248-int(std::strlen(buf))*8,y,buf);
    }
    static void centered_thanks() {
        // Independently measure the unpadded message in the selected font.
        // Its visible margins, not a fixed character-box width, must match.
        constexpr char text[]="Thank you for Playing !!";
        int first=256,last=-1;
        for(unsigned i=0;text[i];++i) for(int col=0;col<8;++col) {
            bool ink=false;
            for(int row=0;row<16;++row) ink|=font8x16[unsigned(text[i])-32][row]&(0x80>>col);
            if(ink) {first=std::min(first,int(i)*8+col);last=std::max(last,int(i)*8+col);}
        }
        assert(last>=first);
        ascii((256-(last-first+1))/2-first,320,text);
    }
    static void completed_image() {
        using namespace verdict_text;
        expected=background;
        wide(56,16,Game);ascii(136,16," ver1.10");
        const char *ranks[]={"EASY","NORMAL","HARD","LUNATIC"};
        wide(8,64,Rank);ascii(248-int(std::strlen(ranks[run.difficulty]))*8,64,ranks[run.difficulty]);
        value(96,Highest,run.highest);value(128,Score,run.score);wide(8,208,Continues);
        value(224,Shrine,run.continues[0]," [1-5]");
        const bool makai=run.route==EndingRoute::Makai;
        value(240,makai ? Makai1 : Jigoku1,run.continues[1]," [6-10]");
        value(256,makai ? Makai2 : Jigoku2,run.continues[2]," [11-15]");
        value(272,makai ? Makai3 : Jigoku3,run.continues[3]," [16-20]");
        value(288,makai ? MakaiTotal : JigokuTotal,run.total_continues());centered_thanks();
        wide((256-Title.length*16)/2,336,Title,31,true);
        bool match=false;
        for(unsigned g=0;g<3;++g) {
            if(family>=0 && unsigned(family)!=g) continue;
            std::copy(background.begin()+352*256,background.begin()+368*256,expected.begin()+352*256);
            const auto title=titles[g][verdict_grade(run).tier];wide((256-title.length*16)/2,352,title,31,true);
            match|=!std::memcmp(BG_BMP_RAM(0),expected.data(),192*256*2) &&
                   !std::memcmp(BG_BMP_RAM_SUB(0),expected.data()+192*256,192*256*2);
        }
        assert(match);
        int first=256,last=-1;
        for(int y=320;y<336;++y) for(int x=0;x<256;++x) if(pixel(x,y)==0xffff) {
            first=std::min(first,x);last=std::max(last,x);
        }
        assert(last>=first && std::abs(first-(255-last))<=1); // actual thank-you ink is centered
        // All top-screen text has a 16-pixel upper margin, and continues stay
        // below the hinge. The score's shifted final row ends at y=143.
        for(int y=0;y<16;++y) for(int x=0;x<256;++x) assert(pixel(x,y)==background[y*256+x]);
        for(int y=144;y<192;++y) for(int x=0;x<256;++x) assert(pixel(x,y)==background[y*256+x]);
        // The old preview/confirmation footer is gone, leaving the final row
        // as artwork. Keep the shifted award complete and inside the screen.
        for(int y=368;y<384;++y) for(int x=0;x<256;++x) assert(pixel(x,y)==background[y*256+x]);
        checked=true;
    }
    static void tick() {
        test_keys_held=test_keys_down=0;
        if(!test_bgs[3].visible || !test_bgs[7].visible || test_bgs[3].type!=BgType_Bmp16 || test_bgs[7].type!=BgType_Bmp16) return;
        assert(++frames<5000);
        if(frames==1) {
            assert(!std::memcmp(BG_BMP_RAM(0),background.data(),192*256*2));
            assert(!std::memcmp(BG_BMP_RAM_SUB(0),background.data()+192*256,192*256*2));
        }
        bool awarded=false;
        for(int y=352;y<368 && !awarded;++y) for(int x=0;x<256;++x) awarded|=pixel(x,y)==0x801f;
        if(!awarded) {
            if(frames<=3 || (skip_at && frames==skip_at)) test_keys_held=test_keys_down=KEY_A;
            return;
        }
        if(!checked) completed_image();
        ++ready_frames;
        // Without a footer, the award itself marks complete ink. Allow the
        // unskipped 100-frame hold to finish before testing fresh confirmation.
        const unsigned delay=std::max(wait_ready,skip_at ? 0u : 100u);
        if(ready_frames<=delay) return; // also prove no 2000-frame timeout
        const unsigned acknowledgment=ready_frames-delay;
        if(acknowledgment<=3) test_keys_held=test_keys_down=KEY_A;
        if(acknowledgment==5) test_keys_held=test_keys_down=KEY_TOUCH;
    }
    static void finished() {
        assert(checked && ready_frames>=wait_ready+5);
        if(skip_at) assert(frames<100+wait_ready);
        else assert(frames>500+wait_ready);
    }
};
}

static void verdict_math_rules()
{
    const uint32_t scores[]={0,499999,500000,999999,1000000,1499999,1500000,1999999,2000000,2499999,2500000,UINT32_MAX};
    const int score_points[]={0,0,2,2,4,4,6,6,8,8,10,10};
    const uint32_t peaks[]={0,1399999,1400000,1799999,1800000,2199999,2200000,2599999,2600000,2999999,3000000,UINT32_MAX};
    const int peak_points[]={0,0,2,2,4,4,6,6,8,8,10,10};
    const int credit_points[]={30,10,10,8,8,6,6,4,4,2,2,0,0,-2,-2,-4,-4,-6,-6,-8,-8,-10};
    const int rank_points[]={-10,10,30,50};
    for(unsigned s=0;s<12;++s) for(unsigned p=0;p<12;++p) for(unsigned c=0;c<22;++c)
        for(unsigned rank=0;rank<4;++rank) for(int players=3;players<=7;++players) for(bool hell:{false,true}) {
            VerdictRun run;run.score=scores[s];run.highest=peaks[p];run.continues[2]=c;
            run.difficulty=rank_t(rank);run.players=players;run.route=hell ? EndingRoute::Jigoku : EndingRoute::Makai;
            const int points=score_points[s]+peak_points[p]+credit_points[c]+rank_points[rank]+25-players*5+(hell ? 5 : 0);
            const auto actual=verdict_grade(run);assert(actual.points==points);
            const int cuts[]={0,20,40,60,80};unsigned tier=0;for(int cut:cuts) tier+=points>=cut;
            assert(actual.tier==tier);
        }
    VerdictRun huge;for(auto &c:huge.continues) c=UINT32_MAX;
    assert(huge.total_continues()==uint64_t(UINT32_MAX)*4 && verdict_grade(huge).points==5);
    for(unsigned tier=0;tier<6;++tier) assert(verdict_grade(verdict_preview_sample(tier)).tier==tier);
    std::puts("Verdict grading: every score/peak threshold edge, continue band, difficulty, PLAYER handicap, route, tier and wide count total passed");
}

static void verdict_previews_and_failures()
{
    start_new_game();stage_load(2,1);stage_score=765432;run_history.use_continue(2,1234567);
    const auto history=run_history;
    const auto random=irand_state();
    const int score=stage_score,scene=current_scene,stage=current_stage;
    const auto clock=frame,speed=pellet_speed_frame;
    const auto heap=test_heap_bytes,blocks=test_heap_count,objects=test_obj_count,used=test_obj_used;
    assert(!verdict_preview_navigate(0,KEY_L));
    assert(!verdict_preview_navigate(KEY_SELECT,KEY_L|KEY_R));
    for(unsigned sample=0;sample<19;++sample) {
        assert(verdict_preview_navigate(KEY_SELECT,sample ? KEY_R : KEY_L));
        const auto run=sample ? verdict_sample_run : verdict_snapshot();
        assert(sample || (run.score==765432 && run.highest==1234567 && run.continues[1]==1 && run.route==EndingRoute::Jigoku));
        VerdictProbe::prepare(run,sample ? int((sample-1)/6) : -1,sample ? 10 : 0,sample ? 0 : 2100);
        test_vblank_hook=VerdictProbe::tick;
        assert(run_ending_screen());test_vblank_hook=nullptr;test_keys_held=test_keys_down=0;
        VerdictProbe::finished();
        assert(stage_score==score && current_scene==scene && current_stage==stage && frame==clock && pellet_speed_frame==speed);
        assert(!std::memcmp(&history,&run_history,sizeof(history)));
        const auto after=irand_state();assert(!std::memcmp(&random,&after,sizeof(random)));
        assert(continue_available && continue_scene==scene && continue_stage==stage && !jigoku_cleared && title_requested);
        assert(test_heap_bytes==heap && test_heap_count==blocks && test_obj_count==objects && test_obj_used==used);
        title_requested=false;
    }
    VerdictRun huge;huge.score=huge.highest=UINT32_MAX;huge.difficulty=RANK_LUNATIC;
    huge.players=3;huge.route=EndingRoute::Jigoku;for(auto &count:huge.continues) count=UINT32_MAX;
    VerdictProbe::prepare(huge,2,10);test_vblank_hook=VerdictProbe::tick;test_heap_fail_after=0;
    assert(verdict_run(huge,2));
    test_heap_fail_after=-1;test_vblank_hook=nullptr;test_keys_held=test_keys_down=0;VerdictProbe::finished();
    assert(test_heap_bytes==heap && test_heap_count==blocks && test_obj_count==objects);
    int owner;assert(scene_workspace_acquire(&owner));
    assert(!verdict_run(verdict_snapshot(),0));assert(!scene_workspace_acquire(&heap));scene_workspace_release(&owner);
    const char *path="nitro:/verdict.bin";
    std::ifstream input(path,std::ios::binary);std::vector<char> art((std::istreambuf_iterator<char>(input)),{});input.close();
    auto write=[&](const std::vector<char> &data) {std::ofstream out(path,std::ios::binary);out.write(data.data(),data.size());assert(out.good());};
    auto rejected=[&]() {
        assert(!verdict_run(verdict_snapshot(),0) && verdict_error()[0] && !playing);
        assert(REG_MASTER_BRIGHT==0x8010 && REG_MASTER_BRIGHT_SUB==0x8010);
        assert(scene_workspace_acquire(&owner));scene_workspace_release(&owner);
        assert(test_heap_bytes==heap && test_heap_count==blocks && test_obj_count==objects);
    };
    assert(std::rename(path,"nitro:/verdict.saved")==0);rejected();assert(std::rename("nitro:/verdict.saved",path)==0);
    auto bad=art;bad[0]='!';write(bad);rejected();
    bad=art;bad[12]=0;bad[13]=0;write(bad);rejected();
    bad=art;bad[25]=char(0x80);write(bad);rejected();
    bad=art;bad.pop_back();write(bad);rejected();bad=art;bad.push_back(0);write(bad);rejected();
    write(art);test_file_read_limit=0;rejected();assert(test_file_read_limit==size_t(-1));
    assert(!verdict_run(verdict_snapshot(),3));
    assert(prepare_game_video());start_new_game();
    std::puts("Verdict: all 18 titles, full unscaled joined portrait, native-font statistics/large values, skip/fresh-input/no-timeout, safe dev previews, resource failures and flat ownership passed");
}
