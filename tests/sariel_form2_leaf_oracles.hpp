
void form2_leaf_controller_oracle()
{
    const int first[]={140,153,171,180},twice[]={161,187,223,241},steps[]={32,24,18,16};
    const int old_speed=pellet_speed;
    player_initialize();shots_initialize();orb_set_position(10000,10000);invincible=true;player_is_hit=false;
    unsigned phases=0;
    for(int difficulty=0;difficulty<4;++difficulty) for(bool cloud:{false,true}) {
        rank=rank_t(difficulty);pellet_speed=cloud ? -15 : 20;initialize_irand(72841+difficulty*37+cloud);
        SarielOpening boss;boss.start_form2(true,false,false,true);Pellets.init();Pellets.spawn_with_cloud=cloud;
        const int lead=101+first[difficulty]+104+twice[difficulty];
        for(int tick=1;tick<=lead;++tick) {boss.update();assert(!boss.state().checkpoint);Pellets.update(true);}
        const auto begin=boss.state();assert(begin.pattern==4 && !begin.frame && begin.spray_step==steps[difficulty]);
        for(const auto &l:begin.leaves) assert(!l.flag && !l.visible);
        SarielHorizontalParticle particles[30];std::copy(std::begin(begin.horizontal),std::end(begin.horizontal),particles);
        Form2LeafReference ref;int r=begin.pulse_r,b=begin.pulse_b,direction=begin.patterns_done;
        const auto sounds=test_effects.size(),stops=test_effect_stops.size();
        for(int f=1;f<=301;++f) {
            const auto random=irand_state();const auto pool=Pellets;
            if(f%7==0) for(auto &p:particles) if(!p.alive) {
                p={double(irand()%640),0.0,irand()%400,true,false};p.vx=(irand()%2)*12-6;break;
            }
            if(f%2==0) for(auto &p:particles) if(p.alive) {
                p.x+=p.vx;p.vx+=p.vx<0 ? 0.1 : -0.1;
                p.alive=p.x>=0 && p.x<640 && std::abs(p.vx)>=0.5;p.visible=p.alive;
            }
            assert(!ref.tick(f,steps[difficulty]));
            const int out_frame=f==301 ? 0 : f;
            if(!out_frame) ++direction;
            if(out_frame%10==0) {
                if(!direction) {if(r<10) ++r;else direction=1;if(b<6) ++b;}
                else {if(r>0) --r;else direction=0;if(b>0) --b;}
            }
            const auto spawn_rng=irand_state();
            if(out_frame) Pellets.update(true);
            const auto moved=Pellets;const auto end_rng=irand_state();
            irand_restore(random);Pellets=pool;boss.update();const auto actual_rng=irand_state();const auto &s=boss.state();
            assert(!std::memcmp(&spawn_rng,&actual_rng,sizeof(actual_rng)) && !std::memcmp(&pool,&Pellets,sizeof(Pellets)));
            ref.check(s);
            assert(s.pattern==(out_frame ? 4 : 5) && s.frame==out_frame && s.checkpoint==!out_frame && s.phase==100 && s.health.hp==9);
            assert(s.pulse_r==r && s.pulse_b==b && s.patterns_done==direction && !s.flash && !player_is_hit);
            assert(s.warning_radius==begin.warning_radius && !s.ray_visible && s.spray_step==steps[difficulty]);
            for(int i=0;i<30;++i) {
                const auto &a=s.horizontal[i],&p=particles[i];
                assert(a.x==p.x && a.vx==p.vx && a.y==p.y && a.alive==p.alive && a.visible==p.visible);
                phases|=1u<<s.leaves[i].flag;
            }
            assert(test_effects.size()==sounds && test_effect_stops.size()==stops);
            if(out_frame) Pellets.update(true);
            const auto after=irand_state();assert(!std::memcmp(&end_rng,&after,sizeof(after)) && !std::memcmp(&moved,&Pellets,sizeof(Pellets)));
        }
        assert(ref.spawned==300/steps[difficulty]);
        const auto frozen=boss;const auto random=irand_state();boss.update(true);boss.update_lasers();const auto after=irand_state();
        assert(!std::memcmp(&frozen,&boss,sizeof(boss)) && !std::memcmp(&random,&after,sizeof(after)));
    }
    assert((phases&0x7f)==0x7f); // all actual source states reached, not only synthetic fixtures
    // Source spawns BEFORE freeing and ignores full pools without RNG draws.
    {
        SarielOpening boss;boss.start_form2(true,true,true,true);auto &s=const_cast<SarielOpeningState&>(boss.state());
        s.pattern=4;s.frame=15;s.spray_step=16;
        for(auto &p:s.horizontal) p={320.0,6.0,120,true,true};
        for(auto &p:s.leaves) {p.flag=SarielLeaf::Leaf;p.x=1000;p.y=4009;p.vy=1;}
        const auto random=irand_state();boss.update();const auto after=irand_state();
        assert(!std::memcmp(&random,&after,sizeof(after)));for(const auto &p:s.leaves) assert(!p.flag && !p.visible);
        s.frame=31;boss.update();assert(s.leaves[0].flag==SarielLeaf::Spark);
        for(int i=1;i<30;++i) assert(!s.leaves[i].flag);
    }
    { // An odd-frame spawn consumes draws but cannot move/render/collide yet.
        SarielOpening boss;boss.start_form2(true,true,true,true);auto &s=const_cast<SarielOpeningState&>(boss.state());
        s.pattern=4;s.frame=2;s.spray_step=3;for(auto &p:s.horizontal) p={320.0,6.0,120,true,true};
        Form2LeafReference ref;const auto random=irand_state();ref.tick(3,3);const auto expected=irand_state();
        irand_restore(random);boss.update();const auto actual=irand_state();ref.check(s);
        assert(!std::memcmp(&expected,&actual,sizeof(actual)) && !s.leaves[0].visible && s.leaves[0].cel==-1);
        ref.tick(4,3);boss.update();ref.check(s);
    }
    // Collision keeps strict decimal Y and truncated-integer X boundaries,
    // only on even updates and only in falling-leaf state; no Orb/shot deflect.
    for(bool grace:{false,true}) for(bool even:{false,true})
    for(int dx:{-1,0,9,10,239,240,249}) for(int y:{3679,3680,3681,3919,3920,3921}) {
        player_initialize();invincible=grace;player_is_hit=false;
        SarielOpening boss;boss.start_form2(true,true,true,true);auto &s=const_cast<SarielOpeningState&>(boss.state());
        s.pattern=4;s.frame=even ? 1 : 0;s.spray_step=16;
        auto &l=s.leaves[0];l.flag=SarielLeaf::Leaf;l.x=player_get_state().x_position*10+dx;l.y=y;
        boss.update();assert(player_is_hit==(even && !grace && dx>=10 && dx<=239 && y>3680 && y<3920));
    }
    invincible=false;player_is_hit=false;
    { // Render-before-increment: splash2 holds across the odd frame, then
      // SPLASH_DONE assigns velocity and immediately renders/collides as leaf.
        SarielOpening boss;boss.start_form2(true,true,true,true);auto &s=const_cast<SarielOpeningState&>(boss.state());
        s.pattern=4;s.frame=3;s.spray_step=16;auto &l=s.leaves[0];
        l.flag=4;l.x=(player_get_state().x_position+1)*10;l.y=3700;
        boss.update();assert(l.flag==5 && l.cel==5 && !player_is_hit);
        const auto held=l;boss.update();assert(!std::memcmp(&held,&l,sizeof(l)) && !player_is_hit);
        boss.update();assert(l.flag==6 && l.cel==2 && l.vx==2 && l.vy>=3 && l.vy<=4 && player_is_hit);
    }
    invincible=true;player_is_hit=false;
    // Explicit long-horizon oscillation/slot order/offscreen/expiry model;
    // the public review still stops at301, so rewind ONLY this test clock.
    {
        SarielOpening boss;boss.start_form2(true,true,true,true);auto &s=const_cast<SarielOpeningState&>(boss.state());
        s.pattern=4;s.spray_step=32000;Form2LeafReference ref;
        for(int i=0;i<30;++i) {
            auto &l=s.leaves[i];auto &r=ref.p[i];l.flag=r.flag=6;l.x=r.x=i*230-200;
            l.y=r.y=640+i*100;l.vx=r.vx=i%2 ? -20 : 20;l.vy=r.vy=i%5-1;
        }
        for(int tick=1;tick<=1200;++tick) {
            const int f=tick%2 ? 1 : 2;s.frame=f-1;
            const auto random=irand_state();ref.tick(f,32000);const auto expected=irand_state();irand_restore(random);
            boss.update();const auto actual=irand_state();ref.check(s);assert(!std::memcmp(&expected,&actual,sizeof(actual)));
        }
        for(const auto &l:s.leaves) assert(!l.flag);
    }
    for(int f:{16,300,301}) for(bool lethal:{false,true}) {
        SarielOpening boss;boss.start_form2(true,true,true,true);auto &s=const_cast<SarielOpeningState&>(boss.state());
        s.pattern=4;s.frame=f-1;s.spray_step=16;s.health.hp=lethal ? 1 : 9;s.pulse_r=5;s.pulse_b=3;
        boss.update(true);assert(s.health.hp==(lethal ? 0 : 8) && s.phase==(lethal ? 101 : 100) && s.checkpoint==(lethal || f==301));
        if(f==300 || f==301) assert(!s.flash);
        if(f==301) assert(!s.frame && s.pattern==5 && s.pulse_r==4 && s.pulse_b==2);
    }
    pellet_speed=old_speed;Pellets.init();player_initialize();invincible=true;player_is_hit=false;shots_initialize();orb_set_position(10000,10000);
    std::puts("Sariel form2 leaves: all ranks/live double-spray handoff/301 updates, union intervals32/24/18/16,9/12/16/18 sparks, decimal trajectories/all7 states/two-pass ordered RNG/half-rate clocks, full+odd-spawn pools, strict collision+grace,1200-step oscillation/expiry, hit/pulse/death and frozen non-victory sparse-leaf limit passed");
}

