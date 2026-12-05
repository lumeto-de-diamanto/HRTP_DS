// Included by the real application/controller harness. Native light, timing,
// opaque presentation and failure cleanup, never a reference-image comparison.
static void konngara_intro_light_and_errors()
{
    start_new_game();
    const auto heap=test_heap_bytes,blocks=test_heap_count,objects=test_obj_count;
    const auto game_frame=frame,speed_frame=pellet_speed_frame;
    const auto random=irand_state();
    const u16 control=REG_BLDCNT,alpha=REG_BLDALPHA,amount=video_fade();
    const u16 window_in=REG_WININ,window_out=REG_WINOUT,sub_master=REG_MASTER_BRIGHT_SUB;
    // A caller's nondefault light state must not tint the intro or leak away.
    REG_BLDCNT=BLEND_ALPHA|BLEND_SRC_BG1|BLEND_DST_BG3;
    REG_BLDALPHA=0x0808;video_set_fade(7);
    const auto restored=[&]() {
        assert(REG_BLDCNT==(BLEND_ALPHA|BLEND_SRC_BG1|BLEND_DST_BG3));
        assert(REG_BLDALPHA==0x0808 && video_fade()==7);
        assert(REG_WININ==window_in && REG_WINOUT==window_out && REG_MASTER_BRIGHT_SUB==sub_master);
        assert(!g_canvas_target && test_heap_bytes==heap && test_heap_count==blocks && test_obj_count==objects);
        assert(frame==game_frame && pellet_speed_frame==speed_frame);
    };
    static unsigned seen,last_light;
    static bool partial,full,ink;
    seen=0;last_light=16;partial=full=ink=false;
    title_track_calls.clear();title_track_trace=true;
    const auto effects=test_effects.size();
    test_vblank_hook=[]() {
        assert(++seen<=711);
        // The hook observes the preceding VBlank's light commit. The first
        // opaque frame is installed before releasing the outgoing black hold.
        if(seen==1) return;
        assert(REG_BLDCNT==(BLEND_FADE_BLACK|BLEND_SRC_BG2));
        assert((REG_WININ&0x2424)==0x2424 && (REG_WINOUT&0x24)==0x24);
        assert(video_fade()<=last_light);last_light=video_fade();
        partial|=video_fade()>0 && video_fade()<16;
        full|=video_fade()==0;
        for(int y:{0,23,24,191}) for(int x:{0,127,128,255}) {
            const auto pixel=BG_BMP_RAM(CANVAS_BMP_BLOCK)[y*256+x];
            assert(pixel&0x8000);ink|=(pixel&0x7fff)!=0;
        }
    };
    assert(konngara_intro_play());test_vblank_hook=nullptr;title_track_trace=false;
    assert(seen==711 && partial && full && ink && last_light==0);
    assert(title_track_calls.size()==1 && title_track_calls[0]==NATIVE_ALICE && playing);
    assert(test_effects.size()==effects+4);
    for(size_t i=effects;i<test_effects.size();++i) assert(test_effects[i]==9);
    restored();
    const auto after=irand_state();assert(!std::memcmp(&random,&after,sizeof(random)));

    const char *path="nitro:/konngara_intro.bin";
    std::ifstream input(path,std::ios::binary);
    const std::vector<u8> asset((std::istreambuf_iterator<char>(input)),{});input.close();
    assert(konngara_intro_asset_valid(asset.data(),asset.size()));
    auto write=[&](const std::vector<u8> &data) {
        std::ofstream file(path,std::ios::binary);file.write(reinterpret_cast<const char*>(data.data()),data.size());assert(file.good());
    };
    auto rejected=[&]() {assert(!konngara_intro_play());restored();};
    assert(std::rename(path,"nitro:/konngara_intro.saved")==0);rejected();
    assert(std::rename("nitro:/konngara_intro.saved",path)==0);
    auto bad=asset;bad[3]='2';write(bad);rejected(); // obsolete odd-row asset format
    bad=asset;bad[4]=0;write(bad);rejected();
    bad=asset;bad[10]=bad[11]=0;write(bad);rejected();
    bad=asset;bad[17]&=0x7f;write(bad);rejected(); // transparent palette color
    const unsigned count=asset[10]|(asset[11]<<8),maps=16+17*count*2;
    bad=asset;bad[maps]=count&255;bad[maps+1]=count>>8;write(bad);rejected();
    bad=asset;bad.pop_back();write(bad);rejected();
    bad=asset;bad.push_back(0);write(bad);rejected();write(asset);
    test_file_read_limit=0;rejected();assert(test_file_read_limit==size_t(-1));
    reject_music_play=true;rejected();reject_music_play=false;
    REG_BLDCNT=control;REG_BLDALPHA=alpha;video_set_fade(amount);
    start_new_game();
    std::puts("Konngara intro: native BG2 black-in across both HUD windows, 711-frame timing/single ALICE/four shake sounds, opaque bounds, frozen gameplay/RNG, light restoration and malformed/read/music failure cleanup passed");
}
