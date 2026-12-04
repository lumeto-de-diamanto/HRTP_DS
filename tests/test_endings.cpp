// Included by the real application/controller harness. No saved images/audio.
#include "main/ending_subtitles.hpp"
#include "fonts/font8x16.h"
#include "test_verdict.cpp"

namespace {
// Reviewed text-bearing cels, independent of the renderer's lookup.
struct SubtitleCase {EndingSheet sheet;unsigned quarter;EndingSubtitle text;};
constexpr SubtitleCase subtitle_cases[]={
    {EndingSheet::ED2A,2,EndingSubtitle::Boom},
    {EndingSheet::ED2A,3,EndingSubtitle::JustKidding},
    {EndingSheet::ED4A,3,EndingSubtitle::StillKidding},
    {EndingSheet::ED3B,1,EndingSubtitle::Remnants},
    {EndingSheet::ED3B,3,EndingSubtitle::WhatTheHeck},
    {EndingSheet::ED5A,1,EndingSubtitle::Small},
    {EndingSheet::ED5A,2,EndingSubtitle::Small},
    {EndingSheet::ED5C,0,EndingSubtitle::Universe},
    {EndingSheet::ED5C,1,EndingSubtitle::Destruction},
    {EndingSheet::ED5C,2,EndingSubtitle::Wishes}
};
EndingSubtitle expected_subtitle(EndingSheet sheet,unsigned quarter) {
    for(const auto &entry:subtitle_cases) if(entry.sheet==sheet && entry.quarter==quarter) return entry.text;
    return EndingSubtitle::None;
}
struct SubtitleProbe {
    static inline std::vector<EndingSubtitle> frames;
    static inline size_t position;
    static inline EndingSubtitle tail,previous;
    static inline bool seen[unsigned(EndingSubtitle::Count)];
    static void prepare(EndingRoute route,bool good) {
        frames.clear();position=0;previous=EndingSubtitle::Count;
        std::fill(std::begin(seen),std::end(seen),false);
        EndingSubtitle visible=EndingSubtitle::None,queued=visible;
        auto collect=[&](EndingCue cue) {
            if(cue.kind==EndingKind::Picture) queued=expected_subtitle(EndingSheet(cue.value),cue.detail);
            if(cue.kind==EndingKind::Clear) visible=queued=EndingSubtitle::None;
            unsigned hold=cue.frames;
            if(cue.kind==EndingKind::Caption) hold=3*std::strlen(ending_text[cue.value]);
            if(cue.kind==EndingKind::Tone && cue.detail) hold=std::max(1u,hold);
            // VBlank hooks observe the last completed frame, before the next
            // atomic picture/subtitle commit. No new subtitle reading delays.
            while(hold--) {frames.push_back(visible);visible=queued;}
            return true;
        };
        assert(ending_sequence(route,good,collect));tail=visible;
    }
    static void tick() {
        const auto text=position<frames.size() ? frames[position] : tail;
        ++position;seen[unsigned(text)]=true;
        if(text==previous && position%32) return;
        previous=text;
        // Visibility, centering bounds and stale-line clearing are observable
        // without reconstructing every glyph pixel from the font asset.
        for(unsigned line=0;line<3;++line) {
            const auto &s=ending_subtitles::lines[unsigned(text)][line];
            assert(s.length<=16);
            const unsigned left=(256-s.length*16)/2,right=left+s.length*16;
            unsigned ink=0;
            for(unsigned y=8+line*16;y<24+line*16;++y) for(unsigned x=0;x<256;++x) {
                const auto pixel=BG_BMP_RAM_SUB(0)[y*256+x];
                assert(pixel==0x8000 || (pixel==0xffff && x>=left && x<right));
                ink+=pixel==0xffff;
            }
            assert(bool(ink)==bool(s.length));
        }
    }
    static void finished(EndingRoute route,bool good) {
        assert(position==frames.size()+200); // automatic original-speed verdict fade
        using T=EndingSubtitle;
        for(unsigned i=1;i<unsigned(T::Count);++i) {
            const auto text=T(i);
            const bool expected=good ? (route==EndingRoute::Makai ?
                text==T::Small || text==T::Universe || text==T::Destruction || text==T::Wishes :
                text==T::Remnants || text==T::WhatTheHeck) : (route==EndingRoute::Makai ?
                text==T::StillKidding : text==T::Boom || text==T::JustKidding);
            assert(seen[i]==expected);
        }
    }
};
}