void form2_leaf_render_oracle()
{
    const auto raw=read_sariel("sariel-leaf-native.bin"),splash=read_sariel("BOSS6GR4.GRC"),palette=read_sariel("sariel-form2-palette.bin");
    const auto blocks=test_heap_count,bytes=test_heap_bytes,objects=test_obj_count,used=test_obj_used;
    camera.snap_center();video_bomb_reset();SarielView view;assert(view.begin() && view.begin_form2() && view.enable_form2());
    const auto heaps=test_heap_attempts,objs=test_obj_attempts;SarielOpeningState s;s.phase=100;s.pattern=4;
    std::vector<u16> resident;size_t peak=0;unsigned cels=0;int checks=0;
    const int xs[]={-1,0,9,10,639,640,3199,3200,6079,6319,6320};
    const int ys[]={0,589,610,639,640,1200,1609,3671,3919,3920,4009};
    for(int fixture=0;fixture<6;++fixture) for(int cam:{0,32,64}) for(int state=0;state<4;++state) {
        camera.left=cam;s.flash=state&1;s.pulse_r=(fixture+cam)%11;s.pulse_b=(fixture+cam)%7;
        video_bomb_prepare(state&2,(state&2) ? 60 : -1,0);const bool bomb=video_bomb_inverted();
        auto pal=palette;pal[18]=pal[19]=s.pulse_r;pal[20]=s.pulse_b;std::vector<bool> ink(320*192);
        for(int i=0;i<30;++i) {
            auto &l=s.leaves[i];l.cel=(i+fixture)%6;l.x=xs[(i+fixture)%11];l.y=ys[(i*7+fixture)%11];l.flag=6;
            l.visible=l.x>=0 && l.x<6320 && l.y>=0 && l.y<3920;
            if(!l.visible) continue;
            cels|=1u<<l.cel;
            const int size=l.cel<3 ? 4 : 16,offset=l.cel<3 ? 0 : -12;
            const int x=l.x/10+offset,y=l.y/10+offset,left=x/2-int(x<0 && x%2!=0),top=y/2-int(y<0 && y%2!=0)-8;
            for(int dy=0;dy<size;++dy) for(int dx=0;dx<size;++dx) {
                bool covered=false;
                for(int sy=0;sy<2;++sy) for(int sx=0;sx<2;++sx) {
                    const int bit=dx*2+sx,row=dy*2+sy;
                    covered|=l.cel<3 ? bool(raw[l.cel*8+row]&(128>>bit)) : bool(splash[64+(l.cel-3)*128+row*4+bit/8]&(128>>(bit%8)));
                }
                if(covered && left+dx>=0 && left+dx<320 && top+dy>=24 && top+dy<192) ink[(top+dy)*320+left+dx]=true;
            }
        }
        const auto random=irand_state();const auto dma=test_dma_copy_bytes;const auto work=view.work().form2_leaf_checks;
        canvas_begin_frame();assert(view.compose(s));canvas_buffer_prepare();REG_VCOUNT=192;assert(view.present());const auto after=irand_state();
        assert(!std::memcmp(&random,&after,sizeof(after)) && view.work().form2_leaf_checks-work<=30*256);
        if(resident.empty()) resident.assign(BG_BMP_RAM(4),BG_BMP_RAM(4)+65536);
        else {assert(std::equal(resident.begin(),resident.end(),BG_BMP_RAM(4)));peak=std::max(peak,test_dma_copy_bytes-dma);}
        assert(!view.work().form2_pixels && view.work().form2_upload_bytes==320*212 && REG_WININ==0x1919);
        const auto white=solid_sariel(pal.data(),7,s.flash,bomb);
        for(int y=0;y<192;++y) for(int x=0;x<256;++x) {
            const u16 expected=ink[y*320+x+cam] ? white : 0;
            assert(g_canvas_target[y*256+x]==expected && BG_BMP_RAM(CANVAS_BMP_BLOCK)[y*256+x]==expected);
        }
        assert(test_heap_attempts==heaps && test_obj_attempts==objs);++checks;
    }
    assert(cels==63 && peak<=60000);
    for(auto &l:s.leaves) l.visible=false;
    canvas_begin_frame();assert(view.compose(s));canvas_buffer_prepare();REG_VCOUNT=192;assert(view.present());
    for(int i=0;i<256*192;++i) assert(!g_canvas_target[i] && !BG_BMP_RAM(CANVAS_BMP_BLOCK)[i]);
    s.leaves[0].visible=true;s.leaves[0].cel=6;assert(!view.compose(s));view.end();video_bomb_reset();camera.snap_center();
    assert(test_heap_count==blocks && test_heap_bytes==bytes && test_obj_count==objects && test_obj_used==used);
    std::fprintf(stderr,"Sariel form2 leaf pixels: %d independent raw-BMP/GRC fixtures/all6 cels, opaque white7/decimal truncation/odd positions/camera+HUD+native clipping/flash+pulse+bomb+erase cleanup,0 combat background scans/uploads/no heap or OBJ leases; peak effects DMA=%zu passed\n",checks,peak);
}
