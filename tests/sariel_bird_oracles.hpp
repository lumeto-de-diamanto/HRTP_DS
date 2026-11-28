// Included in test_sariel.cpp's anonymous namespace. Expectations follow
// b20m.cpp's two-pass bird update and Q4 cross integrator, not port helpers.
void bird_oracle()
{
    player_initialize();shots_initialize();invincible=true;orb_set_position(10000,10000);
    const int old_speed=pellet_speed;pellet_speed=0;
    for(int difficulty=0;difficulty<4;++difficulty) {
        unsigned branches=0;
        for(unsigned trial=1;trial<=128 && branches!=255;++trial) {
            rank=rank_t(difficulty);initialize_irand(trial*2654435761u);for(int i=0;i<7;++i) irand();
            SarielOpening boss;boss.reset(true,true);auto &s=const_cast<SarielOpeningState&>(boss.state());
            s.pattern=2;s.patterns_done=2;s.patterns_until_next=6;
            struct Bird {int x=0,y=0,vx=0,vy=0,hatch=0,cel=0;bool alive=false;} birds[30];
            std::vector<int> eggs_x,eggs_y;int x=0,y=0,vx=0,vy=0,group=0,dir=0;bool visible=false,departing=false;
            const int intervals[]={20,15,10,8};const auto sounds=test_effects.size();
            bool partial_exit=false;
            for(int f=1;f<=400;++f) {
                const auto before=irand_state();
                for(auto &b:birds) if(b.alive && b.hatch) {b.cel=1+(25-b.hatch)/5;--b.hatch;}
                for(auto &b:birds) if(b.alive && !b.hatch) {
                    b.x+=b.vx;b.y+=b.vy;
                    if(b.x<0 || b.x>=640 || b.y<0 || b.y>=400) b.alive=false;
                    else b.cel=6+(f/5)%2;
                }
                auto fly_star=[&]() {
                    if(!visible) return;
                    x+=vx;y+=vy;
                    visible=x>=-512 && x<=10240 && y>=-512 && y<=6400;
                    if(!visible) departing=false;
                };
                if(departing) fly_star();
                if(f==50) {
                    x=5440;y=1024;const int a=irand()%2,b=irand()%2;dir=a*2+b;
                    vx=64-a*128;vy=32-b*64;
                } else if(f>50 && f<200) {
                    vx+=x<5120 ? 1 : -1;vy+=y<2624 ? 1 : -1;x+=vx;y+=vy;visible=true;
                    if(f%intervals[difficulty]==0 && x>=0 && x<=9728 && y>=0 && y<=5888) {eggs_x.push_back(x>>4);eggs_y.push_back(y>>4);}
                } else if(f==200) {
                    if(std::abs(vx)<4) vx=vx<0 ? -4 : 4;
                    if(std::abs(vy)<4) vy=vy<0 ? -4 : 4;
                    int slot=0;
                    for(int i=int(eggs_x.size())-1;i>=0;--i) {
                        const int angle=(irand()&127)+128;
                        birds[slot++]={eggs_x[i],eggs_y[i],(3*Cos8(angle))>>8,(3*Sin8(angle))>>8,25,0,true};
                    }
                    group=irand()%2;branches|=1u<<(dir*2+group);departing=true;fly_star();
                }
                const auto expected_rng=irand_state();irand_restore(before);
                CPellets expected{};expected.init();
                if(f>=200 && f<400 && (f%16==0 || f%16==2)) for(const auto &b:birds) {
                    if(!b.alive || b.hatch) continue;
                    if(!group) expected.add_group(b.x+12,b.y+12,PG_1_AIMED,48);
                    else for(int a=0;a<252;a+=42) expected.add_single(b.x+12,b.y+12,a,64);
                }
                Pellets.init();boss.update();const auto actual_rng=irand_state();assert(!std::memcmp(&expected_rng,&actual_rng,sizeof(actual_rng)));
                assert(s.eggs==int(eggs_x.size()) && s.star_x==x && s.star_y==y && s.star_vx==vx && s.star_vy==vy);
                assert(s.star_visible==visible && s.star_departing==departing && s.bird_group==group);
                assert(s.wand==(f<41 || f>=200 ? 0 : f<55 ? 1 : 2));
                for(int i=0;i<s.eggs;++i) assert(s.egg_x[i]==eggs_x[i] && s.egg_y[i]==eggs_y[i]);
                for(int i=0;i<30;++i) {
                    const auto &a=s.birds[i];const auto &b=birds[i];assert(a.alive==b.alive);
                    if(a.alive) assert(a.x==b.x && a.y==b.y && a.vx==b.vx && a.vy==b.vy && a.hatch==b.hatch && a.cel==b.cel);
                }
                assert(Pellets.alive_count()==expected.alive_count());
                for(int i=0;i<PELLET_COUNT;++i) if(expected.p[i].moving) {
                    const auto &a=Pellets.p[i],&b=expected.p[i];
                    assert(a.cur_left.v==b.cur_left.v && a.cur_top.v==b.cur_top.v && a.velocity.x.v==b.velocity.x.v && a.velocity.y.v==b.velocity.y.v && a.from_group==b.from_group);
                }
                if(f>=200 && visible && (x<0 || x>608*16 || y<0 || y>368*16)) partial_exit=true;
                assert(!s.checkpoint && s.pattern==(f==400 ? 0 : 2) && s.frame==(f==400 ? 0 : f));
            }
            assert(partial_exit && !visible && test_effects.size()==sounds+1 && test_effects.back()==8);
        }
        assert(branches==255);
    }
    for(int quota=1;quota<=6;++quota) {
        SarielOpening boss;boss.reset(true,true);auto &s=const_cast<SarielOpeningState&>(boss.state());s.patterns_until_next=quota;
        const int ends[]={201,521,921,1122,1442,1842};
        for(int f=1;f<=ends[quota-1];++f) {Pellets.init();boss.update();assert(s.checkpoint==(f==ends[quota-1]));}
        assert(s.phase==2 && !s.pattern && !s.frame && !s.patterns_done);
    }
    SarielOpening full;full.reset(true,true);auto &pool=const_cast<SarielOpeningState&>(full.state());
    pool.pattern=2;pool.patterns_until_next=6;
    for(int f=1;f<200;++f) full.update();
    for(auto &b:pool.birds) b={100,100,0,0,10,1,true};
    const auto before_pool=irand_state();for(int i=0;i<pool.eggs+1;++i) irand();const auto expected_pool=irand_state();irand_restore(before_pool);
    full.update();const auto actual_pool=irand_state();assert(!std::memcmp(&expected_pool,&actual_pool,sizeof(actual_pool)));
    for(const auto &b:pool.birds) assert(b.alive && b.x==100 && b.y==100 && b.hatch==9);
    SarielOpening grace;grace.reset(true,true);auto &gs=const_cast<SarielOpeningState&>(grace.state());gs.patterns_until_next=3;
    for(int f=1;f<=920;++f) grace.update(f==920);
    for(int f=921;f<=960;++f) {grace.update();assert(!gs.checkpoint);}
    grace.update();assert(gs.checkpoint && gs.phase==2);
    SarielOpening defeated;defeated.reset(true,true);auto &ds=const_cast<SarielOpeningState&>(defeated.state());ds.pattern=2;ds.patterns_until_next=6;
    for(int f=1;f<=250;++f) defeated.update();
    for(int hit=0;hit<18;++hit) defeated.update(true);
    assert(ds.checkpoint && ds.phase==99 && !ds.health.hp);const auto frozen=defeated;
    defeated.update();defeated.update_lasers();assert(!std::memcmp(&frozen,&defeated,sizeof(defeated)));
    // Original strict14x38 contact, hatch-release update, and early return
    // ordering (all hatch counters decrement before flying slots are tested).
    invincible=false;
    for(int dx:{-8,-7,7,8}) for(int dy:{-24,-23,15,16}) for(int release:{0,1}) {
        player_initialize();player_is_hit=false;SarielOpening boss;boss.reset(true,true);
        auto &s=const_cast<SarielOpeningState&>(boss.state());const auto &p=player_get_state();
        s.birds[0]={p.x_position+dx,p.y_position+dy,0,0,release,1,true};
        s.birds[1]={100,100,1,0,0,6,true};s.birds[2]={100,100,0,0,10,1,true};boss.update();
        const bool hit=dx>-8 && dx<8 && dy>-24 && dy<16;
        assert(player_is_hit==hit && s.birds[0].hatch==0 && s.birds[1].x==(hit ? 100 : 101) && s.birds[2].hatch==9);
    }
    invincible=true;player_is_hit=false;Pellets.init();pellet_speed=old_speed;
    std::puts("Sariel birds: four ranks/all8 launch-direction+volley branches, Q4 ellipse/egg order, exact RNG/spawn velocities,25-frame two-pass hatch/first-flight volleys, aimed+six-ring origins/speeds, strict contact/early-return, partial star fly-off and all6 quota/repeated-ring boundaries passed");
}

