// Included by the GPU harness; exercise the real controller and presentation.
void smoothing(YuugenMaganCombatView &view)
{
    const auto saved_rank=rank;const bool saved_invincible=invincible;
    const int score=stage_score;player_initialize();invincible=true;shots_initialize();orb_set_position(10000,10000);
    const auto heap=test_heap_attempts,objects=test_obj_attempts;
    int moving=0,beams=0,morphs=0;unsigned stages=0;
    auto draw=[&](const YuugenMaganPhase1State &s) {
        std::fill(std::begin(expected),std::end(expected),0);
        for(unsigned i=0;i<s.laser_count;++i) {
            const auto &v=s.beam_visual;
            beam(std::clamp(s.laser_targets[i]+(v.active ? 4*v.frame*v.direction*(i ? -1 : 1) : 0),0,640),camera.left);
        }
        if(s.pentagram.visible) for(int i=0;i<5;++i)
            edge(yuugenmagan_visual_point(s,i),yuugenmagan_visual_point(s,(i+1)%5),camera.left);
        const auto random=irand_state();publish(view,s);publish(view,s);
        const auto after=irand_state();assert(!std::memcmp(&random,&after,sizeof(random)));
        assert(test_heap_attempts==heap && test_obj_attempts==objects);
    };
    rank=RANK_NORMAL;YuugenMaganPhase1 boss;yuugenmagan_enter(boss,9);
    for(int tick=0;boss.state().phase==9;++tick) {
        assert(tick<600);Pellets.init();boss.update();camera.left=(tick%3)*32;
        if(boss.state().laser_count) {draw(boss.state());++beams;}
    }
    // HP exits retain the intermediate ink, not just the logical endpoint.
    yuugenmagan_enter(boss,9);for(int t=0;t<43;++t) {Pellets.init();boss.update();}
    auto &s=const_cast<YuugenMaganPhase1State&>(boss.state());s.health.hp=2;boss.update();
    assert(s.phase==10 && s.beam_visual.active && s.beam_visual.frame==3);
    const auto retained=s.beam_visual;const int end=s.laser_targets[0];
    for(int t=0;t<12;++t) {boss.update();assert(s.laser_targets[0]==end && s.beam_visual.frame==retained.frame);draw(s);}
    // The renderer is rank-independent. All-rank geometry/emission/collision
    // cycles remain in phase13; do not replay this full pixel sequence four times.
    for(int difficulty:{3}) {
        rank=static_cast<rank_t>(difficulty);yuugenmagan_enter(boss,10);
        int ticks=0,changes=0;YuugenMaganPoint previous[5]{};
        do {
            assert(++ticks<7000);Pellets.init();boss.update();camera.left=(ticks%3)*32;
            const auto &m=s.pentagram_motion;
            if(s.pentagram.visible) {
                assert(m.active);
                bool changed=false;
                for(int i=0;i<5;++i) {
                    const auto p=yuugenmagan_visual_point(s,i);
                    changed|=p.x!=previous[i].x || p.y!=previous[i].y;previous[i]=p;
                }
                changes+=changed;
                if(m.frame>0 && m.frame<m.duration) ++moving;
                if(m.from.regular!=m.to.regular) ++morphs;
                if(s.phase==13) stages|=1u<<s.pentagram.attack_phase;
                // All assembly/rise samples, all fractional windows, and pellet
                // birth frames. Skip completed stationary holds only.
                if(s.phase!=13 || m.frame<m.duration || Pellets.alive_count()) draw(s);
            }
        } while(s.pentagram.slams<2 || s.phase!=13);
        assert(changes>1000);
    }
    assert(moving>250 && beams>300 && morphs && (stages&1023)==1023);
    auto bad=s;bad.pentagram_motion.duration=0;assert(!view.compose(bad));
    bad=s;bad.pentagram_motion.match=5;assert(!view.compose(bad));
    bad=s;bad.beam_visual.active=true;bad.beam_visual.frame=4;assert(!view.compose(bad));
    s.checkpoint=true;const auto frozen=boss;boss.update(true);assert(!std::memcmp(&frozen,&boss,sizeof(boss)));draw(s);
    rank=saved_rank;stage_score=score;player_initialize();invincible=saved_invincible;orb_initialize();shots_initialize();Pellets.init();player_is_hit=false;
    std::puts("YuugenMagan smoothing: all sweeps/intermediate endpoint clipping, frozen HP-exit ink, full Lunatic shrink/rise/morph/spin/growth/slams/reassembly (all-rank controllers separate), independent polar and line pixels, repeated renders/RNG/checkpoints and flat heap/OBJ passed");
}
