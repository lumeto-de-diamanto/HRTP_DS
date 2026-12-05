// Observable sub-screen output and real lifecycle/controller adapters. These
// checks constrain marker semantics, not replaceable artwork or exact images.
#include "sprites/RadarIcons.h"
static u8 radar_pixel_at(int x,int y)
{
    return reinterpret_cast<const u8*>(BG_BMP_RAM_SUB(0))[(HUD_RADAR_TOP+y)*256+HUD_RADAR_LEFT+x];
}
static int radar_color_count(u8 color)
{
    int count=0;
    for(int y=0;y<HUD_RADAR_H;++y) for(int x=0;x<HUD_RADAR_W;++x) count+=radar_pixel_at(x,y)==color;
    return count;
}
static u8 radar_world_at(int x,int y)
{
    return radar_pixel_at(std::clamp(x,0,639)*159/639,(std::clamp(y,64,399)-64)*83/335);
}

static void radar_behavior()
{
    start_new_game();subscreen_init();invincible=true;
    stage_card_total=stage_obstacle_total=stage_cards_removed_count=0;
    Items.init();Pellets.init();shots_initialize();orb_initialize();orb_set_position(500,300);
    subscreen_clear(5);hud_invalidate();hud_radar_render();
    const auto *sub=reinterpret_cast<const u8*>(BG_BMP_RAM_SUB(0));
    for(int y=0;y<192;++y) for(int x=0;x<256;++x)
        if(x<HUD_RADAR_LEFT || x>=HUD_RADAR_LEFT+HUD_RADAR_W || y<HUD_RADAR_TOP || y>=HUD_RADAR_TOP+HUD_RADAR_H)
            assert(sub[y*256+x]==5); // radar must not damage statistics or pattern

    for(u8 color:{SUB_COL_RADAR_PELLET,SUB_COL_RADAR_MISSILE,SUB_COL_RADAR_LASER})
        assert(BG_PALETTE_SUB[color]==BG_PALETTE_SUB[SUB_COL_RADAR_BOSS]);
    assert(BG_PALETTE_SUB[SUB_COL_RADAR_TURRET]==BG_PALETTE_SUB[SUB_COL_RADAR_BOSS]);
    const auto yellow=BG_PALETTE_SUB[SUB_COL_RADAR_ITEM];
    assert((yellow&31)==((yellow>>5)&31) && (yellow&31)>((yellow>>10)&31));
    const auto grey=BG_PALETTE_SUB[SUB_COL_RADAR_CARD];
    assert((grey&31)==((grey>>5)&31) && (grey&31)==((grey>>10)&31));
    for(int hp=0;hp<CARD_HP_MAX;++hp) {
        stage_card_total=1;stage_cards_removed_count=0;stage_cards[0]={128,128,CARD_ALIVE,0,int8_t(hp)};
        orb_set_position(500,300);hud_radar_render();assert(radar_color_count(SUB_COL_RADAR_CARD)>0);
        orb_set_position(128,128);cards_hittest(1,false,0);orb_set_position(500,300);
        assert(stage_cards[0].flag==CARD_FLIPPING && stage_cards[0].hp==hp);
        Items.init(); // isolate the panel from its real final-hit item
        for(int frame=0;frame<card_first_frame_of(CARD_CELS);++frame) {
            const auto before=stage_cards[0];hud_radar_render();
            assert(!std::memcmp(&before,&stage_cards[0],sizeof(before)));
            if(hp) assert(radar_color_count(SUB_COL_RADAR_CARD)>0);
            else assert(!radar_color_count(SUB_COL_RADAR_CARD) && !stage_cards_removed_count);
            cards_update();
        }
        hud_radar_render();
        assert(stage_cards[0].flag==(hp ? CARD_ALIVE : CARD_REMOVED));
        assert(stage_cards_removed_count==int(hp==0));
        if(hp) assert(stage_cards[0].hp==hp-1 && radar_color_count(SUB_COL_RADAR_CARD)>0);
    }
    stage_card_total=0;stage_reset();
    stage_obstacle_total=2;stage_obstacles[0]={128,128,OT_PORTAL,0,0,0};stage_obstacles[1]={448,256,OT_PORTAL,0,0,0};
    orb_set_position(128,128);hud_radar_render();assert(radar_color_count(SUB_COL_RADAR_ORB)>0);
    for(int frame=1;frame<=40;++frame) {
        stage_obstacles_update();const auto random=irand_state();
        hud_radar_render();const auto after=irand_state();
        assert(!std::memcmp(&random,&after,sizeof(random)));
        assert(orb_get_in_portal()==(frame<40));
        assert((radar_color_count(SUB_COL_RADAR_ORB)==0)==(frame<40));
    }
    stage_obstacle_total=0;stage_reset();orb_set_position(500,300);

    Pellets.add_single(100,160,0,16);hud_radar_render();
    assert(radar_world_at(104,164)==SUB_COL_RADAR_PELLET);
    auto &pel=Pellets.at(0);
    for(int decay:{1,PELLET_DECAY_FRAMES-1,PELLET_DECAY_FRAMES}) {
        pel.decay_frame=decay;hud_radar_render();
        assert(!radar_color_count(SUB_COL_RADAR_PELLET));
    }
    pel.decay_frame=0;pel.moving=false;
    for(int age=1;age<=8;++age) {
        pel.cloud_frame=age;hud_radar_render();
        assert((radar_color_count(SUB_COL_RADAR_PELLET)>0)==((age>=2 && age<=4) || age>=6));
    }
    pel.cloud_frame=0;pel.cloud_released=true;pel.moving=true;hud_radar_render();assert(!radar_color_count(SUB_COL_RADAR_PELLET));
    pel.cloud_released=false;
    for(const auto pos:std::vector<std::pair<int,int>>{{-8,160},{640,160},{100,56},{100,400}}) {
        pel.cur_left.v=pos.first*16;pel.cur_top.v=pos.second*16;hud_radar_render();assert(!radar_color_count(SUB_COL_RADAR_PELLET));
    }
    for(const auto pos:std::vector<std::pair<int,int>>{{-4,160},{639,160},{100,60},{100,399}}) {
        pel.cur_left.v=pos.first*16;pel.cur_top.v=pos.second*16;hud_radar_render();assert(radar_color_count(SUB_COL_RADAR_PELLET)>0);
    }
    Pellets.init();hud_radar_render();assert(!radar_color_count(SUB_COL_RADAR_PELLET));

    // Real contacts, not just authored decay flags. Move the orb away after
    // collision so its icon cannot hide a stale bullet and mask a regression.
    for(bool ofuda:{false,true}) {
        Pellets.init();shots_initialize();orb_set_position(500,300);
        Pellets.add_single(100,160,0,16);auto &contact=Pellets.at(0);
        contact.velocity.x.v=contact.velocity.y.v=0;
        hud_radar_render();assert(radar_color_count(SUB_COL_RADAR_PELLET)>0);
        if(ofuda) shots_add(100,160);else orb_set_position(100,160);
        assert(!Pellets.update());
        assert(ofuda ? !contact.moving : contact.moving && contact.decay_frame==1);
        orb_set_position(500,300);const auto before=contact;
        hud_radar_render();assert(!radar_color_count(SUB_COL_RADAR_PELLET));
        assert(!std::memcmp(&before,&contact,sizeof(before)));
        for(int f=0;f<PELLET_DECAY_FRAMES+2;++f) {
            Pellets.update();hud_radar_render();assert(!radar_color_count(SUB_COL_RADAR_PELLET));
        }
    }
    Pellets.init();shots_initialize();

    MissilePool missiles;HudRadarProjectiles input;input.missiles=&missiles;
    assert(missiles.add(200,160,4,0));hud_radar_render({},input);assert(!radar_color_count(SUB_COL_RADAR_MISSILE));
    missiles.update(0);hud_radar_render({},input);assert(radar_world_at(212,168)==SUB_COL_RADAR_MISSILE);
    const auto retained=missiles.at(0);missiles.update(1);hud_radar_render({},input);
    assert(missiles.at(0).x!=retained.x && radar_world_at(retained.draw_x+8,retained.draw_y+8)==SUB_COL_RADAR_MISSILE);
    missiles.reset();hud_radar_render({},input);assert(!radar_color_count(SUB_COL_RADAR_MISSILE));
    assert(missiles.add(620,240,8,0));
    for(unsigned frame=0;frame<8;++frame) {
        missiles.update(frame);hud_radar_render({},input);
        assert((radar_color_count(SUB_COL_RADAR_MISSILE)>0)==missiles.at(0).visible);
    }
    assert(!missiles.alive_count() && !radar_color_count(SUB_COL_RADAR_MISSILE));

    ShootoutLaser lasers[SHOOTOUT_LASER_COUNT]{};input.lasers=lasers;input.laser_count=SHOOTOUT_LASER_COUNT;
    assert(shootout_laser_spawn(lasers[0],100,200,500,200));
    hud_radar_render({},input);assert(!radar_color_count(SUB_COL_RADAR_LASER));
    for(int frame=0;frame<10;++frame) shootout_laser_update(lasers[0]);
    hud_radar_render({},input);assert(radar_world_at(120,200)==SUB_COL_RADAR_LASER);
    lasers[0]={};hud_radar_render({},input);assert(!radar_color_count(SUB_COL_RADAR_LASER));
    HudRadarLine line{-200,160,900,160};input.lines=&line;input.line_count=1;
    hud_radar_render({},input);assert(radar_color_count(SUB_COL_RADAR_LASER)==HUD_RADAR_W);
    assert(radar_world_at(0,160)==SUB_COL_RADAR_LASER && radar_world_at(639,160)==SUB_COL_RADAR_LASER);
    for(const auto outside:std::vector<HudRadarLine>{{0,63,639,63},{0,400,639,400},{-1,64,-1,399},{640,64,640,399}}) {
        line=outside;hud_radar_render({},input);assert(!radar_color_count(SUB_COL_RADAR_LASER));
    }
    line={-100,0,800,450};hud_radar_render({},input);assert(radar_color_count(SUB_COL_RADAR_LASER)>0);

    // Flood both pools and all laser slots. Rendering must leave gameplay,
    // sounds, RNG, timing, and ownership untouched, even with no heap available.
    for(int i=0;i<PELLET_COUNT;++i) Pellets.add_single(8+(i%20)*30,80+(i/20)*40,0,16);
    missiles.reset();for(int i=0;i<MISSILE_COUNT;++i) assert(missiles.add(16+(i%10)*60,96+(i/10)*50,1,0));
    missiles.update(0);missiles.update(1);
    for(int i=0;i<SHOOTOUT_LASER_COUNT;++i) {assert(shootout_laser_spawn(lasers[i],20,80+i*25,600,350));for(int f=0;f<20;++f) shootout_laser_update(lasers[i]);}
    line={0,320,639,320};
    const auto pellets_before=Pellets;const auto missiles_before=missiles;
    const auto random=irand_state();const auto orb=orb_get_state();const auto player_before=player_get_state();
    const auto heap=test_heap_attempts,bytes=test_heap_bytes,objects=test_obj_attempts,ticks=test_vblank_count,sounds=test_effects.size();
    const int score=stage_score;test_heap_fail_after=0;
    const HudRadarBoss boss{320,320,true};
    hud_radar_render(boss);const int boss_ink=radar_color_count(SUB_COL_RADAR_BOSS),player_ink=radar_color_count(SUB_COL_RADAR_PLAYER),orb_ink=radar_color_count(SUB_COL_RADAR_ORB);
    for(int frame=0;frame<4;++frame) {camera.left=frame&1 ? VIEW_MAX_LEFT : 0;hud_radar_render(boss,input);}
    assert(boss_ink>0 && radar_color_count(SUB_COL_RADAR_BOSS)==boss_ink);
    assert(radar_color_count(SUB_COL_RADAR_PLAYER)==player_ink && radar_color_count(SUB_COL_RADAR_ORB)==orb_ink);
    assert(radar_color_count(SUB_COL_RADAR_PELLET)>0 && radar_color_count(SUB_COL_RADAR_MISSILE)>0 && radar_color_count(SUB_COL_RADAR_LASER)>0);
    const auto after=irand_state();assert(!std::memcmp(&random,&after,sizeof(random)));
    assert(!std::memcmp(&pellets_before,&Pellets,sizeof(Pellets)) && !std::memcmp(&missiles_before,&missiles,sizeof(missiles)));
    assert(!std::memcmp(&orb,&orb_get_state(),sizeof(orb)) && !std::memcmp(&player_before,&player_get_state(),sizeof(player_before)));
    assert(test_heap_attempts==heap && test_heap_bytes==bytes && test_obj_attempts==objects && test_vblank_count==ticks && test_effects.size()==sounds && stage_score==score);
    test_heap_fail_after=-1;camera.left=0;
    Pellets.init();missiles.reset();for(auto &laser:lasers) laser={};input.line_count=0;
    hud_radar_render({},input);
    assert(!radar_color_count(SUB_COL_RADAR_PELLET) && !radar_color_count(SUB_COL_RADAR_MISSILE) && !radar_color_count(SUB_COL_RADAR_LASER) && !radar_color_count(SUB_COL_RADAR_BOSS));
    start_new_game();
    std::puts("Radar: purple threats/grey panels/yellow items, final-hit removal with unchanged flip timing, real portal travel, pellet/cloud/contact and missile ink lifecycles, clipped lasers, dense pools, icon priority and allocation/RNG/gameplay neutrality passed");
}

