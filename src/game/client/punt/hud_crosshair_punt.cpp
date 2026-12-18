#include "cbase.h"
#include "hud.h"
#include "hudelement.h"
#include "iclientmode.h"
#include "c_baseplayer.h"
#include "collisionutils.h"
#include "portal/c_trigger_portal_cleanser.h"
#include "rmlui/rmlui_panel.h"
#include "punt_rml_menus.h"
#include "punt/weapon_echo.h"
#include "punt/punt_shareddefs.h"
#include "punt/punt_collisiongroups.h"

#include "tier0/memdbgon.h"

extern ConVar puntgun_enabled;
extern ConVar puntgun_echo_hull_size;
extern ConVar puntgun_pulldistance;
extern ConVar crosshair;

static ConVar punt_crosshair_debug( "punt_crosshair_debug", "0", 0, "Print what the PUNT crosshair trace hits when it changes." );

static const Color s_ColorTarget( 128, 192, 128, 255 );
static const Color s_ColorReady( 100, 150, 150, 255 );
static const Color s_ColorDisabled( 150, 150, 150, 255 );
static const Color s_ColorNoWeapon( 220, 220, 220, 255 );
static const Color s_ColorNoHit( 244, 104, 66, 255 );

#define PUNT_CROSSHAIR_TRACE_MASK ( CONTENTS_SOLID | CONTENTS_WINDOW | CONTENTS_MOVEABLE | CONTENTS_MONSTER | CONTENTS_DEBRIS | CONTENTS_HITBOX )

class CHudCrosshairPunt : public CRmlUiPanel, public CHudElement
{
	DECLARE_CLASS_SIMPLE( CHudCrosshairPunt, CRmlUiPanel );

public:
	CHudCrosshairPunt( const char *pElementName );

	virtual void Init();
	virtual void VidInit();
	virtual bool ShouldDraw();
	virtual bool WantsHudLayoutEntry() const { return false; }
	bool ScaleWithScreen() const override { return false; }
	virtual void OnThink();

private:
	void SetPartColor( const char *pszId, const Color &color );
	void SetSidesColor( const Color &color );
	void SetVerticalColor( const Color &color );
	void SetAllColor( const Color &color );
	void UpdateCrosshair();

	bool m_bLoaded;
	bool m_bSidesVisible;
	Color m_Colors[5];
	char m_szDebugState[256];
};

DECLARE_HUDELEMENT( CHudCrosshairPunt );

static const char *s_pszCrosshairParts[5] = { "left", "right", "top", "bottom", "center" };

CHudCrosshairPunt::CHudCrosshairPunt( const char *pElementName ) :
	CRmlUiPanel( NULL, "HudCrosshairPunt", false ),
	CHudElement( pElementName ),
	m_bLoaded( false ),
	m_bSidesVisible( true )
{
	m_szDebugState[0] = 0;
	SetParent( GetClientMode()->GetViewport() );
	SetHiddenBits( HIDEHUD_PLAYERDEAD | HIDEHUD_CROSSHAIR );
	for ( int i = 0; i < ARRAYSIZE( m_Colors ); ++i )
		m_Colors[i] = Color( 0, 0, 0, 0 );
}

void CHudCrosshairPunt::Init()
{
	if ( m_bLoaded || !PuntRmlUi_Init() )
		return;
	m_bLoaded = LoadDocument( "crosshair/crosshair.rml" );
	if ( !m_bLoaded )
		Warning( "Failed to load crosshair/crosshair.rml\n" );
}

void CHudCrosshairPunt::VidInit()
{
	Init();
	InvalidateLayout();
}

bool CHudCrosshairPunt::ShouldDraw()
{
	C_BasePlayer *pPlayer = C_BasePlayer::GetLocalPlayer();
	if ( !pPlayer || pPlayer->GetLaggedMovementValue() <= 0.0f )
		return false;

	return m_bLoaded && crosshair.GetBool() && engine->IsInGame() && !engine->IsLevelMainMenuBackground() && CHudElement::ShouldDraw();
}

void CHudCrosshairPunt::OnThink()
{
	BaseClass::OnThink();
	vgui::Panel *pParent = GetParent();
	if ( pParent && ( GetWide() != pParent->GetWide() || GetTall() != pParent->GetTall() ) )
	{
		SetPos( 0, 0 );
		SetSize( pParent->GetWide(), pParent->GetTall() );
	}
	UpdateCrosshair();
}

void CHudCrosshairPunt::SetPartColor( const char *pszId, const Color &color )
{
	for ( int i = 0; i < ARRAYSIZE( s_pszCrosshairParts ); ++i )
	{
		if ( V_strcmp( s_pszCrosshairParts[i], pszId ) )
			continue;
		if ( m_Colors[i] == color )
			return;
		m_Colors[i] = color;
		break;
	}
	char szValue[64];
	V_snprintf( szValue, sizeof( szValue ), "rgba(%d,%d,%d,%d)", color.r(), color.g(), color.b(), color.a() );
	SetElementProperty( pszId, "image-color", szValue );
}

