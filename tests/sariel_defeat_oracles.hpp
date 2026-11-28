static SarielView *defeat_view;
static const std::vector<u8> *defeat_source,*defeat_palette;
static std::vector<u16> defeat_resident;
static u16 defeat_hud[48],defeat_window,defeat_fixed[208],defeat_sub_master;
static size_t defeat_heaps,defeat_objects,defeat_dma,defeat_sounds;
static IrandState defeat_random;
static int defeat_seen,defeat_samples,defeat_score,defeat_stops,defeat_fades;

void defeat_display_check()
{
    const auto &work=defeat_view->work();const int frame=work.defeat_frames;
    assert(test_heap_attempts==defeat_heaps && test_obj_attempts==defeat_objects && test_dma_copy_bytes==defeat_dma);
    assert(std::equal(defeat_resident.begin(),defeat_resident.end(),BG_BMP_RAM(4)));
    assert(std::equal(defeat_hud,defeat_hud+48,BG_PALETTE+208));
    assert(REG_MASTER_BRIGHT_SUB==defeat_sub_master);
    const auto random=irand_state();assert(!std::memcmp(&random,&defeat_random,sizeof(random)) && stage_score==defeat_score);
    assert(test_mima_stops==defeat_stops+1 && test_mima_fades==defeat_fades+int(frame>=170));
    if(!frame || defeat_seen==frame) return;
    defeat_seen=frame;
    assert(camera.left==32 && test_bgs[3].type==BgType_Bmp8 && test_bgs[3].visible);
    assert(!test_bgs[0].visible && !test_bgs[1].visible && !test_bgs[2].visible);
    for(const auto &obj:test_objs) assert(obj.hidden);
    assert(REG_WININ==((defeat_window&~0x1f1f)|0x0808));
    const int shake=frame<230 ? (frame%2 ? 7 : -8) : 7;
    const int fade=frame>190 ? (frame-190)/2 : 0;
    const int levels[]={0,1,2,3,4,5,6,7,9,10,11,12,13,14,15,16};
    const int amount=levels[std::min(fade,15)];
    assert(REG_MASTER_BRIGHT==(amount ? (2<<14)|amount : 0));
    assert(test_bgs[3].x==32 && test_bgs[3].y==-shake);
    assert(work.defeat_palette_steps==1 && work.defeat_brightness_steps==unsigned(1+std::min(fade,15)) && !work.form2_pixels);
    if(frame==1) std::copy_n(BG_PALETTE,208,defeat_fixed);
    else assert(std::equal(defeat_fixed,defeat_fixed+208,BG_PALETTE)); // no palette fade
    assert(test_effects.size()==defeat_sounds+std::min(frame/4,49));
    if(frame!=1 && frame!=2 && frame!=170 && frame!=190 && frame!=229 && frame!=230 && !(frame>190 && frame%2==0)) return;
    const auto &source=*defeat_source,&pal=*defeat_palette;
    for(int y=0;y<192;++y) for(int x=0;x<256;++x) {
        const int row=(16+y*2-shake*2+400)%400;int sums[3]{};
        for(int dy=0;dy<2;++dy) for(int dx=0;dx<2;++dx) {
            const int ink=source[((row+dy)%400)*640+64+x*2+dx];
            for(int c=0;c<3;++c) sums[c]+=(ink==6 ? 0 : int(pal[ink*3+c]))*17/4;
        }
        const u16 expected=RGB15(sums[0]/8,sums[1]/8,sums[2]/8);
        const auto *page=reinterpret_cast<const u8*>(BG_BMP_RAM(4));
        const int index=page[((y-shake+256)%256)*512+x+32];
        assert(BG_PALETTE[index]==expected);
    }
    ++defeat_samples;
}

