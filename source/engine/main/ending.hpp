#pragma once
#include <cstdint>

// ReC98 th01/end/end.cpp: ending pictures, holds, tone changes and credits.
// The sink presents each cue; no gameplay/RNG or allocation belongs here.
enum class EndingRoute {Makai,Jigoku};
enum class EndingSheet : uint8_t {ED1A,ED1B,ED1C,ED1D,ED1E,ED2A,ED3A,ED3B,ED4A,ED5A,ED5B,ED5C,ENDB_A,ENDB_B,Count};
inline constexpr const char *ending_sheet_names[]={
    "ED1A","ED1B","ED1C","ED1D","ED1E","ED2A","ED3A","ED3B","ED4A","ED5A","ED5B","ED5C","ENDB_A","ENDB_B"};
enum class EndingText : uint8_t {Bad, BadMakai,BadJigoku,Good,GoodMakai,GoodJigoku,
    Stage5,Stage10,Stage15,Stage20,SinGyoku,YuugenMagan,Mima,Elis,Kikuri,Sariel,Konngara,Count};
inline constexpr const char *ending_text[]={
    "Try without continuing!", "Bad Ending 1", "Bad Ending 2", "Congratulations!", "Good Ending 1", "Good Ending 2",
    "STAGE 5 BOSS", "STAGE 10 BOSS", "STAGE 15 BOSS", "STAGE 20 BOSS",
    "Gatekeeper 'SinGyoku'", "Evil Eyes 'YuugenMagan'", "Vengeful Ghost 'Mima'", "Innocent Devil 'Elis'",
    "Hell Moon 'Kikuri'", "Angel of Death 'Sariel'", "Astral Knight 'Konngara'"};
static_assert(sizeof(ending_sheet_names)/sizeof(*ending_sheet_names)==unsigned(EndingSheet::Count));
static_assert(sizeof(ending_text)/sizeof(*ending_text)==unsigned(EndingText::Count));
enum class EndingKind : uint8_t {Picture,Tone,Wait,Shake,Caption,Clear,Music,MusicFade};
enum class EndingSong : uint8_t {Iris,Credits};
struct EndingCue {
    EndingKind kind;
    uint8_t value=0,detail=0;
    int8_t shake=0;
    uint16_t frames=0;
};

template<class Sink> class EndingWriter {
    Sink &sink_;
    bool okay_=true;
    void put(EndingCue cue) {if(okay_) okay_=sink_(cue);}
public:
    explicit EndingWriter(Sink &sink):sink_(sink) {}
    bool okay() const {return okay_;}
    void picture(EndingSheet sheet,int quarter,int frames=0,int shake=0) {
        put({EndingKind::Picture,uint8_t(sheet),uint8_t(quarter),int8_t(shake),uint16_t(frames)});
    }
    void tone(int tone,int frames=0,bool both=false) {put({EndingKind::Tone,uint8_t(tone),uint8_t(both),0,uint16_t(frames)});}
    void wait(int frames) {put({EndingKind::Wait,0,0,0,uint16_t(frames)});}
    void shake(int pixels) {put({EndingKind::Shake,0,0,int8_t(pixels)});}
    void caption(EndingText text,int line) {put({EndingKind::Caption,uint8_t(text),uint8_t(line)});}
    void clear() {put({EndingKind::Clear});}
    void music(EndingSong song) {put({EndingKind::Music,uint8_t(song)});}
    void music_fade() {put({EndingKind::MusicFade});}
    void fade(int from,int to,int delay,bool both=false) {
        for(int i=1;i<=20;++i) tone(from+(to-from)*i/20,delay,both);
    }
};

