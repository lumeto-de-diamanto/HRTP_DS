#pragma once
#include <nds.h>

namespace score_backup {
// Emulator build ONLY. Never select this if flashcart FAT initialization fails.
class NativeBus {
    u16 saved_control_=0,saved_owner_=0;
    bool acquired_=false;
    bool idle() {
        for(unsigned i=0;i<100000;++i) if(!(REG_AUXSPICNT&CARD_SPI_BUSY)) return true;
        return false;
    }
public:
    bool begin() {
        saved_owner_=REG_EXMEMCNT;sysSetCardOwner(BUS_OWNER_ARM9);acquired_=true;
        saved_control_=REG_AUXSPICNT;
        return idle();
    }
    bool transfer(uint8_t value,bool hold,uint8_t &reply) {
        if(!idle()) return false;
        // DeSmuME needs a disabled -> non-held control edge for standalone
        // commands (WREN). Never drop an active HOLD before its final byte.
        if(!hold && !(REG_AUXSPICNT&0x40)) REG_AUXSPICNT=0;
        REG_AUXSPICNT=0xa000|(hold ? 0x40 : 0);
        REG_AUXSPIDATA=value;
        if(!idle()) return false;
        reply=REG_AUXSPIDATA;return true;
    }
    void end() {
        if(!acquired_) return;
        REG_AUXSPICNT=0; // release chip select on every success/failure path
        if(idle()) REG_AUXSPICNT=saved_control_&~(CARD_SPI_BUSY|0x40);
        REG_EXMEMCNT=saved_owner_;acquired_=false;
    }
};
}
