// Included by the real controller harness, after test_scores.cpp.
namespace {
struct ScorePolishProbe {
    static inline unsigned step,ticks,handoff,feedback,entry_fade,exit_fade;
    static inline bool started;
    static inline size_t copies;
    static void ank(int x,int y,const char *text,u16 color) {
        const int width=std::strlen(text)*8;
        assert(score_ink(BG_BMP_RAM_SUB(0),x,y-192,width,16,color));
        for(u16 other:{u16(0xffff),score_green,u16(0xc210)})
            if(other!=color) assert(!score_ink(BG_BMP_RAM_SUB(0),x,y-192,width,16,other));
    }
    static void tabs() {
        constexpr u16 w=0xffff,g=score_green,d=0xc210;
        const u16 colors[][3]={{w,d,d},{w,d,d},{g,d,d},{w,g,d},{d,g,d},{d,w,d},
            {d,w,d},{d,w,d},{d,w,d},{g,d,d},{w,d,d}};
        assert(step<std::size(colors));
        ank(36,264,"abc",colors[step][0]);ank(116,264,"ABC",colors[step][1]);ank(180,264,"123/SYM",colors[step][2]);
    }
    static void menu(bool yes) {
        using namespace score_text;
        assert(Continue.jis[0]==0x2343 && GameOver.length==9);
        assert(score_ink(BG_BMP_RAM(0),56,64,144,16,0xffff));
        assert(score_ink(BG_BMP_RAM(0),96,96,64,16,0xc210));
        assert(score_ink(BG_BMP_RAM_SUB(0),56,32,144,16,0xffff));
        assert(score_ink(BG_BMP_RAM_SUB(0),104,64,48,16,yes ? score_green : 0xc210));
        assert(score_ink(BG_BMP_RAM_SUB(0),112,96,32,16,yes ? 0xc210 : score_green));
    }
    static void tick() {
        test_keys_down=test_keys_held=0;
        if(ScoreAutoInput::active()) {
            const unsigned amount=REG_MASTER_BRIGHT&31;
            assert(REG_MASTER_BRIGHT_SUB==REG_MASTER_BRIGHT);
            if(!started && amount) {
                assert(entry_fade<16 && amount==16-entry_fade);++entry_fade;return;
            }
            if(started && feedback==7) {
                if(amount) {assert(amount==exit_fade+1);++exit_fade;}
                else assert(!exit_fade);
                assert(test_dma_copy_bytes==copies);return;
            }
        }
        if(!ScoreAutoInput::visible()) {
            if(started) assert(!REG_MASTER_BRIGHT && !REG_MASTER_BRIGHT_SUB);
            return;
        }
        assert(++ticks<90);
        if(!started) {started=true;copies=test_dma_copy_bytes;}
        assert(!REG_MASTER_BRIGHT && !REG_MASTER_BRIGHT_SUB && test_dma_copy_bytes==copies);
        if(step==11) {
            // There must be no intermediate browser/acknowledgment, backdrop
            // upload or black frame between finishing the name and Continue.
            if(feedback) {menu(false);++feedback;return;}
            menu(true);++handoff;
            if(handoff<=3) test_keys_down=test_keys_held=KEY_START; // held save cannot confirm Yes
            if(handoff==6) {
                test_keys_down=test_keys_held=KEY_TOUCH;test_touch={128,104};feedback=1;
            }
            return;
        }
        if(ticks%3) return;
        tabs();
        const TitlePress actions[]={KEY_RIGHT,KEY_UP,KEY_RIGHT,KEY_A,KEY_DOWN,KEY_A,KEY_Y,KEY_B,
            {KEY_TOUCH,40,76},{KEY_TOUCH,16,100},KEY_START};
        const auto &action=actions[step++];
        test_keys_down=test_keys_held=action.keys;test_touch={u16(action.x),u16(action.y)};
    }
};
struct ScoreBrowserBoundaryProbe {
    static inline size_t before_upload;
    static inline unsigned entry,exit,ready;
    static inline bool leaving;
    static void tick() {
        test_keys_down=test_keys_held=0;
        if(test_dma_copy_bytes==before_upload) return; // old view before staged commit
        assert(ScoreAutoInput::active() && REG_MASTER_BRIGHT==REG_MASTER_BRIGHT_SUB);
        const unsigned amount=REG_MASTER_BRIGHT&31;
        if(leaving) {
            if(amount) {assert(amount==exit+1);++exit;}
            else assert(!exit);
        } else if(amount) {
            assert(entry<16 && amount==16-entry);++entry;
        } else {
            assert(entry==16 && ++ready<=3);
            if(ready==3) {test_keys_down=test_keys_held=KEY_B;leaving=true;}
        }
    }
};
}