void CHudCrosshairPunt::SetSidesColor( const Color &color )
{
	SetPartColor( "left", color );
	SetPartColor( "right", color );
}

void CHudCrosshairPunt::SetVerticalColor( const Color &color )
{
	SetPartColor( "top", color );
	SetPartColor( "bottom", color );
}

void CHudCrosshairPunt::SetAllColor( const Color &color )
{
	SetVerticalColor( color );
	SetSidesColor( color );
	SetPartColor( "center", color );
}

static bool IsBlockedByPuntCleanser( const trace_t &tr )
{
	const CUtlVector< ITriggerPortalCleanserAutoList * > &fields = ITriggerPortalCleanserAutoList::AutoList();
	for ( int i = 0; i < fields.Count(); ++i )
	{
		C_TriggerPuntCleanser *pField = dynamic_cast< C_TriggerPuntCleanser * >( fields[i]->GetEntity() );
		if ( !pField || pField->IsDormant() || !pField->IsEnabled() )
			continue;

		ICollideable *pCollide = pField->GetCollideable();
		trace_t hit;
		if ( IntersectRayWithOBB( tr.startpos, tr.endpos - tr.startpos, pCollide->GetCollisionOrigin(),
			pCollide->GetCollisionAngles(), pCollide->OBBMins(), pCollide->OBBMaxs(), 0.0f, &hit ) )
			return true;
	}
	return false;
}

void CHudCrosshairPunt::UpdateCrosshair()
{
	C_BasePlayer *pPlayer = C_BasePlayer::GetLocalPlayer();
	C_WeaponECHO *pEcho = pPlayer ? dynamic_cast< C_WeaponECHO * >( pPlayer->GetActiveWeapon() ) : NULL;
	const bool bSidesVisible = pEcho != NULL;
	if ( bSidesVisible != m_bSidesVisible )
	{
		m_bSidesVisible = bSidesVisible;
		SetElementProperty( "sides", "visibility", bSidesVisible ? "visible" : "hidden" );
	}
	if ( !pEcho )
	{
		if ( punt_crosshair_debug.GetBool() && V_strcmp( m_szDebugState, "no echo" ) )
		{
			V_strncpy( m_szDebugState, "no echo", sizeof( m_szDebugState ) );
			Msg( "PUNT crosshair: no echo\n" );
		}
		SetAllColor( s_ColorNoWeapon );
		return;
	}

	Vector vecForward;
	pPlayer->EyeVectors( &vecForward );
	const Vector vecStart = pPlayer->Weapon_ShootPosition();
	const float flHull = puntgun_echo_hull_size.GetFloat();
	const Vector vecHull( flHull, flHull, flHull );
	trace_t tr;
	UTIL_TraceHull( vecStart, vecStart + vecForward * 65535.0f, -vecHull, vecHull, PUNT_CROSSHAIR_TRACE_MASK, pPlayer, PUNT_COLLISION_GROUP_ECHO, &tr );

	const bool bBlocked = tr.m_pEnt && IsBlockedByPuntCleanser( tr );
	const bool bActivate = tr.m_pEnt && tr.m_pEnt->GetPuntState() == PUNTSTATE_ACTIVATION;
	const bool bPickup = tr.m_pEnt && tr.m_pEnt->GetPickupState() == 0;
	const float flDistance = bPickup ? tr.m_pEnt->CollisionProp()->CalcDistanceFromPoint( pPlayer->WorldSpaceCenter() ) : -1.0f;
	const bool bInRange = bPickup && flDistance < puntgun_pulldistance.GetFloat();

	if ( punt_crosshair_debug.GetBool() )
	{
		char szState[256];
		V_snprintf( szState, sizeof( szState ), "ent %s world %d fraction %.3f enabled %d punt %d pickup %d dist %.1f blocked %d", tr.m_pEnt ? tr.m_pEnt->GetClassname() : "none",
			tr.DidHitWorld() ? 1 : 0, tr.fraction, puntgun_enabled.GetInt(), tr.m_pEnt ? tr.m_pEnt->GetPuntState() : -1, tr.m_pEnt ? tr.m_pEnt->GetPickupState() : -1,
			flDistance, bBlocked );
		if ( V_strcmp( szState, m_szDebugState ) )
		{
			V_strncpy( m_szDebugState, szState, sizeof( m_szDebugState ) );
			Msg( "PUNT crosshair: %s\n", szState );
		}
	}

	if ( !tr.m_pEnt )
	{
		SetAllColor( s_ColorNoHit );
		return;
	}
	if ( bBlocked )
	{
		SetAllColor( s_ColorDisabled );
		return;
	}

	const Color &base = puntgun_enabled.GetBool() ? s_ColorReady : s_ColorDisabled;
	SetVerticalColor( bActivate ? s_ColorTarget : base );
	SetSidesColor( bInRange ? s_ColorTarget : ( bPickup ? s_ColorReady : base ) );
	SetPartColor( "center", ( bActivate || bInRange ) ? s_ColorTarget : base );
}