static void ending_script_rules()
{
    using S=EndingSheet;using T=EndingText;using K=EndingKind;
    for(unsigned sheet=0;sheet<unsigned(S::Count);++sheet) for(unsigned quarter=0;quarter<4;++quarter)
        assert(ending_picture_subtitle(S(sheet),quarter)==expected_subtitle(S(sheet),quarter));
    for(const auto &subtitle:ending_subtitles::lines) for(const auto &line:subtitle) {
        assert(line.length<=16);
        for(unsigned i=0;i<line.length;++i) {
            const auto *rows=font16x16_find(line.jis[i]);assert(rows);
            assert(std::any_of(rows,rows+16,[](u16 row) {return row!=0;}));
        }
    }
    // Distinguish annotations from dialogue, including the single quote pair
    // spanning the fairy's wrapped reply. The sound effect is neither.
    using Subtitle=EndingSubtitle;
    for(auto text:{Subtitle::Remnants,Subtitle::Small,Subtitle::Universe,Subtitle::Destruction,Subtitle::Wishes}) {
        const auto &line=ending_subtitles::lines[unsigned(text)][0];
        assert(line.jis[0]==0x214a && line.jis[line.length-1]==0x214b); // （...）
    }
    const auto &fun=ending_subtitles::lines[unsigned(Subtitle::Remnants)][1];
    assert(fun.jis[0]==0x214a && fun.jis[fun.length-1]==0x214b);
    for(auto text:{Subtitle::JustKidding,Subtitle::StillKidding,Subtitle::WhatTheHeck,Subtitle::Wishes}) {
        const unsigned first=text==Subtitle::Wishes ? 1 : 0,last=text==Subtitle::Wishes ? 2 : 0;
        const auto &start=ending_subtitles::lines[unsigned(text)][first];
        const auto &end=ending_subtitles::lines[unsigned(text)][last];
        assert(start.jis[0]==0x2156 && end.jis[end.length-1]==0x2157); // 「...」
        unsigned opens=0,closes=0;
        for(unsigned row=first;row<=last;++row) {
            const auto &line=ending_subtitles::lines[unsigned(text)][row];
            for(unsigned i=0;i<line.length;++i) {opens+=line.jis[i]==0x2156;closes+=line.jis[i]==0x2157;}
        }
        assert(opens==1 && closes==1);
    }
    assert(ending_subtitles::lines[unsigned(Subtitle::Boom)][0].jis[0]==0x2549); // ドカーン remains unquoted
    for(auto route:{EndingRoute::Makai,EndingRoute::Jigoku}) for(bool good:{false,true}) {
        std::vector<EndingCue> cues;
        auto collect=[&](EndingCue cue) {cues.push_back(cue);return true;};
        assert(ending_sequence(route,good,collect));
        int sweeping[3]{},iris=0,credits=0,shake=0;
        bool good_title=false,bad_title=false,seen_branch=false;
        std::vector<EndingSheet> sheets;
        for(const auto &cue:cues) {
            if(cue.kind==K::Picture) {
                const auto sheet=S(cue.value);
                assert(cue.value<unsigned(S::Count) && cue.detail<4 && cue.shake>=0 && cue.shake<=6);
                if(sheets.empty() || sheets.back()!=sheet) sheets.push_back(sheet);
                if(sheet==S::ED1C) ++sweeping[cue.detail];
                if(sheet==S::ED2A || sheet==S::ED3A) {assert(sheet==(good ? S::ED3A : S::ED2A));seen_branch=true;}
                if(sheet==S::ED3B) assert(good && route==EndingRoute::Jigoku);
                if(sheet==S::ED4A) assert(!good && route==EndingRoute::Makai);
                if(sheet==S::ED5A || sheet==S::ED5B || sheet==S::ED5C) assert(good && route==EndingRoute::Makai);
                if(sheet==S::ENDB_A || sheet==S::ENDB_B) assert(good && sheet==(route==EndingRoute::Makai ? S::ENDB_A : S::ENDB_B));
                shake+=cue.shake!=0;
            } else if(cue.kind==K::Tone) assert(cue.value<=200);
            else if(cue.kind==K::Caption) {
                assert(cue.value<unsigned(T::Count) && cue.detail<2 && std::strlen(ending_text[cue.value])<=32);
                good_title|=T(cue.value)==T::Good;bad_title|=T(cue.value)==T::Bad;
            } else if(cue.kind==K::Music) {
                iris+=cue.value==unsigned(EndingSong::Iris);credits+=cue.value==unsigned(EndingSong::Credits);
            }
        }
        assert(sheets.size()>=6 && sheets[0]==S::ED1A && sheets[1]==S::ED1B && sheets[2]==S::ED1C && sheets[3]==S::ED1D && sheets[4]==S::ED1E);
        assert(sweeping[0]==7 && sweeping[1]==6 && sweeping[2]==1);
        assert(seen_branch && iris==1 && credits==int(good) && good_title==good && bad_title!=good);
        assert((shake>0)==(!good && route==EndingRoute::Jigoku));
        int calls=0;auto reject=[&](EndingCue) {++calls;return calls<12;};
        assert(!ending_sequence(route,good,reject) && calls==12); // no later side effects after a failed cue
    }
    RunHistory history;
    for(int scene=0;scene<7;++scene) history.use_continue(scene,scene*100);
    assert(!history.good_ending() && history.continues[0]==1 && history.continues[1]==2 && history.continues[2]==2 && history.continues[3]==2 && history.highest_score==600);
    history.continues[0]=UINT32_MAX;history.use_continue(0,1);assert(history.continues[0]==UINT32_MAX);
}

