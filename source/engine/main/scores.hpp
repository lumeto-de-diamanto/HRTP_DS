#pragma once
#include "rank.h"
#include <cstdint>
#include <cstring>

enum class ScoreRoute : uint8_t {None,Shrine,Makai,Jigoku};
struct ScoreEntry {
    uint32_t score=0;
    uint16_t name[8]{};
    uint8_t stage=1;
    ScoreRoute route=ScoreRoute::None;
    bool cleared=false;
};
inline constexpr uint16_t score_symbols[]={0x212a,0x2129,0x2174,0x2175,0x2176,0x2178,0x2179,0x2221,0x2167,
    0x2168,0x2169,0x216a,0x2144,0x2148,0x2149,0x213f,0x2125,0x2126};
inline constexpr uint16_t score_default_name[]={0x456c,0x4a7d,0x217a,0x704d,0x305b,0x4541,0x2121,0x2121}; // 東方★靈異伝
inline bool score_name_char(uint16_t c) {
    if(c==0x2121 || (c>=0x2330 && c<=0x2339) || (c>=0x2341 && c<=0x235a) || (c>=0x2361 && c<=0x237a)) return true;
    for(auto symbol:score_symbols) if(c==symbol) return true;
    for(auto letter:score_default_name) if(c==letter) return true;
    return false;
}
inline bool score_entry_valid(const ScoreEntry &entry) {
    for(auto c:entry.name) if(!score_name_char(c)) return false;
    if(entry.stage<1 || entry.stage>20 || unsigned(entry.route)>unsigned(ScoreRoute::Jigoku)) return false;
    if(entry.cleared) return entry.stage==20 && (entry.route==ScoreRoute::Makai || entry.route==ScoreRoute::Jigoku);
    return entry.route==ScoreRoute::None || (entry.stage<=5 ? entry.route==ScoreRoute::Shrine :
        entry.route==ScoreRoute::Makai || entry.route==ScoreRoute::Jigoku);
}
struct ScoreBook {
    ScoreEntry entries[4][10]{};
    void defaults() {
        for(auto &table:entries) for(unsigned i=0;i<10;++i) {
            table[i]={};table[i].score=1000-i*100;table[i].stage=10-i;
            std::memcpy(table[i].name,score_default_name,sizeof(score_default_name));
        }
    }
    int place(rank_t difficulty,uint32_t score) const {
        if(unsigned(difficulty)>=4) return -1;
        for(int i=0;i<10;++i) if(score>=entries[difficulty][i].score) return i;
        return -1;
    }
    bool insert(rank_t difficulty,const ScoreEntry &entry) {
        const int at=place(difficulty,entry.score);
        if(at<0 || !score_entry_valid(entry)) return false;
        for(int i=9;i>at;--i) entries[difficulty][i]=entries[difficulty][i-1];
        entries[difficulty][at]=entry;return true;
    }
};