static void bomb_item_color()
{
    u16 background[256],sprites[256],points[16];
    std::copy_n(BG_PALETTE,256,background);std::copy_n(SPRITE_PALETTE,256,sprites);
    palette_apply_round();std::copy_n(SPRITE_PALETTE+32,16,points);
    for(u16 tint:{u16(RGB15(0,31,0)),u16(RGB15(0,0,31)),u16(RGB15(31,0,0))}) {
        for(int i=0;i<16;++i) BG_PALETTE[i]=tint+i;
        palette_apply_round();
        assert(SPRITE_PALETTE[16+11]==RGB15(31,0,0));
        for(int i=0;i<16;++i) {
            assert(BG_PALETTE[240+i]==BG_PALETTE[(i-1)&15]);
            assert(SPRITE_PALETTE[32+i]==points[i]);
            if(i!=11) assert(SPRITE_PALETTE[16+i]==BG_PALETTE[(i-1)&15]);
        }
    }
    std::copy_n(background,256,BG_PALETTE);std::copy_n(sprites,256,SPRITE_PALETTE);
    std::puts("Bomb Up: red playfield accent across green/blue/red stage palettes, unchanged surrounding item/stage inks and stable point palette passed");
}

static void radar_boss_adapters()
{
    start_new_game();subscreen_init();stage_card_total=stage_obstacle_total=0;
    Items.init();Pellets.init();orb_set_position(500,300);current_stage=4;invincible=true;
    ShootoutLaser laser;assert(shootout_laser_spawn(laser,100,200,500,200));
    for(int f=0;f<10;++f) shootout_laser_update(laser);
    auto missiles_visible=[](const MissilePool &pool) {
        auto &m=const_cast<MissilePool&>(pool);m.reset();assert(m.add(200,240,1,0));m.update(0);
    };
    // Use the production scene dispatcher, rather than testing only a generic
    // renderer that could pass while every boss silently supplies empty input.
    current_scene=2;mima.reset_full();
    const_cast<MimaPhase1State&>(mima.state()).lasers[0]=laser;missiles_visible(mima.missiles());
    render_hud();assert(radar_color_count(SUB_COL_RADAR_LASER)>0 && radar_color_count(SUB_COL_RADAR_MISSILE)>0);
    mima.reset_full();render_hud();assert(!radar_color_count(SUB_COL_RADAR_LASER) && !radar_color_count(SUB_COL_RADAR_MISSILE));
    current_scene=3;elis.reset_full();
    const_cast<ElisPhase1State&>(elis.state()).lasers[0]=laser;missiles_visible(elis.missiles());
    render_hud();assert(radar_color_count(SUB_COL_RADAR_LASER)>0 && radar_color_count(SUB_COL_RADAR_MISSILE)>0);
    elis.reset_full();render_hud();assert(!radar_color_count(SUB_COL_RADAR_LASER) && !radar_color_count(SUB_COL_RADAR_MISSILE));
    current_scene=4;kikuri.reset_full();auto &k=const_cast<KikuriPhase1State&>(kikuri.state());k.lasers[0]=laser;
    render_hud();assert(radar_color_count(SUB_COL_RADAR_LASER)>0);k.lasers[0]={};
    render_hud();assert(!radar_color_count(SUB_COL_RADAR_LASER));
    current_scene=6;konngara.reset();auto &c=const_cast<KonngaraCombatState&>(konngara.state());c.lasers[0]=laser;
    render_hud();assert(radar_color_count(SUB_COL_RADAR_LASER)>0);c.lasers[0]={};c.ray_active=true;c.ray_left=100;c.ray_top=350;
    render_hud();assert(radar_color_count(SUB_COL_RADAR_LASER)>0);c.ray_active=false;
    render_hud();assert(!radar_color_count(SUB_COL_RADAR_LASER));
    current_scene=5;sariel.reset_full();auto &s=const_cast<SarielOpeningState&>(sariel.state());s.lasers[0]=laser;
    render_hud();assert(radar_color_count(SUB_COL_RADAR_LASER)>0);s.arena=3;
    render_hud();assert(!radar_color_count(SUB_COL_RADAR_LASER)); // arena4 does not display old shootout slots
    s.ray_visible=true;s.ray_center_y=120;s.ray_x=500;s.ray_y=350;
    render_hud();assert(radar_color_count(SUB_COL_RADAR_LASER)>0);s.ray_visible=false;
    render_hud();assert(!radar_color_count(SUB_COL_RADAR_LASER));
    current_scene=1;yuugenmagan.reset_full();auto &y=const_cast<YuugenMaganPhase1State&>(yuugenmagan.state());
    for(int eye=0;eye<YUUGENMAGAN_EYES;++eye) {
        y.visual.lasers=1u<<eye;render_hud();
        assert(radar_world_at(YUUGENMAGAN_LEFT[eye]+28,350)==SUB_COL_RADAR_LASER);
    }
    y.visual.lasers=0;y.laser_count=2;y.laser_targets[0]=100;y.laser_targets[1]=540;
    render_hud();assert(radar_color_count(SUB_COL_RADAR_LASER)>0);
    y.laser_count=0;y.pentagram.visible=true;
    const YuugenMaganPoint points[5]={{100,100},{500,350},{100,350},{500,100},{300,390}};
    for(int i=0;i<5;++i) y.pentagram.ink[i]=points[i];
    const auto before=y;render_hud();assert(radar_color_count(SUB_COL_RADAR_LASER)>0);
    assert(!std::memcmp(&before,&y,sizeof(y)));
    y.pentagram.visible=false;missiles_visible(yuugenmagan.missiles());render_hud();
    assert(!radar_color_count(SUB_COL_RADAR_LASER) && radar_color_count(SUB_COL_RADAR_MISSILE)>0);
    yuugenmagan.reset_full();render_hud();assert(!radar_color_count(SUB_COL_RADAR_MISSILE));
    // The north-eye icon still gets its display-only downward nudge.
    y.eyes[4].orb_active=true;const auto north=y.eyes[4];render_hud();
    assert(!std::memcmp(&north,&y.eyes[4],sizeof(north)) && radar_color_count(SUB_COL_RADAR_BOSS)>0);
    int glyph_ink=0;
    for(int i=0;i<RadarIcons_width[RadarIcon_Boss]*RadarIcons_height[RadarIcon_Boss];++i)
        glyph_ink+=RadarIcons_pixels[RadarIcons_offsets[RadarIcon_Boss]+i]!=0;
    assert(radar_color_count(SUB_COL_RADAR_BOSS)==glyph_ink); // no cropped rows, regardless of selected font
    start_new_game();
    std::puts("Radar boss adapters: all shootout owners, Konngara/Sariel rays, YuugenMagan opening beams/north rays/pentagram/missiles, reset cleanup and unchanged eye geometry passed");
}