namespace {
struct EndingProbe {
    static inline unsigned ticks,acknowledgment,game_frame,speed_frame;
    static inline int score,last_map=-1;
    static inline bool black,white,picture,cached,score_entered;
    static bool in_window(int coordinate,u16 range) {
        const int first=range>>8,last=range&255;
        return first<last ? coordinate>=first && coordinate<last : first>last && (coordinate>=first || coordinate<last);
    }
    static u16 fade(u16 color,unsigned mode,unsigned amount) {
        u16 result=0;
        for(int shift:{0,5,10}) {
            const unsigned c=(color>>shift)&31;
            const unsigned out=mode==1 ? c+(31-c)*amount/16 : mode==2 ? c-c*amount/16 : c;
            result|=out<<shift;
        }
        return result;
    }
    static u16 displayed_color(int x,int y) {
        unsigned mask=0x3f;
        if(REG_DISPCNT&(DISPLAY_WIN0_ON|DISPLAY_WIN1_ON)) {
            mask=REG_WINOUT&0x3f;
            if((REG_DISPCNT&DISPLAY_WIN0_ON) && in_window(x,REG_WIN0H) && in_window(y,REG_WIN0V)) mask=REG_WININ&0x3f;
            else if((REG_DISPCNT&DISPLAY_WIN1_ON) && in_window(x,REG_WIN1H) && in_window(y,REG_WIN1V)) mask=(REG_WININ>>8)&0x3f;
        }
        u16 color=BG_PALETTE[0];unsigned target=0;
        const auto &bg=test_bgs[2];const int sx=x+bg.x,sy=y+bg.y;
        if((mask&4) && bg.visible && sx>=0 && sx<256 && sy>=0 && sy<256) {
            const u16 pixel=BG_BMP_RAM(bg.map)[sy*256+sx];
            if(pixel&0x8000) {color=pixel&0x7fff;target=4;}
        }
        const unsigned effect=(REG_BLDCNT>>6)&3;
        if((mask&0x20) && (REG_BLDCNT&target) && (effect==2 || effect==3))
            color=fade(color,effect==2 ? 1 : 2,video_fade());
        return fade(color,REG_MASTER_BRIGHT>>14,REG_MASTER_BRIGHT&31);
    }
    static void tick() {
        test_keys_down=test_keys_held=0;
        if(!ending_preview && VerdictProbe::checked && VerdictProbe::ready_frames>=105) {
            // Real clears keep the finished verdict visible until the staged
            // score/registration view replaces its text on the same portrait.
            if(!ScoreAutoInput::active() || !score_entered) {
                assert(!(REG_MASTER_BRIGHT&31) && !(REG_MASTER_BRIGHT_SUB&31));
                score_entered=ScoreAutoInput::active();
            }
        }
        if(ScoreAutoInput::visible()) {ScoreAutoInput::tick();return;}
        if(!test_bgs[2].visible) {VerdictProbe::tick();return;}
        if(test_bgs[2].type!=BgType_Bmp16 || (test_bgs[2].map!=0 && test_bgs[2].map!=8) || test_bgs[6].type!=BgType_Bmp16) return;
        assert(++ticks<16000);
        SubtitleProbe::tick();
        assert(frame==game_frame && pellet_speed_frame==speed_frame && stage_score==score && !g_canvas_target);
        const unsigned effect=(REG_BLDCNT>>6)&3,amount=video_fade();
        black|=effect==3 && amount==16;
        white|=effect==2 && amount==16;
        assert(amount<=16);
        assert(test_main_on_top && test_bgs[2].sx==256 && test_bgs[2].sy==256 && !test_bgs[2].wrap);
        const int shake=-test_bgs[2].y;
        // Check composed output, not just stored black pixels: native MASTER
        // white used to turn these very same letterbox pixels white on DS.
        for(int x:{0,127,128,254,255}) for(int y:{0,15+shake,176+shake,191}) assert(displayed_color(x,y)==0);
        // Sample both halves and the final column at every fade/shake step.
        // Compare against the picture itself, independently of window masks.
        const auto *pixels=BG_BMP_RAM(test_bgs[2].map);
        const unsigned mode=effect==2 ? 1 : effect==3 ? 2 : 0;
        for(int x:{0,127,128,254,255}) for(int y:{16,80,175}) {
            const u16 ink=pixels[y*256+x];
            const u16 expected=ink&0x8000 ? fade(ink&0x7fff,mode,amount) : 0;
            assert(displayed_color(x,y+shake)==expected);
        }
        if(last_map!=test_bgs[2].map) {
            last_map=test_bgs[2].map;
            // Page bounds/opacity and nonempty artwork, not exact frame output.
            const bool page_picture=pixels[16*256]&0x8000;
            for(int y=0;y<192;++y) for(int x=0;x<256;++x) {
                if(y<16+shake || y>=176+shake) assert(displayed_color(x,y)==0);
                else {
                    const auto ink=pixels[(y-shake)*256+x];
                    assert(bool(ink&0x8000)==page_picture);
                    picture|=page_picture && ink!=0x8000;
                }
            }
        }
        if(picture && !cached) {
            // All remaining quarters of ED1A must come from its one fixed-RAM
            // cache even though its file is now unavailable.
            assert(std::rename("nitro:/ending_ED1A.bin","nitro:/ending_ED1A.saved")==0);cached=true;
        }
        bool prompt=false;
        for(int y=168;y<184 && !prompt;++y) for(int x=0;x<256;++x)
            prompt|=BG_BMP_RAM_SUB(0)[y*256+x]==0xffff;
        if(prompt && acknowledgment<5) {
            ++acknowledgment;
            if(acknowledgment<=3) test_keys_down=test_keys_held=KEY_A;
            if(acknowledgment==5) test_keys_down=test_keys_held=KEY_START;
        }
    }
};

struct DefeatHudProbe {
    static inline bool retired;
    static inline unsigned frames;
    static void tick() {
        if(!test_bgs[0].visible) retired=true;
        if(!retired) return;
        ++frames;
        if((REG_MASTER_BRIGHT&0xc01f)==0x8010) return;
        assert(!test_bgs[0].visible); // no BG0 counters between movie, hold and ending
        for(int slot=48;slot<75;++slot) assert(test_objs[slot].hidden);
    }
};
}

