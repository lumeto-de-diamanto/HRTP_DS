void form2_controller_oracle()
{
    const int ends[]={140,153,171,180},steps[]={32,24,18,16},intervals[]={56,32,24,20};
    const int old_speed=pellet_speed;pellet_speed=0;player_initialize();shots_initialize();orb_set_position(10000,10000);invincible=true;
    for(int difficulty=0;difficulty<4;++difficulty) for(int full=0;full<2;++full) {
        rank=rank_t(difficulty);initialize_irand(44201+difficulty*71+full);
        SarielOpening boss;boss.start_form2(true);Pellets.init();Pellets.spawn_with_cloud=difficulty%2;
        if(full) for(auto &p:Pellets.p) p.moving=true;
        SarielHorizontalParticle particles[30]{};int r=0,b=0,direction=0,shots=0;
        const auto sounds=test_effects.size(),stops=test_effect_stops.size();
        for(int tick=1;tick<=101+ends[difficulty];++tick) {
            const int logical=tick<=101 ? tick : tick-101;
            const bool boundary=tick==101 || tick==101+ends[difficulty];
            const int out_frame=boundary ? 0 : logical;
            const auto input=irand_state();const CPellets input_pool=Pellets;
            if(logical%7==0) for(auto &p:particles) if(!p.alive) {
                p.x=irand()%640;p.y=irand()%400;p.vx=(irand()%2)*12-6;p.alive=true;p.visible=false;break;
            }
            if(logical%2==0) for(auto &p:particles) if(p.alive) {
                p.x=p.x+p.vx;p.vx=p.vx+(p.vx<0 ? 0.1 : -0.1);
                p.alive=!(p.x<0 || p.x>=640 || std::abs(p.vx)<0.5);p.visible=p.alive;
            }
            if(tick>101 && logical>=100) {
                const int index=logical-100,forward=(640+steps[difficulty]-1)/steps[difficulty];
                const bool returning=index>=forward;const int count=returning ? index-forward : index;
                const int target=returning ? 640-count*steps[difficulty] : count*steps[difficulty];
                Pellets.add_single(320,185,iatan2(215,target-320),112-count*4);++shots;
            }
            if(boundary) ++direction; // source union alias, including pattern0 completion
            if(out_frame%10==0) {
                if(direction==0) {if(r<10) ++r;else direction=1;if(b<6) ++b;}
                else {if(r>0) --r;else direction=0;if(b>0) --b;}
            }
            const auto expected_rng=irand_state();const CPellets expected_pool=Pellets;
            irand_restore(input);Pellets=input_pool;boss.update();const auto after=irand_state();const auto &s=boss.state();
            assert(!std::memcmp(&expected_rng,&after,sizeof(after)) && !std::memcmp(&expected_pool,&Pellets,sizeof(Pellets)));
            assert(s.frame==out_frame && s.pattern==(tick<101 ? 0 : tick<101+ends[difficulty] ? 1 : 2));
            assert(s.phase==100 && s.checkpoint==(tick==101+ends[difficulty]) && s.health.hp==9 && s.health.total==9 && s.hp_displayed==std::min(tick,9));
            assert(s.form2_interval==intervals[difficulty] && s.pulse_r==r && s.pulse_b==b && s.patterns_done==direction);
            for(int i=0;i<30;++i) {
                const auto &a=s.horizontal[i],&p=particles[i];
                assert(a.x==p.x && a.y==p.y && a.vx==p.vx && a.alive==p.alive && a.visible==p.visible);
            }
            int warning=-1;
            if(tick>101 && logical>=53) {
                const int last=(logical-49)/4*4;
                if(last<92) warning=last/4*16+32;
            }
            assert(s.warning_radius==warning && test_effects.size()==sounds && test_effect_stops.size()==stops);
        }
        assert(shots==ends[difficulty]-99);
        const auto frozen=boss;const auto rng=irand_state();boss.update(true);boss.update_lasers();const auto after=irand_state();
        assert(!std::memcmp(&frozen,&boss,sizeof(boss)) && !std::memcmp(&rng,&after,sizeof(rng)));
    }
    {
        SarielOpening boss;boss.start_form2(true);orb_set_position(10000,10000);
        for(int tick=1;tick<=20;++tick) {
            orb_set_position(tick==8 ? 314 : 10000,tick==8 ? 104 : 10000);boss.update();
            if(tick==10 || tick==11 || tick==20) assert(!boss.state().flash);
            if(tick==14) assert(boss.state().flash);
        }
        assert(boss.state().health.hp==8);
    }
    // Actual face/invisible source shield collision and gated bomb damage;
    // death reaches a non-victory phase101, never another form99 transition.
    for(int source=0;source<3;++source) {
        SarielOpening boss;boss.start_form2(true);auto &s=const_cast<SarielOpeningState&>(boss.state());
        s.health.hp=1;s.hp_displayed=1;shots_initialize();orb_set_position(source==0 ? 314 : source==1 ? 304 : 10000,source==0 ? 104 : source==1 ? 144 : 10000);
        const int score=stage_score;boss.update(source==2);
        assert(s.phase==101 && s.checkpoint && !s.health.hp && !s.frame && stage_score==score+60000);
    }
    pellet_speed=old_speed;Pellets.init();orb_set_position(10000,10000);shots_initialize();
    std::puts("Sariel form2:4 ranks/empty+full projectile pools,101-update lead-in +140/153/171/180-update curved sprays,41/54/72/81 shots including zero/negative source speeds, horizontal double/RNG order, warning holds, pulse UNION quirks, hit/death/checkpoints and silent attack cues passed");
}

