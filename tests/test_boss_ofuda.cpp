// Compare real controller contacts using physically aligned16px orb/ofuda
// footprints. No source inspection or renderer-dependent collision oracle.
static void boss_ofuda_regions()
{
    start_new_game();
    const auto heap=test_heap_bytes,blocks=test_heap_count,objects=test_obj_count;
    auto check=[&](auto setup,auto update,auto health,bool stops=true) {
        auto prepare=[&]() {
            initialize_irand(3417);orb_initialize();orb_set_position(10000,10000);
            shots_initialize();Pellets.init();stage_score=0;player_is_hit=false;invincible=true;
            return setup();
        };
        const auto regions=prepare();unsigned orb_contacts=0;
        bool active=false;for(const auto &e:regions) active|=e.orb_active;
        for(const auto &e:regions) {
            const int l=e.left+e.hit_left,t=e.top+e.hit_top,r=e.left+e.hit_right,b=e.top+e.hit_bottom;
            const int xs[]={l-1,l,l+1,(l+r-SHOT_W)/2,r-SHOT_W-1,r-SHOT_W,r-SHOT_W+1};
            const int ys[]={t-1,t,t+1,(t+b-SHOT_H)/2,b-SHOT_H-1,b-SHOT_H,b-SHOT_H+1};
            for(int x:xs) for(int y:ys) {
                prepare();orb_set_position(x-ORB_HITBOX_LEFT,y-ORB_HITBOX_TOP);
                const int hp=health().hp;update();
                const bool orb_hit=health().hp==hp-1;orb_contacts+=orb_hit;
                for(bool grace:{false,true}) {
                    prepare();auto &h=health();h.invincible=grace;h.invincibility_frame=grace ? 8 : 0;
                    const auto velocity=orb_get_velocity_x();
                    shots_add(x,y);test_effects.clear();update();
                    const bool expected=stops && orb_hit;
                    assert((shots_get_state().sprite_number[0]==1)==expected);
                    assert(h.hp==hp && stage_score==0 && orb_get_velocity_x()==velocity);
                    assert(std::count(test_effects.begin(),test_effects.end(),SFX_SHOT_HIT)==int(expected));
                }
            }
        }
        assert(!active || orb_contacts); // don't accidentally test only absent targets
    };
    for(int x:{48,352}) check([&]() {
        singyoku_init();for(int frame=0;frame<200;++frame) singyoku_update();
        auto &s=const_cast<SinGyokuState&>(singyoku_state());s.entity.left=x;s.entity.top=120;
        return std::vector<BossEntity>{s.entity};
    },[](){singyoku_update();},[]()->BossHealth& {return const_cast<SinGyokuState&>(singyoku_state()).health;});

    MimaPhase1 mima_case;
    for(bool active:{false,true}) for(int x:{64,448}) check([&]() {
        mima_case.reset_full();auto &s=const_cast<MimaPhase1State&>(mima_case.state());
        s.entity.left=x;s.entity.top=160;s.entity.orb_active=active;
        return std::vector<BossEntity>{s.entity};
    },[&](){mima_case.update();},[&]()->BossHealth& {return const_cast<MimaPhase1State&>(mima_case.state()).health;});

    ElisPhase1 elis_case;
    for(bool bat:{false,true}) for(bool active:{false,true}) for(int x:{96,400}) check([&]() {
        elis_case.reset_full();auto &s=const_cast<ElisPhase1State&>(elis_case.state());
        s.bat_form=bat;s.phase=bat ? 5 : 1;s.pattern=bat ? 1 : 0;
        auto &e=bat ? s.bat : s.entity;e.left=x;e.top=160;e.orb_active=active;
        return std::vector<BossEntity>{e};
    },[&](){elis_case.update();},[&]()->BossHealth& {return const_cast<ElisPhase1State&>(elis_case.state()).health;});

    KonngaraPhase1 first;
    check([&]() {first.reset();first.update();return std::vector<BossEntity>{konngara_hitbox()};},
        [&](){first.update();},[&]()->BossHealth& {return const_cast<KonngaraCombatState&>(first.state()).health;});
    KonngaraCombat konngara_case;
    for(int phase:{3,5,7}) check([&]() {
        konngara_case.reset();auto &s=const_cast<KonngaraCombatState&>(konngara_case.state());s.phase=phase;
        return std::vector<BossEntity>{konngara_hitbox()};
    },[&](){konngara_case.update();},[&]()->BossHealth& {return const_cast<KonngaraCombatState&>(konngara_case.state()).health;});

    SarielOpening sariel_case;
    for(bool second:{false,true}) for(bool active:{false,true}) check([&]() {
        sariel_case.reset_full();if(second) sariel_case.start_form2();
        auto &s=const_cast<SarielOpeningState&>(sariel_case.state());s.entity.orb_active=active;
        return std::vector<BossEntity>{{314,104,64,64,8,8,56,56,true},s.entity};
    },[&](){sariel_case.update();},[&]()->BossHealth& {return const_cast<SarielOpeningState&>(sariel_case.state()).health;});

    // Explicit user choice: ofuda still pass through these two bosses, even at
    // points where the orb damages them. Kikuri's above-disc bug is unchanged.
    KikuriPhase1 kikuri_case;
    check([&]() {kikuri_case.reset_full();return std::vector<BossEntity>{kikuri_case.state().entity};},
        [&](){kikuri_case.update();},[&]()->BossHealth& {return const_cast<KikuriPhase1State&>(kikuri_case.state()).health;},false);
    YuugenMaganPhase1 eyes;
    check([&]() {
        eyes.reset_full();while(eyes.state().phase==0) eyes.update();
        return std::vector<BossEntity>(std::begin(eyes.state().eyes),std::end(eyes.state().eyes));
    },[&](){eyes.update();},[&]()->BossHealth& {return const_cast<YuugenMaganPhase1State&>(eyes.state()).health;},false);
    shots_initialize();orb_set_position(10000,10000);player_is_hit=false;start_new_game();
    assert(test_heap_bytes==heap && test_heap_count==blocks && test_obj_count==objects);
    std::puts("Boss ofuda: all target edges/translated bodies, Elis girl/bat and absent targets, both Sariel regions/forms, all Konngara combat blocks, hit-grace contacts without HP/score changes, and retained YuugenMagan/Kikuri pass-through passed");
}