static void ending_lifecycles()
{
    start_new_game();
    const auto heap=test_heap_bytes,blocks=test_heap_count,objects=test_obj_count,used=test_obj_used;
    const auto settings=title_settings;
    title_settings.music=false;assert(music_set_enabled(false));
    for(auto route:{EndingRoute::Makai,EndingRoute::Jigoku}) for(bool good:{false,true}) {
        start_new_game();
        if(!good) run_history.use_continue(route==EndingRoute::Makai ? 5 : 6,900000);
        stage_load(route==EndingRoute::Makai ? 5 : 6,4);
        // Dispatch the real final-hit and approved boss-defeat movie, rather
        // than calling the ending from a separate preview-only path.
        if(route==EndingRoute::Makai) {
            auto &s=const_cast<SarielOpeningState&>(sariel.state());
            s.arena=0;s.phase=1;s.checkpoint=false;s.health.hp=0;gameplay_tick(0,0);
            assert(s.phase==100 && !ending_pending);
            DefeatHudProbe::retired=false;DefeatHudProbe::frames=0;test_vblank_hook=DefeatHudProbe::tick;
            s.health.hp=0;gameplay_tick(0,0);
        } else {
            auto &s=const_cast<KonngaraCombatState&>(konngara.state());
            DefeatHudProbe::retired=false;DefeatHudProbe::frames=0;test_vblank_hook=DefeatHudProbe::tick;
            s.phase=7;s.frame=0;s.pattern=99;s.health.hp=0;gameplay_tick(0,0);
        }
        test_vblank_hook=nullptr;
        assert(DefeatHudProbe::retired && DefeatHudProbe::frames>=120);
        assert(ending_pending && jigoku_cleared && ending_route==route && run_history.good_ending()==good);
        const auto random=irand_state();
        const auto attempts=test_heap_attempts,obj_attempts=test_obj_attempts;
        EndingProbe::ticks=EndingProbe::acknowledgment=0;
        EndingProbe::last_map=-1;
        EndingProbe::game_frame=frame;EndingProbe::speed_frame=pellet_speed_frame;EndingProbe::score=stage_score;
        EndingProbe::black=EndingProbe::white=EndingProbe::picture=EndingProbe::cached=false;
        EndingProbe::score_entered=false;
        SubtitleProbe::prepare(route,good);
        VerdictProbe::prepare(verdict_snapshot());
        ScoreAutoInput::ticks=0;
        const auto registration=score_snapshot(true);const int place=score_book().place(rank,registration.score);
        title_track_calls.clear();title_track_trace=true;test_heap_fail_after=0;
        test_vblank_hook=EndingProbe::tick;
        assert(run_ending_screen());
        if(place>=0) {
            const auto &saved=score_book().entries[rank][place];
            assert(saved.score==registration.score && saved.cleared && saved.stage==20 && saved.route==registration.route);
        }
        test_vblank_hook=nullptr;test_keys_down=test_keys_held=0;test_heap_fail_after=-1;title_track_trace=false;
        assert(EndingProbe::cached && std::rename("nitro:/ending_ED1A.saved","nitro:/ending_ED1A.bin")==0);
        VerdictProbe::finished();
        assert(EndingProbe::black && EndingProbe::white && EndingProbe::picture);
        SubtitleProbe::finished(route,good);
        assert(title_track_calls.size()==(good ? 4u : 3u) && title_track_calls[0]==NATIVE_IRIS && title_track_calls.back()==NATIVE_ST7);
        if(good) assert(title_track_calls[1]==NATIVE_ST1);
        assert(!playing && !music_enabled_mock && !ending_pending && !continue_available && title_requested);
        assert(test_heap_attempts==attempts && test_obj_attempts==obj_attempts);
        assert(test_heap_bytes==heap && test_heap_count==blocks && test_obj_count==objects && test_obj_used==used);
        assert(REG_MASTER_BRIGHT==0x8010 && REG_MASTER_BRIGHT_SUB==0x8010 && test_oam_init_calls==1);
        const auto after=irand_state();assert(!std::memcmp(&random,&after,sizeof(random)));
        title_requested=false;
        assert(title_script({KEY_A})==TitleAction::Start && !jigoku_cleared && run_history.good_ending() && !run_history.highest_score);
    }
    // Game Over credits survive title Continue (without charging another one),
    // while declining Continue retains history until explicit title START.
    stage_load(2,1);stage_score=900000;run_history.use_continue(2,stage_score);
    assert(title_script({KEY_DOWN,KEY_A})==TitleAction::Continue);
    assert(run_history.continues[1]==1 && run_history.highest_score==900000 && !run_history.good_ending());
    lives=0;player_is_hit=true;gameover_choose(false,pellet_speed_frame);
    assert(run_history.continues[1]==2 && run_history.highest_score==900000);
    lives=0;player_is_hit=true;gameover_choose(true,pellet_speed_frame);
    assert(!run_history.good_ending() && run_history.highest_score==900000 && title_requested);
    assert(title_script({KEY_A})==TitleAction::Start);
    assert(run_history.good_ending() && !run_history.highest_score);
    title_settings=settings;assert(music_set_enabled(settings.music));
    std::puts("Endings: all four final-hit/defeat handoffs, full-image/native fades, Japanese subtitle glyphs and frame synchronization, cached pictures, captions/music, held-input gating, frozen gameplay/RNG, run history and flat heap/OBJ ownership passed");
}