void bird_art_oracle()
{
    const auto source=read_sariel("sariel-pages.bin"),pal=read_sariel("sariel-palettes.bin"),shield=read_sariel("BOSS6_1.BOS"),dress=read_sariel("BOSS6_3.BOS"),wand=read_sariel("BOSS6_2.BOS");
    const auto grc=read_sariel("BOSS6GR2.GRC"),star=read_sariel("BOSS6GR3.GRC");
    camera.snap_center();const auto count=test_obj_count,used=test_obj_used,blocks=test_heap_count,bytes=test_heap_bytes;
    SarielView view;assert(view.begin());const auto heaps=test_heap_attempts,objects=test_obj_attempts;
    IndexedOracle indexed;
    std::vector<u8> body(source.begin()+512000,source.end()),page(256000),coverage(320*192);
    for(int i=1;i<=8;++i) {bos_source(body,shield,i%4,304,144);bos_source(body,dress,i%4,280,192);}
    auto commit=[&]() {canvas_buffer_prepare();REG_VCOUNT=192;assert(view.present());};
    SarielOpening boss;boss.reset(true,true);auto &s=const_cast<SarielOpeningState&>(boss.state());
    s.pattern=2;s.patterns_done=2;s.patterns_until_next=6;s.shield_puts=s.dress_puts=8;s.shield=s.dress=0;
    orb_set_position(10000,10000);invincible=true;
    for(int f=1;f<=420;++f) {
        if(f<=400) {
            boss.update();if(f%10==0) bos_source(body,shield,f%40/10,304,144);if(f%15==0) bos_source(body,dress,f%60/15,280,192);
        } else {
            // Maximum pool, overlapping colours, clipped/odd source positions,
            // every hatch/flight cel and all animated background footprints.
            for(int i=0;i<30;++i) s.birds[i]={-15+(i%6)*110+(f&1),67+(i/6)*43+(f&1),0,0,0,(i+f)%8,true};
            s.birds[0].x=310;s.birds[0].y=113;s.birds[1].x=310;s.birds[1].y=113;
            s.star_visible=true;s.star_x=317*16;s.star_y=115*16;s.wand=f%3;s.frame=f;s.pattern=0;
            s.shield=f%4;s.dress=(f/4)%4;bos_source(body,shield,s.shield,304,144);bos_source(body,dress,s.dress,280,192);
        }
        auto state=s;state.flash=f%11==0;const bool bomb=f%19==0;video_bomb_prepare(bomb,bomb ? 60 : -1,f*40);
        const int cameras[]={0,1,32,63,64,32};camera.left=cameras[f%6];
        page=body;std::fill(coverage.begin(),coverage.end(),0);
        for(int cel=0;cel<state.wand;++cel) bos_source(page,wand,cel,296,48);
        auto put=[&](int left,int top,int cel,int ink,bool cross=false) {
            const auto &raw=cross ? star : grc;
            scaled_mask_reference(coverage,raw,left,top,cel,ink,!cross);
        };
        for(const auto &b:state.birds) if(b.alive) put(b.x,b.y,b.cel,15);
        if(state.pattern==2 && state.frame>=50 && state.frame<200) for(int i=state.eggs-1;i>=0;--i) put(state.egg_x[i],state.egg_y[i],0,15);
        if(state.star_visible) put(state.star_x>>4,state.star_y>>4,state.frame%2,2+state.frame%4,true);
        const auto before=view.work();canvas_begin_frame();canvas_playfield_clip(true);assert(view.compose(state));canvas_playfield_clip(false);commit();
        indexed.compose(state);indexed.check();
        unsigned pixels=0;
        for(int y=0;y<192;++y) for(int x=0;x<256;++x) {
            const int wx=(camera.left+x)*2,wy=16+y*2;
            const int samples[]={page[wy*640+wx],page[wy*640+wx+1],page[(wy+1)*640+wx],page[(wy+1)*640+wx+1]};
            u16 actual=sariel_scenery_pixel(x,y);bool foreground=false;
            for(int slot:{BOSS_OAM_SLOT,BOSS_OAM_SLOT+1}) {
                const auto &obj=test_objs[slot];const int px=x-obj.x,py=y-obj.y,side=slot==BOSS_OAM_SLOT ? 64 : 32;
                if(px<0 || py<0 || px>=side || py>=side) continue;
                const auto *tex=reinterpret_cast<const u8*>(obj.gfx);const int index=tex[((py/8)*(side/8)+px/8)*64+py%8*8+px%8];
                if(index) {actual=32768|SPRITE_PALETTE[index];foreground=true;}
            }
            const int ink=coverage[y*320+camera.left+x];
            // Background pixels are independently checked against the indexed
            // fixture below; only foreground pixels use this source RGB value.
            const u16 expected=ink ? solid_sariel(pal.data()+96,ink,state.flash,bomb) : foreground ? average_sariel(pal.data()+96,samples,state.flash,bomb) : 0;
            if(coverage[y*320+camera.left+x]) {++pixels;assert(g_canvas_target[y*256+x]==expected);actual=g_canvas_target[y*256+x];foreground=true;}
            else assert(!g_canvas_target[y*256+x]);
            assert(actual==(foreground ? expected : indexed.color(x,y,state.flash,bomb)));
        }
        assert(view.work().bird_pixels-before.bird_pixels>=pixels && view.work().bird_pixels-before.bird_pixels<=61*256);
        assert(view.work().effect_mask_checks-before.effect_mask_checks<=61*256);
        assert(view.work().source_quad_reads==before.source_quad_reads);
        const auto frozen=view.work();canvas_begin_frame();assert(view.compose(state));commit();
        assert(view.work().background_bytes==frozen.background_bytes && view.work().sprite_bytes==frozen.sprite_bytes && view.work().palette_writes==frozen.palette_writes && view.work().background_stage_pixels==frozen.background_stage_pixels);
        assert(test_heap_attempts==heaps && test_obj_attempts==objects);video_bomb_reset();Pellets.init();
    }
    auto cache=read_sariel("nitro:/sariel_art.bin");
    auto dword=[&](unsigned at) {return unsigned(cache[at])|(unsigned(cache[at+1])<<8)|(unsigned(cache[at+2])<<16)|(unsigned(cache[at+3])<<24);};
    const unsigned footer=dword(88),colors=footer+313888,masks=colors+dword(92)*8;
    for(unsigned field:{0u,4u,8u,12u,16u,20u,24u,28u}) {auto bad=cache;bad[footer+field]^=255;assert(!sariel_art_asset_valid(bad.data(),bad.size()));}
    {auto bad=cache;bad[masks]=16;assert(!sariel_art_asset_valid(bad.data(),bad.size()));}
    {auto bad=cache;bad[colors+1]&=127;assert(!sariel_art_asset_valid(bad.data(),bad.size()));}
    {auto bad=cache;bad[footer+182816]=bad[footer+182817]=255;assert(!sariel_art_asset_valid(bad.data(),bad.size()));}
    view.end();assert(test_obj_count==count && test_obj_used==used && test_heap_count==blocks && test_heap_bytes==bytes);camera.snap_center();
    std::puts("Sariel bird pixels: build-scaled source egg/hatch/flight/star binary masks, solid ink/overlap order/odd+offscreen coordinates, normal/flash/bomb palettes, bounded mask work/frozen replays and unchanged OBJ leases passed");
}
