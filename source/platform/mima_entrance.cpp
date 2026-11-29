#include "mima_combat_render.hpp"
#include "main/boss/mima_intro.hpp"
#include "player_render.hpp"
#include "orb_render.hpp"
#include "canvas.hpp"

bool mima_entrance_play(MimaCombatView &view)
{
    MissilePool empty;
    MimaEntrance timeline;MimaEntranceFrame entrance{};MimaPhase1State still{};
    while(timeline.next(entrance)) {
        canvas_begin_frame();still.image=entrance.asset_frame;
        if(!view.compose(still,empty)) return false;
        player_render_frame();orb_render_frame();orb_indicator_render(true);
        canvas_buffer_prepare();do { swiWaitForVBlank(); } while(!view.present());
    }
    return true;
}