static void ending_dev_previews()
{
    start_new_game();stage_load(2,1);
    stage_score=123456;frame=73;pellet_speed_frame=818;
    run_history.use_continue(2,765432);
    const auto history=run_history;
    uint8_t score_before[score_file_size];score_encode(score_book(),0,score_before);
    const auto random=irand_state();
    const auto heap=test_heap_bytes,blocks=test_heap_count,objects=test_obj_count,used=test_obj_used;
    const auto clock=frame,speed_clock=pellet_speed_frame;
    const int scene=current_scene,stage=current_stage,score=stage_score;
    for(unsigned button:{KEY_A,KEY_B,KEY_X,KEY_Y}) {
        assert(!ending_preview_navigate(0,button) && !ending_pending);
        assert(ending_preview_navigate(KEY_SELECT|button,button));
        assert(ending_pending && ending_preview && ending_preview_good==bool(button&(KEY_A|KEY_X)));
        assert(ending_route==((button&(KEY_A|KEY_B)) ? EndingRoute::Makai : EndingRoute::Jigoku));
        assert(current_scene==scene && current_stage==stage && stage_score==score && frame==clock && pellet_speed_frame==speed_clock);
        assert(run_history.highest_score==history.highest_score && !std::memcmp(run_history.continues,history.continues,sizeof(history.continues)));
        ending_pending=ending_preview=jigoku_cleared=false;
    }
    assert(!ending_preview_navigate(KEY_SELECT,KEY_A|KEY_B) && !ending_pending);
    // Preview a GOOD ending despite the real run's used credit. Return through
    // the same controller without awarding a clear, clearing its checkpoint,
    // or changing its bad-ending eligibility/peak score.
    assert(ending_preview_navigate(KEY_SELECT|KEY_A,KEY_A));
    EndingProbe::ticks=EndingProbe::acknowledgment=0;EndingProbe::last_map=-1;
    EndingProbe::game_frame=clock;EndingProbe::speed_frame=speed_clock;EndingProbe::score=score;
    EndingProbe::black=EndingProbe::white=EndingProbe::picture=EndingProbe::cached=false;
    EndingProbe::score_entered=false;
    SubtitleProbe::prepare(EndingRoute::Makai,true);
    VerdictProbe::prepare(verdict_snapshot());
    title_track_calls.clear();title_track_trace=true;test_vblank_hook=EndingProbe::tick;
    assert(run_ending_screen());
    test_vblank_hook=nullptr;title_track_trace=false;test_keys_down=test_keys_held=0;
    SubtitleProbe::finished(EndingRoute::Makai,true);
    assert(EndingProbe::cached && std::rename("nitro:/ending_ED1A.saved","nitro:/ending_ED1A.bin")==0);
    VerdictProbe::finished();
    assert(title_track_calls.size()==3 && title_track_calls[1]==NATIVE_ST1 && title_track_calls[2]==NATIVE_ST1);
    assert(continue_available && continue_scene==scene && continue_stage==stage && title_requested && !jigoku_cleared && !ending_preview);
    assert(stage_score==score && frame==clock && pellet_speed_frame==speed_clock && !run_history.good_ending());
    assert(run_history.highest_score==history.highest_score && !std::memcmp(run_history.continues,history.continues,sizeof(history.continues)));
    const auto after=irand_state();assert(!std::memcmp(&random,&after,sizeof(random)));
    uint8_t score_after[score_file_size];score_encode(score_book(),0,score_after);
    assert(!std::memcmp(score_before,score_after,sizeof(score_before)));
    assert(test_heap_bytes==heap && test_heap_count==blocks && test_obj_count==objects && test_obj_used==used);
    title_requested=false;
    assert(title_script({KEY_DOWN,KEY_A})==TitleAction::Continue && current_scene==scene && current_stage==stage && !run_history.good_ending());
    start_new_game();
    std::puts("Ending previews: all four SELECT shortcuts queue without gameplay/credit/score changes, real preview returns to title with original Continue checkpoint/history/RNG and flat resource ownership passed");
}

