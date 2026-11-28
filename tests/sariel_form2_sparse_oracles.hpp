void form2_sparse_controller_oracle()
{
    const int first[]={140,153,171,180},twice[]={161,187,223,241},steps[]={32,24,18,16};
    const int old_speed=pellet_speed;
    player_initialize();invincible=true;player_is_hit=false;shots_initialize();orb_set_position(10000,10000);
    bool changed=false,expired=false;
    for(int difficulty=0;difficulty<4;++difficulty) for(bool cloud:{false,true}) {
        rank=rank_t(difficulty);pellet_speed=cloud ? 20 : -15;initialize_irand(919873+difficulty*13+cloud);
        SarielOpening boss;boss.start_form2(true,false,false,false,true);Pellets.init();Pellets.spawn_with_cloud=cloud;
        const int lead=101+first[difficulty]+104+twice[difficulty];
        for(int tick=1;tick<=lead;++tick) {boss.update();assert(!boss.state().checkpoint);Pellets.update(true);}
        const auto begin=boss.state();assert(begin.pattern==4 && !begin.frame);
        SarielHorizontalParticle particles[30];std::copy(std::begin(begin.horizontal),std::end(begin.horizontal),particles);
        Form2LeafReference ref;int r=begin.pulse_r,b=begin.pulse_b,direction=begin.patterns_done;
        const auto sounds=test_effects.size(),stops=test_effect_stops.size();
        for(int tick=1;tick<=502;++tick) {
            const bool sparse=tick>301;const int f=sparse ? tick-301 : tick;
            const bool boundary=tick==301 || tick==502;const auto previous=boss.state();
            const auto random=irand_state();const auto pool=Pellets;
            if(f%7==0) for(auto &p:particles) if(!p.alive) {
                p={double(irand()%640),0.0,irand()%400,true,false};p.vx=(irand()%2)*12-6;break;
            }
            if(f%2==0) for(auto &p:particles) if(p.alive) {
                p.x+=p.vx;p.vx+=p.vx<0 ? 0.1 : -0.1;
                p.alive=p.x>=0 && p.x<640 && std::abs(p.vx)>=0.5;p.visible=p.alive;
            }
            assert(!ref.tick(f,sparse ? 500 : steps[difficulty]));
            const int frame=boundary ? 0 : f;
            if(boundary) ++direction;
            if(frame%10==0) {
                if(!direction) {if(r<10) ++r;else direction=1;if(b<6) ++b;}
                else {if(r>0) --r;else direction=0;if(b>0) --b;}
            }
            const auto attack_rng=irand_state();if(tick<502) Pellets.update(true);
            const auto moved=Pellets;const auto end_rng=irand_state();
            irand_restore(random);Pellets=pool;boss.update();const auto actual=irand_state();const auto &s=boss.state();ref.check(s);
            assert(!std::memcmp(&attack_rng,&actual,sizeof(actual)) && !std::memcmp(&pool,&Pellets,sizeof(Pellets)));
            assert(s.phase==100 && s.pattern==(tick<301 ? 4 : tick<502 ? 5 : 6) && s.frame==frame && s.checkpoint==(tick==502));
            assert(s.health.hp==9 && s.hp_displayed==9 && s.pulse_r==r && s.pulse_b==b && s.patterns_done==direction && !s.flash && !player_is_hit);
            assert(s.spray_step==steps[difficulty] && s.warning_radius==begin.warning_radius && !s.ray_visible);
            for(int i=0;i<30;++i) {
                const auto &a=s.horizontal[i],&p=particles[i];
                assert(a.x==p.x && a.vx==p.vx && a.y==p.y && a.alive==p.alive && a.visible==p.visible);
                const auto &l=s.leaves[i],&old=previous.leaves[i];
                if(sparse) {
                    assert(l.flag!=SarielLeaf::Spark || old.flag==SarielLeaf::Spark); // no replacement sparks
                    changed|=l.flag!=old.flag || l.x!=old.x || l.y!=old.y;
                    expired|=old.flag && !l.flag;
                }
            }
            if(sparse) assert(ref.spawned==300/steps[difficulty]);
            // Dense301 -> sparse1 are BOTH odd: retain the last even ink and
            // avoid advancing by a synthetic global parity on the new clock.
            if(tick==302) assert(!std::memcmp(s.leaves,previous.leaves,sizeof(s.leaves)));
            assert(test_effects.size()==sounds && test_effect_stops.size()==stops);
            if(tick<502) Pellets.update(true);
            const auto after=irand_state();assert(!std::memcmp(&end_rng,&after,sizeof(after)) && !std::memcmp(&moved,&Pellets,sizeof(Pellets)));
        }
        const auto frozen=boss;const auto random=irand_state();boss.update(true);boss.update_lasers();const auto after=irand_state();
        assert(!std::memcmp(&frozen,&boss,sizeof(boss)) && !std::memcmp(&random,&after,sizeof(after)));
    }
    assert(changed && expired);
    // A synthetic full pool stresses simultaneous transitions, bounce RNG and
    // frees in source SLOT order without ever consuming a spawn draw.
    for(int mode=0;mode<3;++mode) {
        SarielOpening boss;boss.start_form2(true,true,true,true,true);auto &s=const_cast<SarielOpeningState&>(boss.state());
        s.pattern=5;s.spray_step=1;Form2LeafReference ref;
        for(auto &p:s.horizontal) p={320.0,6.0,120,true,true};
        for(int i=0;i<30;++i) {
            auto &a=s.leaves[i];auto &b=ref.p[i];a.flag=b.flag=mode==0 ? 5 : 6;
            a.x=b.x=800+i*140;a.y=b.y=mode==2 ? 4009 : 700+i*90;
            a.vx=b.vx=i%2 ? -20 : 20;a.vy=b.vy=mode==2 ? 1 : -1;
        }
        for(int f=1;f<=201;++f) {
            // Keep the common particle pool full, but still run its real pass.
            for(auto &p:s.horizontal) p={320.0,6.0,120,true,true};
            const auto random=irand_state();ref.tick(f,500);const auto expected=irand_state();irand_restore(random);
            boss.update();const auto actual=irand_state();ref.check(s);
            assert(!std::memcmp(&expected,&actual,sizeof(actual)) && !ref.spawned);
            assert(s.checkpoint==(f==201) && s.pattern==(f==201 ? 6 : 5));
        }
    }
    // Existing empty slots stay empty even on multiples of the old dense
    // interval; neither frame200 nor the final frame0 reset spawns anything.
    {
        SarielOpening boss;boss.start_form2(true,true,true,true,true);auto &s=const_cast<SarielOpeningState&>(boss.state());
        s.pattern=5;s.spray_step=1;
        for(int f=1;f<=201;++f) {
            for(auto &p:s.horizontal) p={320.0,6.0,120,true,true};
            const auto random=irand_state();boss.update();const auto after=irand_state();assert(!std::memcmp(&random,&after,sizeof(after)));
            for(const auto &p:s.leaves) assert(!p.flag && !p.visible);
        }
        assert(s.pattern==6 && !s.frame && s.checkpoint);
    }
    // Continuous hit grace/flash clock across the dense->sparse boundary; the
    // pulse's frame0/10 palette restoration must still override the flash.
    {
        SarielOpening boss;boss.start_form2(true,true,true,true,true);auto &s=const_cast<SarielOpeningState&>(boss.state());
        s.pattern=4;s.frame=300;s.spray_step=24;boss.update(true);
        assert(s.pattern==5 && !s.checkpoint && !s.frame && s.health.hp==8 && !s.flash);
        for(int f=1;f<=45;++f) {
            boss.update();assert(s.health.hp==8 && s.health.invincible==(f<=40));
            const bool flash=f<40 && f%10!=0 && (f%4==2 || (f%4==3 && (f-1)%10!=0));
            assert(s.flash==flash);
        }
    }
    for(bool grace:{false,true}) for(int f:{1,2,200,201}) {
        player_initialize();invincible=grace;player_is_hit=false;
        SarielOpening boss;boss.start_form2(true,true,true,true,true);auto &s=const_cast<SarielOpeningState&>(boss.state());
        s.pattern=5;s.frame=f-1;s.spray_step=1;auto &l=s.leaves[0];l.flag=6;l.x=(player_get_state().x_position+1)*10;l.y=3700;
        boss.update();assert(player_is_hit==(!grace && f%2==0) && l.flag==6 && l.x==(player_get_state().x_position+1)*10);
        assert(s.checkpoint==(f==201));
    }
    invincible=true;player_is_hit=false;
    for(int f:{2,200,201}) for(bool lethal:{false,true}) {
        SarielOpening boss;boss.start_form2(true,true,true,true,true);auto &s=const_cast<SarielOpeningState&>(boss.state());
        s.pattern=5;s.frame=f-1;s.health.hp=lethal ? 1 : 9;s.pulse_r=5;s.pulse_b=3;
        boss.update(true);assert(s.health.hp==(lethal ? 0 : 8) && s.phase==(lethal ? 101 : 100) && s.checkpoint==(lethal || f==201));
        if(f>=200) assert(!s.flash);
        if(f==201) assert(s.pattern==6 && !s.frame && s.pulse_r==4 && s.pulse_b==2);
    }
    pellet_speed=old_speed;Pellets.init();player_initialize();invincible=true;player_is_hit=false;shots_initialize();orb_set_position(10000,10000);
    std::puts("Sariel form2 sparse leaves:4 ranks/clouds, real301+201-update continuation/0 new sparks, retained decimal motion/cels/odd-boundary hold+slot-ordered transitions/bounces/expiry, full+empty pools, live horizontal/RNG/projectile/pulse clocks, continuous hit grace/collisions/death and frozen non-victory combined-spray limit passed");
}

