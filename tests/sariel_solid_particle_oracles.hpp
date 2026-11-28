void solid_particle_oracle()
{
    const auto raw2=read_sariel("sariel-arena2.bin"),raw6=read_sariel("sariel-form2-source.bin");
    const auto pal2=read_sariel("sariel-palettes.bin"),pal6=read_sariel("sariel-form2-palette.bin");
    const auto dress=read_sariel("BOSS6_3.BOS"),shield=read_sariel("BOSS6_1.BOS");
    const auto blocks=test_heap_count,bytes=test_heap_bytes,objects=test_obj_count,used=test_obj_used;
    int fixtures=0,partial=0,hidden=0;size_t peak=0;
    for(bool form2:{false,true}) {
        auto source=form2 ? raw6 : raw2;
        if(!form2) {bos_source(source,dress,0,280,192);bos_source(source,shield,0,304,144);}
        const auto *palette=form2 ? pal6.data() : pal2.data()+96;
        camera.snap_center();video_bomb_reset();SarielView view;assert(view.begin());
        SarielOpeningState s;s.phase=form2 ? 100 : 3;s.arena=form2 ? 0 : 1;s.shield=s.dress=0;s.shield_puts=s.dress_puts=8;
        if(form2) assert(view.begin_form2() && view.enable_form2());
        auto commit=[&]() {canvas_buffer_prepare();REG_VCOUNT=192;assert(view.present(0));};
        canvas_begin_frame();assert(view.compose(s));commit();
        const std::vector<u16> background(BG_BMP_RAM(4),BG_BMP_RAM(4)+65536),hud(BG_PALETTE+208,BG_PALETTE+256);
        const auto heaps=test_heap_attempts,objs=test_obj_attempts;const auto uploads=view.work().form2_upload_bytes;
        // One original native quad of each kind: no Air, partial Air, all Air.
        // Odd X/Y must not produce2/4 dim neighbouring pixels any more.
        for(int category:{0,1,4}) {
            int origin_x=-1,origin_y=-1;
            for(int y=24;y<192 && origin_x<0;++y) for(int x=33;x<288 && origin_x<0;x+=4) {
                const int at=(16+y*2)*640+x*2;
                const int air=int(source[at]==12)+int(source[at+1]==12)+int(source[at+640]==12)+int(source[at+641]==12);
                if(category==1 ? air>0 && air<4 : air==category) {origin_x=x*2;origin_y=16+y*2;}
            }
            assert(origin_x>=0);
            for(int parity=0;parity<4;++parity) for(int mode=0;mode<4;++mode) {
                const int x=origin_x+(parity&1),y=origin_y+(parity>>1);
                s.flash=mode&1;video_bomb_prepare(mode&2,(mode&2) ? 60 : -1,mode*40);
                if(form2) s.horizontal[0]={double(x)+0.75,6.0,y,true,true};
                else s.particles[0]={x,y,0,true,true};
                std::vector<u8> expected(320*192);air_particle_reference(expected,source,x,y);
                const auto frozen=s;const auto random=irand_state();const auto before=view.work();const auto dma=test_dma_copy_bytes;
                canvas_begin_frame();assert(view.compose(s));commit();
                const auto after=irand_state();assert(!std::memcmp(&random,&after,sizeof(after)) && !std::memcmp(&frozen,&s,sizeof(s)));
                assert(view.work().particle_mask_checks==before.particle_mask_checks+1);
                assert(view.work().particle_pixels==before.particle_pixels+unsigned(category!=0));
                assert(view.work().arena2_effect_scan_pixels==before.arena2_effect_scan_pixels);
                assert(view.work().form2_upload_bytes==uploads && !view.work().form2_pixels && !view.work().background_stage_pixels);
                assert(std::equal(background.begin(),background.end(),BG_BMP_RAM(4)) && std::equal(hud.begin(),hud.end(),BG_PALETTE+208));
                const auto ink=solid_sariel(palette,4,s.flash,bool(mode&2));int painted=0;
                for(int py=0;py<192;++py) for(int px=0;px<256;++px) {
                    const u16 color=expected[py*320+px+32] ? ink : 0;
                    assert(g_canvas_target[py*256+px]==color && BG_BMP_RAM(CANVAS_BMP_BLOCK)[py*256+px]==color);painted+=color!=0;
                }
                assert(painted==int(category!=0));partial+=category==1;hidden+=category==0;
                assert(test_heap_attempts==heaps && test_obj_attempts==objs);
                peak=std::max(peak,test_dma_copy_bytes-dma);++fixtures;video_bomb_reset();
            }
        }
        s.horizontal[0]={};s.particles[0]={};canvas_begin_frame();assert(view.compose(s));commit();
        for(int i=0;i<256*192;++i) assert(!g_canvas_target[i] && !BG_BMP_RAM(CANVAS_BMP_BLOCK)[i]);
        view.end();assert(test_heap_count==blocks && test_heap_bytes==bytes && test_obj_count==objects && test_obj_used==used);
    }
    assert(fixtures==96 && partial==32 && hidden==32 && peak<=256);camera.snap_center();
    std::fprintf(stderr,"Sariel solid particles:%d A2/form2 fixtures, original no-Air/partial-Air/full-Air quads+all4 X/Y parities, each visible particle EXACTLY1 full-ink DS pixel/hidden behind non-Air, flash+bomb/VRAM erase/state+RNG freeze/static indexed BG/HUD/heap+OBJ preserved; peak single-particle DMA=%zu passed\n",fixtures,peak);
}
