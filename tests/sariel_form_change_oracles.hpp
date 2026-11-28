// Independent ownership oracle: parity is specified here, not obtained by
// calling the renderer selector or replaying its timeline implementation.
static SarielView *form_view;
static const std::vector<u8> *form_asset;
static unsigned form_arena,form_seen;
static int form_checked;
static bool form_initial;
static u16 form_old_page[65536],form_hud_palette[48];
static u16 form_center_palette[208],form_center_obj[144];
static u16 form_window;
static unsigned form_center_writes;
static size_t form_heaps,form_objects;
static IrandState form_random;

void form_change_display_check()
{
    assert(form_view && form_asset && camera.left==32);
    assert(test_heap_attempts==form_heaps && test_obj_attempts==form_objects);
    const auto random=irand_state();assert(!std::memcmp(&random,&form_random,sizeof(random)));
    const auto &work=form_view->work();if(!work.form_change_bytes) return;
    const int frame=work.form_change_frames;
    if(form_checked==frame) return;
    form_checked=frame;++form_seen;
    const auto &data=*form_asset;
    auto dword=[&](unsigned at) {return unsigned(data[at])|unsigned(data[at+1])<<8|unsigned(data[at+2])<<16|unsigned(data[at+3])<<24;};
    auto word=[&](unsigned at) {return u16(data[at]|data[at+1]<<8);};
    if(!frame) std::copy_n(BG_BMP_RAM(4),65536,form_old_page);
    else assert(std::equal(form_old_page,form_old_page+65536,BG_BMP_RAM(4)));
    assert(std::equal(form_hud_palette,form_hud_palette+48,BG_PALETTE+208));
    assert(REG_WININ==((form_window&~0x1111)|0x0404)); // HUD text/OBJ hidden; BG2 admitted across full screen
    if(!frame) return;
    const int shake=frame<200 ? (frame%2 ? 7 : -8) : 0;
    assert(test_bgs[g_bg_id_background].x==32 && test_bgs[g_bg_id_background].y==-shake);
    assert(test_bgs[g_bg_id_canvas].x==0 && test_bgs[g_bg_id_canvas].y==-shake);
    const int diagonal=frame<=200 ? -1 : std::min((frame-200)*4-1,129);
    const int stage=frame<200 ? (frame%2 ? 0 : 1) : 0;
    const unsigned old=dword(32)+(form_arena*2+stage)*704;
    for(int i=0;i<208;++i) assert(BG_PALETTE[i]==word(old+i*2));
    if(form_initial) {
        for(int i=0;i<144;++i) assert(SPRITE_PALETTE[112+i]==word(old+416+i*2));
        assert(!test_objs[BOSS_OAM_SLOT].hidden && !test_objs[BOSS_OAM_SLOT+1].hidden);
        assert(test_objs[BOSS_OAM_SLOT].y==Camera::y(192)+shake);
        assert(test_objs[BOSS_OAM_SLOT+1].y==Camera::y(144)+shake);
    } else assert(test_objs[BOSS_OAM_SLOT].hidden && test_objs[BOSS_OAM_SLOT+1].hidden);
    if(frame==200) {
        std::copy_n(BG_PALETTE,208,form_center_palette);
        std::copy_n(SPRITE_PALETTE+112,144,form_center_obj);
        form_center_writes=work.palette_writes;
    } else if(frame>200) {
        assert(std::equal(form_center_palette,form_center_palette+208,BG_PALETTE));
        assert(std::equal(form_center_obj,form_center_obj+144,SPRITE_PALETTE+112));
        assert(work.palette_writes==form_center_writes); // no palette writes during ANY dissolve step
    }
    for(int y=0;y<192;++y) for(int x=0;x<256;++x) {
        const int wx=x+32,wy=y+8,tile=wx/4+wy/4;
        const bool incoming=diagonal>=0 &&
            ((tile<=diagonal && (wx+wy)%2==0) || (tile>=128-diagonal && (wx+wy)%2==1));
        const u16 expected=incoming ? word(dword(36)+data[dword(24)+y*256+x]*2) : 0;
        assert(BG_BMP_RAM(CANVAS_BMP_BLOCK)[y*256+x]==expected);
    }
}

