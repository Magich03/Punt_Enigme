#include "cbase.h"
#include "paint_gamemovement.h"

#include "tier0/memdbgon.h"

CPaintGameMovement::CPaintGameMovement()
{
}

static CPaintGameMovement g_GameMovement;
IGameMovement *g_pGameMovement = ( IGameMovement * )&g_GameMovement;

EXPOSE_SINGLE_INTERFACE_GLOBALVAR( CGameMovement, IGameMovement, INTERFACENAME_GAMEMOVEMENT, g_GameMovement );
