#pragma once
#include "rank.h"

struct TitleSettings {
    rank_t rank=RANK_NORMAL;
    int reserve_lives=3; // PLAYER displays total attempts: reserve lives + 1
    bool music=true;
};
enum class TitlePage {Main,Options,Music};
enum class TitleAction {None,Start,Continue,PlayTrack,PauseTrack,ResumeTrack,MusicChanged,MusicEnter,MusicExit,Scores,Error};
struct TitleInput {int vertical=0,horizontal=0;bool confirm=false,cancel=false;int tapped=-1;};

struct TitleRect {
    int x,y,w,h;
    bool contains(int px,int py) const {return px>=x && px<x+w && py>=y && py<y+h;}
};
struct TitleLayout {
    static constexpr int count(TitlePage page) {return page==TitlePage::Main ? 4 : page==TitlePage::Options ? 5 : 2;}
    // Original window-relative coordinates, without scaling the user's font.
    static constexpr int row_y(TitlePage page,int row) {
        return page==TitlePage::Music ? (row==0 ? 68 : 136) : 98-count(page)*10+row*20;
    }
    static constexpr TitleRect row(TitlePage page,int index) {
        return {42,row_y(page,index)-2,180,page==TitlePage::Music && index==0 ? 38 : 20};
    }
    static constexpr TitleRect transport(int button) {return {58+button*52,110,36,20};}
    // 0..4 selects a row; 5/6/7 are previous, play/pause, next in music test.
    static int hit(TitlePage page,int x,int y) {
        if(page==TitlePage::Music) for(int i=0;i<3;++i) if(transport(i).contains(x,y)) return 5+i;
        for(int i=0;i<count(page);++i) if(row(page,i).contains(x,y)) return i;
        return -1;
    }
};

class TitleMenu {
    static int ring(int value,int count) {return (value+count)%count;}
public:
    TitleSettings &settings;
    const bool can_continue;
    const int tracks;
    TitlePage page=TitlePage::Main;
    int selection=0,track=0;
    int audition=-1;
    bool audition_paused=false;
    TitleMenu(TitleSettings &options,bool continuation,int count)
        :settings(options),can_continue(continuation),tracks(count) {}
    TitleAction update(TitleInput input) {
        const int count=TitleLayout::count(page);
        if(input.tapped>=0) {
            if(page==TitlePage::Music && input.tapped>=5 && input.tapped<=7) {
                selection=0;
                input.horizontal=input.tapped==5 ? -1 : input.tapped==7 ? 1 : 0;
                input.confirm=input.tapped==6;
            } else if(input.tapped<count) {
                if(page==TitlePage::Main && input.tapped==1 && !can_continue) return TitleAction::None;
                selection=input.tapped;input.confirm=true;
            }
        } else if(input.vertical) {
            selection=ring(selection+input.vertical,count);
            if(page==TitlePage::Main && selection==1 && !can_continue)
                selection=ring(selection+input.vertical,count);
        }
        if(input.cancel) {
            if(page==TitlePage::Music) {page=TitlePage::Options;selection=3;return TitleAction::MusicExit;}
            if(page==TitlePage::Options) {page=TitlePage::Main;selection=2;}
            return TitleAction::None;
        }
        if(page==TitlePage::Options && selection<3 && (input.horizontal || input.confirm)) {
            const int direction=input.horizontal ? input.horizontal : 1;
            if(selection==0) settings.rank=rank_t(ring(int(settings.rank)+direction,4));
            if(selection==1) {settings.music=!settings.music;return TitleAction::MusicChanged;}
            if(selection==2) settings.reserve_lives=2+ring(settings.reserve_lives-2+direction,5);
        }
        if(page==TitlePage::Music && selection==0)
            track=ring(track+input.horizontal,tracks);
        if(!input.confirm) return TitleAction::None;
        if(page==TitlePage::Main) {
            if(selection==0) return TitleAction::Start;
            if(selection==1) return can_continue ? TitleAction::Continue : TitleAction::None;
            if(selection==2) {page=TitlePage::Options;selection=0;return TitleAction::None;}
            if(selection==3) return TitleAction::Scores;
            return TitleAction::None;
        }
        if(page==TitlePage::Options) {
            if(selection==3) {page=TitlePage::Music;selection=0;audition=-1;audition_paused=false;return TitleAction::MusicEnter;}
            if(selection==4) {page=TitlePage::Main;selection=2;}
            return TitleAction::None;
        }
        if(selection==0) {
            if(audition!=track) {audition=track;audition_paused=false;return TitleAction::PlayTrack;}
            audition_paused=!audition_paused;
            return audition_paused ? TitleAction::PauseTrack : TitleAction::ResumeTrack;
        }
        page=TitlePage::Options;selection=3;return TitleAction::MusicExit;
    }
};