static void score_ui_polish()
{
    start_new_game();video_stage_fade_out(REG_MASTER_BRIGHT,REG_MASTER_BRIGHT_SUB);release_scene_renderers();
    const auto old_book=score_book();
    const auto heap=test_heap_bytes,blocks=test_heap_count,objects=test_obj_count,used=test_obj_used;
    const auto attempts=test_heap_attempts,obj_attempts=test_obj_attempts;
    const auto random=irand_state();const auto clock=frame,speed=pellet_speed_frame;
    const bool enabled=music_enabled_mock;assert(music_set_enabled(false));
    // With no native backend selected, host init remains inert. Production
    // commit success/failure is exercised below through the real raw adapter.
    score_io_fault=ScoreIoFault::ShortWrite;score_store_init("nitro:/hrtp_ds.nds");
    assert(score_store_stubbed() && !score_store_warning_pending() && score_store_warning()[0]);
    assert(!score_store_save() && score_io_fault==ScoreIoFault::ShortWrite);score_io_fault=ScoreIoFault::None;
    auto entry=score_test_entry();entry.cleared=false;entry.stage=12;
    ScorePolishProbe::step=ScorePolishProbe::ticks=ScorePolishProbe::handoff=ScorePolishProbe::feedback=0;
    ScorePolishProbe::started=false;
    ScorePolishProbe::entry_fade=ScorePolishProbe::exit_fade=0;
    title_track_calls.clear();title_track_trace=true;test_heap_fail_after=0;test_file_read_limit=0;
    test_vblank_hook=ScorePolishProbe::tick;
    assert(score_gameover_run(RANK_NORMAL,entry)==ContinueResult::Title);
    test_vblank_hook=nullptr;test_keys_down=test_keys_held=0;test_touch={};
    assert(ScorePolishProbe::step==11 && ScorePolishProbe::handoff==6 && ScorePolishProbe::feedback==7);
    assert(ScorePolishProbe::entry_fade==16 && ScorePolishProbe::exit_fade==16);
    assert(score_book().entries[RANK_NORMAL][0].name[0]==0x2345 && score_book().entries[RANK_NORMAL][0].name[1]==0x2361);
    assert(score_book().entries[RANK_NORMAL][0].score==entry.score && !score_store_warning_pending());
    assert(title_track_calls==std::vector<NativeTrackId>({NATIVE_ST7}) && !music_enabled_mock);
    assert(test_file_read_limit==0);test_file_read_limit=size_t(-1);
    title_track_trace=false;
    ScoreBrowserBoundaryProbe::before_upload=test_dma_copy_bytes;
    ScoreBrowserBoundaryProbe::entry=ScoreBrowserBoundaryProbe::exit=ScoreBrowserBoundaryProbe::ready=0;
    ScoreBrowserBoundaryProbe::leaving=false;test_vblank_hook=ScoreBrowserBoundaryProbe::tick;
    assert(score_screen_run(RANK_NORMAL)==ScoreScreenResult::Done);
    test_vblank_hook=nullptr;test_keys_down=test_keys_held=0;
    assert(ScoreBrowserBoundaryProbe::entry==16 && ScoreBrowserBoundaryProbe::exit==16);
    assert(frame==clock && pellet_speed_frame==speed);
    const auto after=irand_state();assert(!std::memcmp(&random,&after,sizeof(random)));
    assert(test_heap_bytes==heap && test_heap_count==blocks && test_obj_count==objects && test_obj_used==used);
    assert(test_heap_attempts==attempts && test_obj_attempts==obj_attempts);test_heap_fail_after=-1;title_track_trace=false;
    score_store_init(nullptr);score_book()=old_book;
    assert(music_set_enabled(enabled));assert(prepare_game_video());start_new_game();
    std::puts("Score polish: boundary-only black fades, RAM fallback/no I/O, D-pad charset focus/colors, no full-frame uploads, direct no-black registration-to-Continue, native fullwidth labels, held-save gating and green touch-No feedback passed");
}

static void score_persistent_handoff() {
    char directory[]="score-handoff-XXXXXX";assert(mkdtemp(directory));
    for(bool failure:{false,true}) {
        start_new_game();video_stage_fade_out(REG_MASTER_BRIGHT,REG_MASTER_BRIGHT_SUB);release_scene_renderers();
        const std::string image=std::string(directory)+(failure ? "/failure.sav" : "/success.sav");
        score_store_open_image(image.c_str());assert(score_store_save());const auto previous=score_bytes(image);
        auto entry=score_test_entry(9876);entry.cleared=false;entry.stage=12;
        if(failure) score_io_fault=ScoreIoFault::ShortWrite;
        ScoreAutoInput::ticks=0;
        test_vblank_hook=[]() {assert(!score_store_warning_pending());ScoreAutoInput::tick();};
        assert(score_gameover_run(RANK_NORMAL,entry)==ContinueResult::Retry);
        test_vblank_hook=nullptr;test_keys_down=test_keys_held=0;
        assert(score_io_fault==ScoreIoFault::None && score_book().entries[RANK_NORMAL][0].score==9876);
        assert(score_store_stubbed()==failure && !score_store_warning_pending());
        const auto after=score_bytes(image);
        assert(std::equal(previous.begin(),previous.begin()+2048,after.begin()));
        score_store_open_image(image.c_str());
        assert(score_book().entries[RANK_NORMAL][0].score==(failure ? 1000u : 9876u));
    }
    score_store_init(nullptr);std::filesystem::remove_all(directory);
    assert(prepare_game_video());start_new_game();
    std::puts("Production scores: actual name-confirm commit/reload and failed-write RAM retention reach Continue directly without storage dialogs");
}