struct ScoreNameEditor {
    uint16_t name[8]{};
    unsigned cursor=0,page=0,key=0;
    bool tabs=false;
    unsigned tab=0;
    ScoreNameEditor() {for(auto &c:name) c=0x2121;}
    unsigned count() const {return page==2 ? 31 : 29;}
    uint16_t character(unsigned index) const {
        const unsigned normal=page==2 ? 28 : 26;
        if(index==normal) return 0x2121; // SP
        if(index==normal+1) return 0xfffe; // DEL
        if(index==normal+2) return 0xffff; // 終
        if(index>=normal) return 0;
        if(page<2) return (page ? 0x2341 : 0x2361)+index;
        return index<18 ? score_symbols[index] : 0x2330+index-18;
    }
    void change_page(int direction) {page=(page+3+direction)%3;if(key>=count()) key=count()-1;if(tabs) tab=page;}
    void move(int horizontal,int vertical) {
        if(tabs) {
            if(horizontal<0 && tab) --tab;
            if(horizontal>0 && tab<2) ++tab;
            if(vertical) {
                key=tab==0 ? 1 : tab==1 ? 4 : 6;
                if(vertical<0) {key+=24;if(key>=count()) key=count()-1;}
                tabs=false;
            }
            return;
        }
        if((vertical<0 && key<8) || (vertical>0 && key>=24)) {tabs=true;tab=page;return;}
        int next=int(key)+horizontal+vertical*8;
        do {next=(next+32)%32;if(unsigned(next)<count()) break;next+=vertical ? vertical*8 : horizontal;} while(true);
        key=unsigned(next);
    }
    void backspace() {if(cursor) --cursor;name[cursor]=0x2121;}
    bool activate() {
        if(tabs) {page=tab;if(key>=count()) key=count()-1;return false;}
        const auto c=character(key);
        if(c==0xffff) return true;
        if(c==0xfffe) {backspace();return false;}
        if(c) {
            if(cursor<8) name[cursor++]=c;
            if(cursor==8) key=count()-1;
        }
        return false;
    }
    int hit(int x,int y) const {
        if(x<8 || x>=248 || y<96 || y>=192) return -1;
        const unsigned index=((y-96)/24)*8+(x-8)/30;
        return index<count() ? int(index) : -1;
    }
};

// Portable, bounded DS format. No raw struct dumps, encoded PC-98 name bytes,
// unchecked counts, or host/compiler-dependent padding on disk.
constexpr unsigned score_file_size=24+4*10*24;
inline uint32_t score_u32(const uint8_t *p) {return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);}
inline void score_put32(uint8_t *p,uint32_t n) {for(unsigned i=0;i<4;++i) p[i]=uint8_t(n>>(i*8));}
inline uint32_t score_crc(const uint8_t *data) {
    uint32_t crc=~0u;
    for(unsigned i=0;i<score_file_size;++i) {
        crc^=i>=20 && i<24 ? 0 : data[i];
        for(unsigned bit=0;bit<8;++bit) crc=(crc>>1)^((crc&1) ? 0xedb88320u : 0);
    }
    return ~crc;
}
inline void score_encode(const ScoreBook &book,uint32_t generation,uint8_t *data) {
    std::memset(data,0,score_file_size);std::memcpy(data,"HRSCORE1",8);
    score_put32(data+8,1);score_put32(data+12,score_file_size);score_put32(data+16,generation);
    unsigned offset=24;
    for(const auto &table:book.entries) for(const auto &e:table) {
        auto *p=data+offset;score_put32(p,e.score);
        for(unsigned i=0;i<8;++i) {p[4+i*2]=uint8_t(e.name[i]);p[5+i*2]=uint8_t(e.name[i]>>8);}
        p[20]=e.stage;p[21]=unsigned(e.route);p[22]=e.cleared;offset+=24;
    }
    score_put32(data+20,score_crc(data));
}
inline bool score_decode(const uint8_t *data,unsigned size,ScoreBook &out,uint32_t &generation) {
    if(!data || size!=score_file_size || std::memcmp(data,"HRSCORE1",8) || score_u32(data+8)!=1 ||
       score_u32(data+12)!=size || score_u32(data+20)!=score_crc(data)) return false;
    ScoreBook candidate;unsigned offset=24;
    for(auto &table:candidate.entries) for(unsigned row=0;row<10;++row) {
        const auto *p=data+offset;auto &e=table[row];e.score=score_u32(p);
        for(unsigned i=0;i<8;++i) e.name[i]=p[4+i*2]|(p[5+i*2]<<8);
        if(p[22]>1 || p[23]) return false;
        e.stage=p[20];e.route=ScoreRoute(p[21]);e.cleared=p[22];
        if(!score_entry_valid(e) || (row && e.score>table[row-1].score)) return false;
        offset+=24;
    }
    out=candidate;generation=score_u32(data+16);return true;
}
