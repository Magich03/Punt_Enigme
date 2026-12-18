#ifndef PAINT_GAMEMOVEMENT_H
#define PAINT_GAMEMOVEMENT_H
#ifdef _WIN32
#pragma once
#endif

#include "portal_gamemovement.h"

class CPaintGameMovement : public CPortalGameMovement
{
public:
	DECLARE_CLASS( CPaintGameMovement, CPortalGameMovement );

	CPaintGameMovement();
};

#endif // PAINT_GAMEMOVEMENT_H