template<class Sink> bool ending_sequence(EndingRoute route,bool good,Sink &sink)
{
    using S=EndingSheet;using T=EndingText;
    EndingWriter<Sink> w(sink);
    const bool makai=route==EndingRoute::Makai;
    w.music(EndingSong::Iris);w.tone(0);
    w.picture(S::ED1A,0);w.fade(0,100,6);w.wait(100);
    w.fade(100,200,5);w.wait(100);
    w.picture(S::ED1A,1);w.tone(100);w.wait(13);
    w.picture(S::ED1A,2,13);w.picture(S::ED1A,3,50);
    w.picture(S::ED1B,0,10);w.picture(S::ED1B,1,10);w.picture(S::ED1B,2,100);
    w.fade(100,0,6);w.clear();w.tone(100);
    for(int i=0;i<6;++i) {w.picture(S::ED1C,0,20);w.picture(S::ED1C,1,20);}
    w.picture(S::ED1C,0,40);w.picture(S::ED1C,2,40);
    w.picture(S::ED1D,3,70);
    for(int i=0;i<100;++i) {
        if(i==0 || i==28 || i==58 || i==98) w.picture(S::ED1D,0);
        if(i==20 || i==50 || i==90) w.picture(S::ED1D,1);
        if(i==24 || i==54 || i==94) w.picture(S::ED1D,2);
        w.wait(2);
    }
    w.picture(S::ED1D,3,60);w.picture(S::ED1D,0,20);w.picture(S::ED1D,3);w.tone(105);
    w.picture(S::ED1E,0);
    for(int i=0;i<4;++i) w.tone(110+i*5,16);
    for(int i=0;i<15;++i) {w.picture(S::ED1E,1,8);w.picture(S::ED1E,2,8);w.tone(130+i*5);}
    if(!w.okay()) return false;

    if(!good) {
        w.picture(S::ED2A,0);w.fade(200,100,5);w.wait(120);
        if(!makai) {
            auto boom=[&](int shake,int boom) {
                for(int i=0;i<=shake;++i) {
                    w.picture(S::ED2A,1,1,(i&3)==0 ? 6 : 0);w.tone(i&1 ? 170 : 100);
                }
                for(int i=0;i<=boom;++i) w.picture(S::ED2A,i&1 ? 2 : 1,2,(i&3)==0 ? 6 : 0);
            };
            boom(64,16);boom(32,32);w.shake(0);w.wait(50);w.picture(S::ED2A,3,100);
        } else {
            for(int i=0;i<20;++i) {w.picture(S::ED4A,0,3);w.picture(S::ED4A,1,3);}
            for(int i=0;i<20;++i) {w.picture(S::ED4A,0,3);w.picture(S::ED4A,1,3);w.tone(100+i*5);}
            w.picture(S::ED4A,2);w.fade(200,100,5);w.wait(200);w.picture(S::ED4A,3,100);
        }
        w.caption(T::Bad,0);w.caption(makai ? T::BadMakai : T::BadJigoku,1);w.wait(300);
        // Verdict/score registration is a separate screen. Keep the last bad
        // ending visible for acknowledgment, then the caller fades to title.
        return w.okay();
    }

    w.tone(200);
    for(int i=0;i<20;++i) {w.picture(S::ED3A,0,8);w.picture(S::ED3A,1,8);w.tone(200-i*5);}
    w.tone(100);
    for(int i=0;i<10;++i) {w.picture(S::ED3A,0,8);w.picture(S::ED3A,1,8);}
    for(int i=0;i<10;++i) {w.picture(S::ED3A,i&1,8);w.tone(100+i*10);}
    w.tone(200);
    if(makai) {
        w.picture(S::ED5A,0);w.fade(200,100,4);w.wait(300);
        for(int i=0;i<15;++i) {w.picture(S::ED5A,1,8);w.picture(S::ED5A,2,8);}
        w.picture(S::ED5B,0,150);w.picture(S::ED5B,1,100);w.picture(S::ED5B,2,100);w.picture(S::ED5B,3,100);
        w.picture(S::ED5C,0,100);w.picture(S::ED5C,1,150);w.picture(S::ED5C,2,150);
    } else {
        w.picture(S::ED3B,0);w.fade(200,100,4);w.wait(250);
        w.picture(S::ED3B,1,200);w.picture(S::ED3B,2,150);w.picture(S::ED3B,3,150);
    }
    w.caption(T::Good,0);w.caption(makai ? T::GoodMakai : T::GoodJigoku,1);w.wait(300);
    w.music_fade();w.fade(100,0,10,true);w.clear();w.music(EndingSong::Credits);
    const auto credits=makai ? S::ENDB_A : S::ENDB_B;
    w.picture(credits,0);w.tone(100,50,true);
    w.caption(T::Stage5,0);w.caption(T::SinGyoku,1);
    for(int i=1;i<4;++i) {
        w.wait(150);w.fade(100,0,5,true);w.clear();w.picture(credits,i);w.fade(0,100,5,true);w.wait(50);
        w.caption(i==1 ? T::Stage10 : i==2 ? T::Stage15 : T::Stage20,0);
        w.caption(i==1 ? (makai ? T::YuugenMagan : T::Mima) :
            i==2 ? (makai ? T::Elis : T::Kikuri) : (makai ? T::Sariel : T::Konngara),1);
    }
    w.wait(150);return w.okay();
}
