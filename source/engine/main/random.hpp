#pragma once

#include "nds/ndstypes.h"

void initialize_irand(uint32 seed);

int irand();

#ifdef HRTP_HOST_TEST
// Deterministic snapshot/restore for host oracles; normal gameplay only seeds/draws.
struct IrandState {uint32 x[5],counter;};
IrandState irand_state();
void irand_restore(const IrandState &state);
#endif
