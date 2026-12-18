#ifndef PUNCTUAL_LIGHT_H
#define PUNCTUAL_LIGHT_H
#pragma once

#include "materialsystem/ipunctuallight.h"

IPunctualLightsMgr *PunctualLightsMgr();
void GetPunctualLightingState( PunctualLightingState_t &state );

#endif
