#pragma once

struct SarielFormChangeFrame {
    enum Phase { Shake,Center,Dissolve,Complete } phase=Shake;
    int shake=0,palette=0,diagonal=-1;
    bool sound=false;
};

// Source b20m.cpp phase99:199 shake iterations, center at200, then the
// two-front130-step page transition. Its delay(0) does NOT specify display
// pacing. DS review policy:4 logical dissolve steps/display frame (33 frames),
// independent of the intro's40ms holds. User-requested independent colours:
// only the SHAKE alternates the old palette; dissolve keeps it fixed at0.
// No attack/RNG/collision clocks here.
class SarielFormChange {
    int frame_=0,step_=0;
    bool done_=false;
public:
    bool next(SarielFormChangeFrame &out) {
        if(done_) return false;
        if(++frame_<200) {
            const bool white=(frame_%2)==0;
            // Source scroll offsets +16/-14 native rows -> screen -8/+7.
            out={SarielFormChangeFrame::Shake,white ? -8 : 7,white ? 1 : 0,-1,frame_%4==0};
        } else if(frame_==200) out={SarielFormChangeFrame::Center,0,0,-1,false};
        else if(step_<130) {
            step_=step_+4<130 ? step_+4 : 130;
            const int diagonal=step_-1;
            out={SarielFormChangeFrame::Dissolve,0,0,diagonal,false};
        } else {out={SarielFormChangeFrame::Complete,0,0,129,false};done_=true;}
        return true;
    }
};
