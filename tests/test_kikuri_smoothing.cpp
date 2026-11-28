// Included by the actual GPU harness. Uses supplied sprite pixels, independent
// rational motion and column reconstruction, not production rendering helpers.
void smooth_combat(KikuriView &view,const std::vector<u8> &source,const std::vector<u8> &sprites)
{
    const auto saved_rank=rank;const bool saved_invincible=invincible;const int score=stage_score;
    const auto heap=test_heap_attempts,objects=test_obj_attempts;
    std::vector<u16> expected(256*192);std::vector<u8> world(320*24);
    int births=0,falls=0,intermediate=0,ascent=0,draws=0;unsigned remainders=0,patterns=0;
    auto publish=[&](const KikuriPhase1State &state) {
        auto display=state;for(auto &laser:display.lasers) laser={}; // lasers have a separate full pixel oracle
        std::fill(expected.begin(),expected.end(),0);
        auto paint=[&](int x,int y,int p) {
            if(!p || x<0 || x>=256 || y<24 || y>=192) return;
            const int raw=(p+15)&15;
            expected[y*256+x]=0x8000|RGB15(component(source,raw,0,display.flash,display.lightball_step)>>3,
                component(source,raw,1,display.flash,display.lightball_step)>>3,
                component(source,raw,2,display.flash,display.lightball_step)>>3);
        };
        for(int i=0;i<10;++i) {
            const auto &t=state.tears[i];const auto &m=state.tear_motion[i];
            if(t.frame==1 && t.visible) {
                const int left=kikuri_visual_axis(t.left,m.from_left,m.to_left,m);
                const int top=kikuri_visual_axis(t.top,m.from_top,m.to_top,m);
                for(int y=0;y<8;++y) for(int x=0;x<8;++x)
                    paint(half_floor(left)-camera.left+x,top/2-8+y,sprites[768+y*8+x]);
                ++falls;
            } else if(t.frame>=2 && t.frame<75) {
                ripple_oracle(world,sprites,t.left,t.frame);
                for(int y=0;y<24;++y) for(int x=0;x<256;++x)
                    paint(x,168+y,world[y*320+camera.left+x]);
            }
        }
        for(int i=0;i<2;++i) {
            const auto soul=kikuri_visual_soul(state,i);if(!soul.visible) continue;
            for(int y=0;y<16;++y) for(int x=0;x<16;++x)
                paint(half_floor(soul.left)-camera.left+x,soul.top/2-8+y,sprites[soul.shown_image*256+y*16+x]);
            const auto &m=state.soul_motion[i];
            intermediate+=m.frame>0 && m.frame<m.duration;remainders|=1u<<(soul.left&7);
        }
        const auto frozen=state;const auto random=irand_state();
        view.prepare_combat(display);canvas_begin_frame();canvas_playfield_clip(true);view.draw_combat(display);
        canvas_playfield_clip(false);canvas_buffer_prepare();REG_VCOUNT=192;assert(view.present_combat());
        const auto actual=composed_souls();
        if(actual!=expected) std::fprintf(stderr,"Kikuri smoothing mismatch: rank%d phase%d frame%d pattern%d cam%d\n",int(rank),state.phase,state.frame,state.pattern,camera.left);
        assert(actual==expected);
        assert(!std::memcmp(&frozen,&state,sizeof(state)));const auto after=irand_state();assert(!std::memcmp(&random,&after,sizeof(random)));
        assert(test_heap_attempts==heap && test_obj_attempts==objects);++draws;
    };
    // Rendering has no rank branch. Controller tests retain all four ranks
    // through eight cycles; one complete Lunatic replay covers these pixels.
    for(int difficulty:{3}) {
        rank=static_cast<rank_t>(difficulty);player_initialize();invincible=true;shots_initialize();orb_set_position(10000,10000);Pellets.init();
        KikuriPhase1 boss;boss.reset(true,true,true);
        for(int hit=0;hit<4;++hit) {boss.update(true);for(int f=0;f<41;++f) boss.update();}
        for(int f=0;f<100;++f) boss.update();
        assert(boss.state().phase==4);
        int tick=0;
        do {
            assert(++tick<6000);const auto before=boss.state();Pellets.init();boss.update();boss.update_lasers();
            const auto &s=boss.state();assert(!s.checkpoint && !player_is_hit);
            bool born=false;
            for(int i=0;i<10;++i) if(s.tears[i].generation!=before.tears[i].generation) {
                ++births;born=true;const auto &m=s.tear_motion[i];bool origin=false;
                for(int soul=0;soul<2;++soul) {
                    const auto visible=kikuri_visual_soul(s,soul);
                    origin|=m.from_left==visible.left+12 && m.from_top==visible.top+8;
                }
                assert(m.active && !m.frame && origin);
            }
            if(s.phase==4 && s.frame>=202 && s.frame<=350) {
                const auto &m=s.soul_motion[0];
                assert(m.active && m.duration==4 && m.frame==(s.frame-202)%4);++ascent;
            }
            if(s.phase==6) patterns|=1u<<s.pattern;
            camera.left=(tick*7)%65;
            if(tick%3==0 || born || Pellets.alive_count() || (s.phase==4 && s.frame>=200 && s.frame<=355)) publish(s);
            if(tick%97==0) publish(s); // frozen repeated presentations, no extra controller update
        } while(boss.state().phase!=6 || boss.state().patterns_done<8);
        auto &s=const_cast<KikuriPhase1State&>(boss.state());s.checkpoint=true;
        const auto frozen=boss;boss.update(true);boss.update_lasers();assert(!std::memcmp(&frozen,&boss,sizeof(boss)));publish(s);
    }
    assert(births>=16 && falls>125 && intermediate>125 && ascent==149 && patterns==15 && remainders==255 && draws>1000);
    rank=saved_rank;stage_score=score;player_initialize();invincible=saved_invincible;orb_initialize();shots_initialize();Pellets.init();player_is_hit=false;
    std::puts("Kikuri smoothing: complete Lunatic ascent/tears/ripples/two final cycles (all-rank controllers checked separately), per-update unaligned soul/tear pixels and OBJ cutouts, exact tear birth origins, all X remainders/cameras/clamps/cels, frozen render/RNG/checkpoints and no heap/OBJ allocations passed");
}
