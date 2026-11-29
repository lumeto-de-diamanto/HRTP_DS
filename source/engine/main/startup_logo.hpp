#pragma once
#include <cstdint>
#include "main/math/trig.hpp"

// ReC98 th01/zunsoft.cpp. One source update lasts two display frames; no BGM.
struct StartupLogoPoint {int x,y;};
struct StartupLogoFrame {
    StartupLogoPoint circles[4],stars[50];
    int frame=0,tone=0,cel=-1,wave_length=23,wave_amplitude=0;
    unsigned char wave_phase=0;
};

class StartupLogoAnimation {
    StartupLogoPoint circles_[4]{{128,320},{256,240},{384,160},{512,80}},stars_[50]{};
    int vx_[4]{-8,-8,-8,-8},vy_[4]{8,8,8,8};
    unsigned char speed_[50]{},angle_=64;
    int frame_=0,tone_=0,cel_=0,length_=23,amplitude_=0;
    unsigned char phase_=0;
    static int floor_shift(int value,int shift) {
        return value>=0 ? value/(1<<shift) : -((-value+(1<<shift)-1)/(1<<shift));
    }
public:
    explicit StartupLogoAnimation(uint32_t seed) {
        // Cosmetic-only stream: startup must never consume gameplay's irand().
        auto random=[&]() {seed=seed*1664525u+1013904223u;return seed>>8;};
        for(int i=0;i<50;++i) {
            stars_[i]={int(random()%640),int(random()%400)};
            speed_[i]=random()%32+6;
        }
    }
    bool next(StartupLogoFrame &out) {
        if(frame_>180 && !tone_) return false;
        if(frame_>180) tone_-=2;else if(tone_<100) tone_+=2;
        out.frame=frame_;out.tone=tone_;out.cel=-1;
        for(int i=0;i<4;++i) {
            out.circles[i]=circles_[i];
            circles_[i].x+=vx_[i];circles_[i].y+=vy_[i];
            if(circles_[i].x<=32 || circles_[i].x>607) vx_[i]=-vx_[i];
            if(circles_[i].y<=32 || circles_[i].y>367) vy_[i]=-vy_[i];
        }
        for(int i=0;i<50;++i) {
            out.stars[i]=stars_[i];
            stars_[i].x=(stars_[i].x+floor_shift(speed_[i]*Cos8(angle_),8)+640)%640;
            stars_[i].y=(stars_[i].y+floor_shift(speed_[i]*Sin8(angle_),8)+400)%400;
        }
        ++angle_;
        if(frame_>=50 && frame_<170) {
            if(frame_==55 || frame_==60 || frame_==65 || frame_==110 || frame_==155 || frame_==160 || frame_==165) cel_+=2;
            out.cel=cel_;out.wave_amplitude=0;
            if(frame_>=90 && frame_<130) {
                out.wave_length=length_;out.wave_amplitude=amplitude_;out.wave_phase=phase_;
                length_+=frame_<110 ? -1 : 1;
                amplitude_+=frame_<110 ? 4 : -4;phase_+=4;
            }
        }
        ++frame_;return true;
    }
    // Display positions use half-native pixels so halfway motion is retained
    // until projection. Wrapped stars must cross an edge, not the whole field.
    static StartupLogoPoint display_point(StartupLogoPoint previous,StartupLogoPoint current,
                                          bool midpoint,bool wrap=false) {
        if(!midpoint) return {current.x*2,current.y*2};
        int dx=current.x-previous.x,dy=current.y-previous.y;
        if(wrap) {
            if(dx>320) dx-=640;else if(dx< -320) dx+=640;
            if(dy>200) dy-=400;else if(dy< -200) dy+=400;
        }
        StartupLogoPoint result{previous.x*2+dx,previous.y*2+dy};
        if(wrap) {result.x=(result.x+1280)%1280;result.y=(result.y+800)%800;}
        return result;
    }
    static int wave_shift(int source_row,const StartupLogoFrame &frame) {
        // master.lib super_wave_put.asm / SinTable7, reflected first quadrant.
        static constexpr unsigned char sine[65]={
            0,3,6,9,12,15,18,21,24,28,31,34,37,40,43,46,
            48,51,54,57,60,63,65,68,71,73,76,78,81,83,85,88,
            90,92,94,96,98,100,102,104,106,108,109,111,112,114,115,117,
            118,119,120,121,122,123,124,124,125,126,126,127,127,127,127,127,127};
        const unsigned angle=(source_row*256/frame.wave_length+frame.wave_phase)&255;
        const unsigned half=angle&127,index=half>64 ? 128-half : half;
        const int value=angle<128 ? int(sine[index]) : -int(sine[index]);
        return floor_shift(value*frame.wave_amplitude,7);
    }
};
