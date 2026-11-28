// Independent decimal-coordinate and state-machine model. The engine's leaf
// helper, vector helper, renderer masks and continuation selector are not used.
struct Form2LeafReference {
    struct Leaf {int flag=0,x=0,y=0,vx=0,vy=0,cel=-1;bool visible=false;} p[30];
    int spawned=0;
    bool tick(int frame,int interval,bool grace=true) {
        if(frame%interval==0) for(auto &l:p) if(!l.flag) {
            l.x=irand()%6400;l.y=1200+irand()%1000;
            const int target=irand()%640,angle=iatan2(64-l.y/10,target-l.x/10);
            l.vx=(40*Cos8(angle))>>8;l.vy=(40*Sin8(angle))>>8;
            l.flag=1;l.cel=-1;l.visible=false;++spawned;break;
        }
        if(frame%2) return false;
        for(auto &l:p) {
            switch(l.flag) {
            case 0: break;
            case 1: l.x+=l.vx;l.y+=l.vy;if(l.y<640) l.flag=2;break;
            case 2: case 3: case 4: break;
            case 5: l.flag=6;l.vy=3+irand()%2;l.vx=2;break;
            case 6:
                l.x+=l.vx;l.y+=l.vy;l.vy-=1;
                if(l.vy<=-2) {l.vy=30+irand()%20;l.vx=l.vx<0 ? 20 : -20;}
                if(l.y/10>=401) l.flag=0;
                break;
            default: assert(false);
            }
        }
        bool hit=false;const int player=player_get_state().x_position;
        for(auto &l:p) {
            l.visible=l.flag && l.x>=0 && l.x<6320 && l.y>=0 && l.y<3920;
            if(!l.flag) continue;
            if(l.flag==1) l.cel=0;
            else if(l.flag<6) {l.cel=l.flag+1;if(frame%4==0) l.flag+=1;}
            else {
                l.cel=l.vx<0 ? 1 : 2;
                hit|=!grace && l.y>=3681 && l.y<=3919 && l.x/10>=player+1 && l.x/10<=player+23;
            }
        }
        return hit;
    }
    void check(const SarielOpeningState &s) const {
        for(int i=0;i<30;++i) {
            const auto &a=s.leaves[i];const auto &b=p[i];
            assert(a.flag==b.flag && a.x==b.x && a.y==b.y && a.vx==b.vx && a.vy==b.vy && a.cel==b.cel && a.visible==b.visible);
        }
    }
};