void form2_sparse_render_oracle()
{
    const auto raw=read_sariel("sariel-leaf-native.bin"),splash=read_sariel("BOSS6GR4.GRC");
    const auto source=read_sariel("sariel-form2-source.bin"),palette=read_sariel("sariel-form2-palette.bin");
    const auto blocks=test_heap_count,bytes=test_heap_bytes,objects=test_obj_count,used=test_obj_used;
    camera.snap_center();video_bomb_reset();SarielView view;assert(view.begin() && view.begin_form2() && view.enable_form2());
    const auto heaps=test_heap_attempts,objs=test_obj_attempts;
    initialize_irand(721099);SarielOpening boss;boss.start_form2(true,true,true,true,true);
    auto &state=const_cast<SarielOpeningState&>(boss.state());state.pattern=4;state.spray_step=24;
    std::vector<u16> resident;size_t peak=0;int checks=0;bool falling=false;
    for(int tick=1;tick<=502;++tick) {
        boss.update();if(tick!=300 && tick!=302 && tick!=303 && tick!=333 && tick!=365 && tick!=401 && tick!=501 && tick!=502) continue;
        for(int cam:{0,32,64}) for(int mode=0;mode<4;++mode) {
            camera.left=cam;auto s=boss.state();s.pulse_r=tick%11;s.pulse_b=tick%7;s.flash=mode&1;
            video_bomb_prepare(mode&2,(mode&2) ? 60 : -1,0);const bool bomb=video_bomb_inverted();
            auto pal=palette;pal[18]=pal[19]=s.pulse_r;pal[20]=s.pulse_b;
            std::vector<bool> touched(320*192),ink(320*192);
            for(const auto &p:s.horizontal) if(p.alive && p.visible) {
                int left=int(p.x);if((left&7)==7) left-=7;
                air_particle_reference(touched,source,left,p.y);
            }
            for(const auto &l:s.leaves) if(l.visible) {
                falling|=l.cel==1 || l.cel==2;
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
            const auto random=irand_state();const auto dma=test_dma_copy_bytes;
            canvas_begin_frame();assert(view.compose(s));canvas_buffer_prepare();REG_VCOUNT=192;assert(view.present());const auto after=irand_state();
            assert(!std::memcmp(&random,&after,sizeof(after)));
            if(resident.empty()) resident.assign(BG_BMP_RAM(4),BG_BMP_RAM(4)+65536);
            else {assert(std::equal(resident.begin(),resident.end(),BG_BMP_RAM(4)));peak=std::max(peak,test_dma_copy_bytes-dma);}
            assert(!view.work().form2_pixels && view.work().form2_upload_bytes==320*212 && REG_WININ==0x1919);
            const auto white=solid_sariel(pal.data(),7,s.flash,bomb);
            for(int y=0;y<192;++y) for(int x=0;x<256;++x) {
                const u16 expected=ink[y*320+x+cam] ? white : touched[y*320+x+cam] ? solid_sariel(pal.data(),4,s.flash,bomb) : 0;
                assert(g_canvas_target[y*256+x]==expected && BG_BMP_RAM(CANVAS_BMP_BLOCK)[y*256+x]==expected);
            }
            assert(test_heap_attempts==heaps && test_obj_attempts==objs);++checks;
        }
    }
    assert(peak<=32768 && falling);view.end();video_bomb_reset();camera.snap_center();
    assert(test_heap_count==blocks && test_heap_bytes==bytes && test_obj_count==objects && test_obj_used==used);
    std::fprintf(stderr,"Sariel sparse leaf pixels: %d live dense/sparse/odd-boundary/final fixtures, independent original masks+native Air layering/flash+pulse+bomb/3 cameras/HUD+erase cleanup,0 combat background RGB scans/uploads/no heap or OBJ leases; peak effects DMA=%zu passed\n",checks,peak);
}