void defeat_oracle()
{
    SarielDefeat timeline;SarielDefeatFrame f;int frames=0,holds=0,sounds=0,fades=0;
    while(timeline.next(f)) {
        ++frames;holds+=f.hold;sounds+=f.sound;fades+=f.music_fade;
        assert(f.frame==frames && f.complete==(frames==231) && f.hold==(frames==231 ? 1 : 2));
        assert(f.shake==(frames<=229 ? (frames%2 ? 7 : -8) : frames==230 ? 7 : 0));
        assert(f.fade==(frames<=191 ? 0 : (frames-190)/2));
        assert(f.sound==(frames<200 && frames%4==0) && f.music_fade==(frames==170));
    }
    assert(frames==231 && holds==461 && sounds==49 && fades==1 && !timeline.next(f));
    player_initialize();shots_initialize();orb_set_position(10000,10000);invincible=true;
    // Both damage paths award the clear bonus only on the last hit, never in
    // first form, on nonlethal hits, in rendering, or in frozen repeat updates.
    for(bool bomb:{false,true}) {
        SarielOpening boss;boss.start_form2(true,false,false,false,false,false,false,false,true);
        const int score=stage_score;
        assert(boss.state().health.hp==9 && boss.state().health.total==9 && !boss.state().hp_displayed);
        for(int hit=1;hit<=9;++hit) {
            auto &s=const_cast<SarielOpeningState&>(boss.state());s.health.invincible=false;
            orb_set_position(bomb ? 10000 : 314,bomb ? 10000 : 104);boss.update(bomb);
            assert(s.health.hp==9-hit && stage_score==score+hit*10000+(hit==9 ? 50000 : 0));
            assert(s.checkpoint==(hit==9) && s.phase==(hit==9 ? 101 : 100));
        }
        const auto frozen=boss;const int score_after=stage_score;
        for(int repeat=0;repeat<10;++repeat) boss.update(true);
        assert(stage_score==score_after && !std::memcmp(&frozen,&boss,sizeof(boss)));
    }
    orb_set_position(10000,10000);
    const auto source=read_sariel("sariel-form2-source.bin"),palette=read_sariel("sariel-form2-palette.bin");
    const auto blocks=test_heap_count,bytes=test_heap_bytes,objects=test_obj_count,used=test_obj_used;
    const auto hook=test_vblank_hook;defeat_samples=0;
    for(int variant=0;variant<3;++variant) {
        video_bomb_reset();camera.snap_center();SarielView view;assert(view.begin());
        SarielOpeningState s;s.phase=101;s.checkpoint=true;s.health.reset(0);s.pulse_r=10;s.pulse_b=6;s.flash=true;
        assert(!view.defeat(s)); // rejects before the indexed second form exists
        assert(view.begin_form2() && view.enable_form2());
        const auto master=REG_MASTER_BRIGHT,sub_master=REG_MASTER_BRIGHT_SUB;
        const u16 incoming_master=(1<<14)|variant;
        REG_MASTER_BRIGHT=incoming_master;REG_MASTER_BRIGHT_SUB=(2<<14)|(variant+1);
        defeat_sub_master=REG_MASTER_BRIGHT_SUB;
        camera.left=variant*32;video_bomb_prepare(true,60,0);
        s.warning_radius=120;s.horizontal[0]={320.0,6.0,120,true,true};
        s.leaves[0]={SarielLeaf::Leaf,3200,2000,0,0,4,true};
        canvas_begin_frame();assert(view.compose(s));canvas_buffer_prepare();REG_VCOUNT=192;assert(view.present());
        const auto uploads=view.work().form2_upload_bytes;
        auto bad=s;bad.phase=100;assert(!view.defeat(bad));bad=s;bad.health.hp=1;assert(!view.defeat(bad));
        bad=s;bad.checkpoint=false;assert(!view.defeat(bad));
        defeat_view=&view;defeat_source=&source;defeat_palette=&palette;
        defeat_resident.assign(BG_BMP_RAM(4),BG_BMP_RAM(4)+65536);
        std::copy_n(BG_PALETTE+208,48,defeat_hud);defeat_window=REG_WININ;
        const auto layers=REG_DISPCNT&0x0f00;
        defeat_heaps=test_heap_attempts;defeat_objects=test_obj_attempts;defeat_dma=test_dma_copy_bytes;
        defeat_sounds=test_effects.size();defeat_stops=test_mima_stops;defeat_fades=test_mima_fades;
        defeat_random=irand_state();defeat_seen=-1;defeat_score=stage_score;
        test_vblank_hook=defeat_display_check;
        const auto before=test_vblank_count;assert(view.defeat(s));test_vblank_hook=hook;
        assert(test_vblank_count-before==461 && view.work().defeat_frames==231 && view.work().defeat_vblanks==461);
        assert(view.work().defeat_palette_steps==2 && view.work().defeat_brightness_steps==16 && view.work().form2_upload_bytes==uploads && !view.work().form2_pixels);
        assert(REG_MASTER_BRIGHT==incoming_master && REG_MASTER_BRIGHT_SUB==defeat_sub_master);
        assert(!view.defeat(s) && !view.compose(s) && stage_score==defeat_score);
        assert(camera.left==32 && !test_bgs[3].y && REG_WININ==defeat_window && test_bgs[0].visible);
        for(int i=0;i<208;++i) assert(!BG_PALETTE[i]);
        for(size_t i=defeat_sounds;i<test_effects.size();++i) assert(test_effects[i]==SFX_BOMB_ACTIVE);
        view.end();assert(REG_WININ==defeat_window && (REG_DISPCNT&0x0700)==(layers&0x0700));
        assert(REG_MASTER_BRIGHT==incoming_master && REG_MASTER_BRIGHT_SUB==defeat_sub_master);
        REG_MASTER_BRIGHT=master;REG_MASTER_BRIGHT_SUB=sub_master;
        assert(test_heap_count==blocks && test_heap_bytes==bytes && test_obj_count==objects && test_obj_used==used);
    }
    defeat_view=nullptr;defeat_source=defeat_palette=nullptr;defeat_resident.clear();
    video_bomb_reset();camera.snap_center();Pellets.init();orb_set_position(10000,10000);
    std::fprintf(stderr,"Sariel victory:231 source steps/461 VBlanks/229 alternating shakes+held230/49 SFX9+music fade170, native main MASTER_BRIGHT darkness/16 register levels/unchanged even cadence+first black220, %d full-screen original-GRP fixed-palette pixel fixtures+black pulse/NO palette fade, static indexed page/0 background DMA or scans/no allocations or RNG, HUD+actor retirement/3 cameras+bomb+flash/exact main brightness restoration+untouched sub screen/cleanup, fresh9HP/nine ordinary10000 hits/50000 bonus ONLY on ninth hit/Orb+bomb/no duplicate score passed\n",defeat_samples);
}
