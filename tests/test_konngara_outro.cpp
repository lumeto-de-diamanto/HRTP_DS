// Real cinematic rendering and failures. No stored frames or palette approvals.
static void konngara_outro_light_and_errors()
{
    start_new_game();
    const auto heap=test_heap_bytes,blocks=test_heap_count,objects=test_obj_count;
    const char *path="nitro:/konngara_defeat.bin";
    std::ifstream input(path,std::ios::binary);
    const std::vector<u8> asset((std::istreambuf_iterator<char>(input)),{});input.close();
    assert(konngara_defeat_asset_valid(asset.data(),asset.size()));
    const unsigned white_red=asset[10]|(asset[11]<<8);
    const unsigned last_scroll=152+(white_red ? white_red-1 : 0)*8;
    const unsigned duration=157+last_scroll;
    unsigned sounds=16; // every fourth frame of the 65-frame shake
    for(unsigned f=0;f<=last_scroll;f+=8) sounds+=f<150 || (f<220 && f<last_scroll);
    auto clean=[&]() {
        assert(!g_canvas_target && test_heap_bytes==heap && test_heap_count==blocks && test_obj_count==objects);
    };
    for(bool flash:{false,true}) {
        stage_load(6,4);
        const auto game_frame=frame,speed_frame=pellet_speed_frame;
        const auto score=stage_score;
        const auto random=irand_state();
        const auto attempts=test_heap_attempts,effects=test_effects.size();
        const u16 control=REG_BLDCNT,alpha=REG_BLDALPHA,amount=video_fade();
        const u16 window_in=REG_WININ,window_out=REG_WINOUT,sub_master=REG_MASTER_BRIGHT_SUB;
        REG_BLDCNT=BLEND_ALPHA|BLEND_SRC_BG1|BLEND_DST_BG3;
        REG_BLDALPHA=0x0808;video_set_fade(7);
        static unsigned seen;
        static bool partial,black,ink;
        seen=0;partial=black=ink=false;
        test_vblank_hook=[]() {
            ++seen;
            if(seen==1) return; // preceding combat frame, before the first commit
            assert(test_bgs[3].visible && !test_bgs[0].visible && !test_bgs[1].visible && !test_bgs[2].visible);
            assert(REG_BLDCNT==(BLEND_FADE_BLACK|BLEND_SRC_BG3));
            assert((REG_WININ&0x2828)==0x2828 && (REG_WINOUT&0x28)==0x28);
            assert(video_fade()<=16);
            partial|=video_fade()>0 && video_fade()<16;black|=video_fade()==16;
            for(unsigned i=1;i<256;++i) ink|=BG_PALETTE[i]!=0;
            for(const auto &object:test_objs) assert(object.hidden);
        };
        assert(konngara_view.defeat(flash));test_vblank_hook=nullptr;
        assert(seen==duration && partial && black && ink && !playing);
        assert(REG_BLDCNT==(BLEND_FADE_BLACK|BLEND_SRC_BG3) && video_fade()==16);
        assert(REG_BLDALPHA==0x0808 && REG_MASTER_BRIGHT_SUB==sub_master);
        assert(test_heap_attempts==attempts && test_effects.size()==effects+sounds);
        for(size_t i=effects;i<test_effects.size();++i) assert(test_effects[i]==7);
        assert(frame==game_frame && pellet_speed_frame==speed_frame && stage_score==score);
        const auto after=irand_state();assert(!std::memcmp(&random,&after,sizeof(random)));
        // Rejecting a second movie must not release the first one's black hold.
        assert(!konngara_view.defeat(flash) && video_fade()==16);
        test_vblank_hook=[]() {
            assert(REG_BLDCNT==(BLEND_FADE_BLACK|BLEND_SRC_BG3) && video_fade()==16);
            assert(!test_bgs[0].visible && !test_bgs[1].visible && !test_bgs[2].visible);
        };
        for(int hold=0;hold<120;++hold) swiWaitForVBlank();
        video_stage_fade_out(REG_MASTER_BRIGHT,REG_MASTER_BRIGHT_SUB);
        test_vblank_hook=nullptr;
        konngara_view.end();konngara_view.end();clean();
        assert(REG_BLDCNT==(BLEND_ALPHA|BLEND_SRC_BG1|BLEND_DST_BG3) && video_fade()==7);
        assert(REG_WININ==window_in && REG_WINOUT==window_out && REG_BLDALPHA==0x0808);
        REG_BLDCNT=control;REG_BLDALPHA=alpha;video_set_fade(amount);
        start_new_game();
    }

    auto write=[&](const std::vector<u8> &data) {
        std::ofstream file(path,std::ios::binary);file.write(reinterpret_cast<const char*>(data.data()),data.size());assert(file.good());
    };
    auto rejected=[&](int read_fault=0) {
        KonngaraCombatView view;assert(view.begin());
        const u16 control=REG_BLDCNT,amount=video_fade(),window_in=REG_WININ,window_out=REG_WINOUT;
        if(read_fault==1) {
            static unsigned seen;seen=0;
            test_vblank_hook=[](){if(++seen==20) test_file_read_limit=0;};
        }
        if(read_fault==2) test_file_read_limit=0;
        assert(!view.defeat());test_vblank_hook=nullptr;
        if(read_fault==1) {
            assert(konngara_defeat_diagnostics().failure==KonngaraDefeatFailure::BodyRead);
            assert(test_file_read_limit==size_t(-1));
        }
        assert(REG_BLDCNT==control && video_fade()==amount && REG_WININ==window_in && REG_WINOUT==window_out);
        view.end();view.end();clean();
    };
    assert(std::rename(path,"nitro:/konngara_defeat.saved")==0);rejected();
    assert(std::rename("nitro:/konngara_defeat.saved",path)==0);
    auto bad=asset;bad[3]='1';write(bad);rejected();
    bad=asset;bad[10]=16;write(bad);rejected();
    bad=asset;bad[16]=bad[17]=0;write(bad);rejected();
    bad=asset;bad[137]|=0x80;write(bad);rejected(); // invalid RGB555 palette entry
    const unsigned count=asset[16]|(asset[17]<<8);
    bad=asset;bad[136+count*4]=0;write(bad);rejected(); // transparent page index
    bad=asset;bad.pop_back();write(bad);rejected();
    bad=asset;bad.push_back(0);write(bad);rejected();write(asset);
    rejected(2);assert(test_file_read_limit==size_t(-1));
    rejected(1); // short read during visible streaming, after combat retirement
    assert(konngara_defeat_asset_valid(asset.data(),asset.size()));
    start_new_game();clean();
    std::puts("Konngara outro: both lethal-flash variants, native BG3 fades/both HUD windows, source movie/SFX timing, held-black ending handoff, frozen gameplay/RNG, no artwork allocations, malformed/prefetch errors and restored light/resource ownership passed");
}