void form_change_oracle()
{
    SarielFormChange timeline;SarielFormChangeFrame f;int frames=0,sounds=0,dissolves=0;
    while(timeline.next(f)) {
        ++frames;sounds+=f.sound;
        if(frames<200) assert(f.phase==SarielFormChangeFrame::Shake && f.shake==(frames%2 ? 7 : -8) && f.sound==(frames%4==0));
        else if(frames==200) assert(f.phase==SarielFormChangeFrame::Center && !f.shake && !f.sound);
        else if(frames<=233) {++dissolves;assert(f.diagonal==std::min((frames-200)*4-1,129) && !f.palette);}
        else assert(frames==234 && f.phase==SarielFormChangeFrame::Complete);
    }
    assert(frames==234 && sounds==49 && dissolves==33 && !timeline.next(f));
    const auto asset=read_sariel("nitro:/sariel_form_change.bin");
    assert(sariel_form_change_asset_valid(asset.data(),asset.size()));
    assert(!sariel_form_change_asset_valid(nullptr,asset.size()) && !sariel_form_change_asset_valid(asset.data(),63));
    for(unsigned offset:{0u,4u,8u,12u,16u,20u,24u,28u,32u,36u,40u,44u,48u,52u,56u,60u}) {
        auto bad=asset;bad[offset]^=255;assert(!sariel_form_change_asset_valid(bad.data(),bad.size()));
    }
    for(size_t size:{asset.size()-1,asset.size()+1}) assert(!sariel_form_change_asset_valid(asset.data(),size));
    auto word=[&](unsigned at) {return unsigned(asset[at])|unsigned(asset[at+1])<<8;};
    auto dword=[&](unsigned at) {return word(at)|(word(at+2)<<16);};
    auto bad=asset;bad[dword(24)]=255;assert(!sariel_form_change_asset_valid(bad.data(),bad.size()));
    bad=asset;bad[dword(36)+1]&=127;assert(!sariel_form_change_asset_valid(bad.data(),bad.size()));
    bad=asset;bad[dword(32)+1]|=128;assert(!sariel_form_change_asset_valid(bad.data(),bad.size()));
    const auto blocks=test_heap_count,bytes=test_heap_bytes,objects=test_obj_count,used=test_obj_used;
    const auto hook=test_vblank_hook;unsigned peak=0;
    for(int test=0;test<5;++test) {
        video_bomb_reset();camera.left=test%2 ? 64 : 0;SarielView view;assert(view.begin());
        SarielOpeningState s;s.health.reset(0);s.phase=99;s.checkpoint=true;
        s.arena=test ? test-1 : 0;s.returned=test==1;s.shield=s.dress=2;s.shield_puts=s.dress_puts=2;s.wand=2;
        assert(!view.form_change(SarielOpeningState{}));
        form_view=&view;form_asset=&asset;form_arena=s.arena;form_initial=test==0;form_checked=-1;form_seen=0;
        form_window=REG_WININ;
        std::copy_n(BG_PALETTE+208,48,form_hud_palette);
        form_random=irand_state();form_heaps=test_heap_attempts;form_objects=test_obj_attempts;
        const auto sounds=test_effects.size(),stops=test_effect_stops.size();
        test_vblank_hook=form_change_display_check;
        assert(view.form_change(s));test_vblank_hook=hook;
        assert(form_seen==234 && view.work().form_change_steps==130 && view.work().form_change_frames==233);
        assert(view.work().form_change_bytes==asset.size() && view.work().form_change_peak_upload<=32768);
        assert(view.work().form_change_pixels==256*192); // FULL screen, including the former HUD strip
        peak=std::max(peak,view.work().form_change_peak_upload);
        assert(test_effects.size()==sounds+49 && test_effect_stops.size()==stops);
        for(size_t i=sounds;i<test_effects.size();++i) assert(test_effects[i]==SFX_BOMB_ACTIVE);
        assert(camera.left==32 && test_bgs[3].type==BgType_Bmp16 && !test_bgs[3].x && !test_bgs[3].y);
        assert(REG_WININ==((form_window&~0x1111)|0x0404)); // remain hidden through A6 staging
        for(unsigned i=0;i<256*192;++i) {
            assert(BG_BMP_RAM(4)[i]==word(dword(40)+asset[dword(28)+i]*2));
            assert(!BG_BMP_RAM(CANVAS_BMP_BLOCK)[i] && !g_canvas_target[i]);
        }
        assert(!view.form_change(s));
        SarielOpening next;next.reset();auto &state=const_cast<SarielOpeningState&>(next.state());state=s;
        assert(next.form2_checkpoint() && !next.form2_checkpoint() && next.state().health.hp==9 && next.state().health.total==9 && next.state().phase==100);
        const auto frozen=next;next.update(true);next.update_lasers();assert(!std::memcmp(&frozen,&next,sizeof(next)));
        camera.left=0;canvas_begin_frame();assert(view.compose(next.state()));canvas_buffer_prepare();REG_VCOUNT=192;assert(view.present());assert(camera.left==32);
        assert(REG_WININ==((form_window&~0x1111)|0x0404)); // transition-only checkpoint does not restore early
        // Direct-colour A6 -> indexed gameplay must be pixel-identical. The
        // old arena is completely gone BEFORE its palette is finally replaced.
        const std::vector<u16> direct(BG_BMP_RAM(4),BG_BMP_RAM(4)+256*192);
        assert(view.enable_form2());canvas_begin_frame();assert(view.compose(next.state()));
        canvas_buffer_prepare();REG_VCOUNT=192;assert(view.present());
        assert(test_bgs[3].type==BgType_Bmp8 && test_bgs[3].size==BgSize_B8_512x256);
        assert(REG_WININ==form_window); // restore ONLY when indexed gameplay commits
        for(int y=0;y<192;++y) for(int x=0;x<256;++x) {
            const unsigned index=reinterpret_cast<const u8*>(BG_BMP_RAM(4))[y*512+x+32];
            assert((0x8000|BG_PALETTE[index])==direct[y*256+x]);
        }
        assert(test_heap_attempts==form_heaps && test_obj_attempts==form_objects);
        view.end();assert(test_heap_count==blocks && test_heap_bytes==bytes && test_obj_count==objects && test_obj_used==used);
    }
    { // Navigation/error cleanup before gameplay must restore the EXACT window,
      // not a hard-coded default, and must not leave cached HUD icons hidden.
        const auto original_window=REG_WININ;REG_WININ=0x3939;
        test_vblank_hook=nullptr;camera.snap_center();SarielView view;assert(view.begin());
        SarielOpeningState s;s.phase=99;s.checkpoint=true;s.health.reset(0);
        assert(view.form_change(s) && REG_WININ==0x2c2c);
        view.end();assert(REG_WININ==0x3939);
        assert(test_heap_count==blocks && test_heap_bytes==bytes && test_obj_count==objects && test_obj_used==used);
        REG_WININ=original_window;test_vblank_hook=hook;
    }
    form_view=nullptr;form_asset=nullptr;
    std::fprintf(stderr,"Sariel form change: initial/returned A1 + A2/A3/A4, FULL SCREEN49152-pixel direct-colour checkerboard/each pixel ONCE, HUD hidden at lethal commit through RGB bridge/restored at indexed gameplay,0 outgoing palette changes,199 shakes+49 cues/233 frames/130 steps, exact cleanup/window restoration+RGB->indexed handoff, peak sparse upload=%u, unchanged heap/OBJ passed\n",peak);
}
