#pragma once

struct SarielDefeatFrame {
    int frame=0,shake=0,fade=0,hold=2;
    bool sound=false,music_fade=false,complete=false;
};

// b20m.cpp phase101. frame_delay(2) INCLUDES the scroll's VSync wait
// (the game resets its counter after waiting), not three waits per step.
// The final iteration breaks before frame_delay, then centers at one VSync.
// No combat, RNG, collision or score work belongs to this presentation clock.
class SarielDefeat {
    int frame_=0;
public:
    bool next(SarielDefeatFrame &out) {
        if(frame_==231) return false;
        ++frame_;
        out={frame_,frame_<230 ? (frame_%2 ? 7 : -8) : frame_==230 ? 7 : 0,
             frame_>190 ? (frame_-190)/2 : 0,frame_==231 ? 1 : 2,
             frame_<200 && frame_%4==0,frame_==170,frame_==231};
        return true;
    }
};