void form2_render_oracle()
{
    const auto asset=read_sariel("nitro:/sariel_form2.bin"),source=read_sariel("sariel-form2-source.bin"),palette=read_sariel("sariel-form2-palette.bin");
    assert(sariel_form2_asset_valid(asset.data(),asset.size()));
    assert(!sariel_form2_asset_valid(nullptr,asset.size()) && !sariel_form2_asset_valid(asset.data(),63));
    for(unsigned field:{0u,4u,8u,12u,16u,20u,24u,28u,32u,36u,40u,44u,48u,52u,56u,60u}) {
        auto bad=asset;bad[field]^=255;assert(!sariel_form2_asset_valid(bad.data(),bad.size()));
    }
    auto dword=[&](unsigned at) {return unsigned(asset[at])|unsigned(asset[at+1])<<8|unsigned(asset[at+2])<<16|unsigned(asset[at+3])<<24;};
    for(int index:{0,145}) {
        auto bad=asset;bad[dword(48)]=index;assert(!sariel_form2_asset_valid(bad.data(),bad.size()));
    }
    {auto bad=asset;bad[dword(52)+1]|=128;assert(!sariel_form2_asset_valid(bad.data(),bad.size()));}
    const auto blocks=test_heap_count,bytes=test_heap_bytes,objs=test_obj_count,used=test_obj_used;
    camera.snap_center();video_bomb_reset();SarielView view;assert(view.begin());
    const auto heaps=test_heap_attempts,objects=test_obj_attempts;assert(view.begin_form2() && view.enable_form2());
    assert(!view.enable_form2() && !view.begin_form2() && !view.work().intro_pixels && !view.work().form_change_steps);
    SarielOpeningState s;s.phase=100;s.health.reset(9);s.hp_displayed=9;
    const int pulses[][2]={{0,0},{6,6},{10,6},{9,5},{4,0},{0,0}};
    size_t peak_dma=0,peak_combat_dma=0;unsigned count=0;
    std::vector<u16> resident;
    for(const auto &pulse:pulses) for(int state=0;state<4;++state) for(int cam:{0,1,32,64,63}) {
        ++count;camera.left=cam;s.pulse_r=pulse[0];s.pulse_b=pulse[1];s.flash=state&1;
        video_bomb_prepare(state&2,(state&2) ? 60 : -1,0);const bool bomb=video_bomb_inverted();
        auto pal=palette;pal[18]=pal[19]=s.pulse_r;pal[20]=s.pulse_b;
        std::vector<bool> covered(320*192);
        for(int i=0;i<30;++i) {
            const int x=(i*21+count)%640,y=63+(i*11)%335;
            s.horizontal[i]={double(x)+0.75,6.0,y,true,true};
            const int left=(x&7)==7 ? x-7 : x;
            air_particle_reference(covered,source,left,y);
        }
        s.warning_radius=count%3 ? -1 : 48+int(count%10)*16;
        std::vector<bool> circle(256*192);
        if(s.warning_radius>=0) for(int a=0;a<256;++a) {
            const int x=camera.x(polar_x_fast(320,s.warning_radius,a)),y=Camera::y(polar_y_fast(185,s.warning_radius,a));
            if(x>=0 && x<256 && y>=24 && y<192) circle[y*256+x]=true;
        }
        const auto random=irand_state();const auto dma=test_dma_copy_bytes;const auto before=view.work();canvas_begin_frame();assert(view.compose(s));canvas_buffer_prepare();REG_VCOUNT=192;assert(view.present());
        assert(view.work().particle_mask_checks-before.particle_mask_checks<=30 && view.work().particle_pixels-before.particle_pixels<=30);
        const auto after=irand_state();assert(!std::memcmp(&random,&after,sizeof(random)));
        peak_dma=std::max(peak_dma,test_dma_copy_bytes-dma);
        assert(test_bgs[3].type==BgType_Bmp8 && test_bgs[3].size==BgSize_B8_512x256);
        assert(!view.work().form2_pixels && view.work().form2_upload_bytes==320*212);
        if(resident.empty()) resident.assign(BG_BMP_RAM(4),BG_BMP_RAM(4)+65536);
        else {
            assert(std::equal(resident.begin(),resident.end(),BG_BMP_RAM(4)));
            peak_combat_dma=std::max(peak_combat_dma,test_dma_copy_bytes-dma);
        }
        for(int y=0;y<192;++y) for(int x=0;x<256;++x) {
            const int wx=(x+cam)*2,wy=16+y*2;
            int raw[4]={source[wy*640+wx],source[wy*640+wx+1],source[(wy+1)*640+wx],source[(wy+1)*640+wx+1]};
            const u16 bg=average_sariel(pal.data(),raw,s.flash,bomb);
            const unsigned index=reinterpret_cast<const u8*>(BG_BMP_RAM(4))[y*512+x+cam];
            assert(index>0 && index<145 && (0x8000|BG_PALETTE[index])==bg);
            const int white[]={7,7,7,7};
            const u16 ink=circle[y*256+x] ? average_sariel(pal.data(),white,s.flash,bomb) : covered[y*320+cam+x] ? solid_sariel(pal.data(),4,s.flash,bomb) : 0;
            assert(g_canvas_target[y*256+x]==ink && BG_BMP_RAM(CANVAS_BMP_BLOCK)[y*256+x]==ink);
        }
        // Indexed world/shake margins use the source's200-row wrap, not256.
        for(int shake:{-10,10}) for(int y=0;y<192;y+=13) for(int x=0;x<256;x+=17) {
            const int wy=(16+((y-shake+200)%200)*2)%400,wx=(x+cam)*2;
            const int raw[]={source[wy*640+wx],source[wy*640+wx+1],source[(wy+1)*640+wx],source[(wy+1)*640+wx+1]};
            const unsigned index=reinterpret_cast<const u8*>(BG_BMP_RAM(4))[((y-shake)&255)*512+x+cam];
            assert((0x8000|BG_PALETTE[index])==average_sariel(pal.data(),raw,s.flash,bomb));
        }
        const auto work=view.work();canvas_begin_frame();assert(view.compose(s));canvas_buffer_prepare();REG_VCOUNT=192;assert(view.present());
        assert(view.work().form2_pixels==work.form2_pixels && view.work().form2_upload_bytes==work.form2_upload_bytes);
        assert(test_heap_attempts==heaps && test_obj_attempts==objects && view.work().form2_bytes==asset.size());
        assert(test_objs[BOSS_OAM_SLOT].hidden && test_objs[BOSS_OAM_SLOT+1].hidden);
    }
    // Palette-only flashes/pulses/bombs AND camera moves: no background DMA,
    // no background RGB scan. Only bounded effects publish during combat.
    assert(peak_dma<=90000 && peak_combat_dma<=32768);
    for(auto &p:s.horizontal) p={};
    s.warning_radius=-1;video_bomb_reset();
    canvas_begin_frame();assert(view.compose(s));canvas_buffer_prepare();REG_VCOUNT=192;assert(view.present());
    const auto uploads=view.work().form2_upload_bytes;
    for(int hit=0;hit<12;++hit) {
        s.flash=hit%2;s.pulse_r=hit%11;s.pulse_b=hit%7;camera.left=hit%2 ? 0 : 64;
        const auto before=test_dma_copy_bytes;const auto paints=view.work().palette_writes;
        canvas_begin_frame();assert(view.compose(s));canvas_buffer_prepare();REG_VCOUNT=192;assert(view.present());
        assert(test_dma_copy_bytes==before && view.work().palette_writes==paints+145);
        assert(view.work().form2_upload_bytes==uploads && !view.work().form2_pixels && std::equal(resident.begin(),resident.end(),BG_BMP_RAM(4)));
    }
    view.end();video_bomb_reset();camera.snap_center();
    assert(test_heap_count==blocks && test_heap_bytes==bytes && test_obj_count==objs && test_obj_used==used);
    std::fprintf(stderr,"Sariel form2 indexed:120 pulse/flash/bomb/camera fixtures, static resident indices,145-entry palette-only changes/0 RGB scans/0 combat background DMA, solid single-pixel Air-masked particles/unchanged rings+shake+HUD/heap/OBJ; peak entry DMA=%zu combat effects DMA=%zu passed\n",peak_dma,peak_combat_dma);
}