static void ending_asset_failures()
{
    start_new_game();
    const auto heap=test_heap_bytes,blocks=test_heap_count,objects=test_obj_count;
    int owner;
    assert(scene_workspace_acquire(&owner));
    assert(!ending_run(EndingRoute::Makai,true) && ending_error()[0]);
    assert(!scene_workspace_acquire(&heap));scene_workspace_release(&owner);
    const char *path="nitro:/ending_ED1A.bin";
    std::ifstream input(path,std::ios::binary);
    std::vector<char> asset((std::istreambuf_iterator<char>(input)),{});input.close();
    auto write=[&](const std::vector<char> &data) {std::ofstream out(path,std::ios::binary);out.write(data.data(),data.size());assert(out.good());};
    auto rejected=[&]() {
        assert(!ending_run(EndingRoute::Jigoku,false) && ending_error()[0] && !playing);
        assert(test_heap_bytes==heap && test_heap_count==blocks && test_obj_count==objects);
        assert(scene_workspace_acquire(&owner));scene_workspace_release(&owner);
        for(int y=0;y<192;++y) for(int x=0;x<256;++x) assert(EndingProbe::displayed_color(x,y)==0);
    };
    assert(std::rename(path,"nitro:/ending_ED1A.saved")==0);rejected();
    assert(std::rename("nitro:/ending_ED1A.saved",path)==0);
    auto damaged=asset;damaged[0]='!';write(damaged);rejected();
    damaged=asset;damaged[25]=char(0x80);write(damaged);rejected();
    damaged=asset;damaged.pop_back();write(damaged);rejected();
    damaged=asset;damaged.push_back(0);write(damaged);rejected();
    write(asset);test_file_read_limit=0;rejected();assert(test_file_read_limit==size_t(-1));
    // Abort in a later sheet too: old displayed art must not own/dangle into
    // the fixed cache that the failed load has overwritten.
    assert(std::rename("nitro:/ending_ED1C.bin","nitro:/ending_ED1C.saved")==0);
    assert(!ending_run(EndingRoute::Makai,true) && std::strstr(ending_error(),"ED1C"));
    assert(std::rename("nitro:/ending_ED1C.saved","nitro:/ending_ED1C.bin")==0);
    assert(scene_workspace_acquire(&owner));scene_workspace_release(&owner);
    assert(!ending_run(static_cast<EndingRoute>(-1),true));
    assert(prepare_game_video());start_new_game();
    assert(test_heap_bytes==heap && test_heap_count==blocks && test_obj_count==objects);
    std::puts("Ending errors: conflicting workspace, missing/invalid/truncated/oversized/short-read artwork, late-sheet failure and safe gameplay recovery passed");
}
