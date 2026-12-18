#include "cbase.h"
#include "hud.h"
#include "hudelement.h"
#include "iclientmode.h"
#include "c_portal_player.h"
#include <vgui/ISurface.h>
#include <vgui_controls/Panel.h>

#include "tier0/memdbgon.h"

#if USE_SLOWTIME

using namespace vgui;

class CHudSlowTime : public CHudElement, public Panel
{
	DECLARE_CLASS_SIMPLE( CHudSlowTime, Panel );

public:
	CHudSlowTime( const char *pElementName );

	virtual bool ShouldDraw( void );

protected:
	virtual void ApplySchemeSettings( IScheme *pScheme );
	virtual void Paint( void );

private:
	float GetFraction( C_Portal_Player *pPlayer ) const;

	Color m_BackgroundColor;
	Color m_ActiveColor;
	Color m_IdleColor;
};

DECLARE_HUDELEMENT( CHudSlowTime );

CHudSlowTime::CHudSlowTime( const char *pElementName ) : CHudElement( pElementName ), BaseClass( NULL, "HudSlowTime" )
{
	SetParent( GetClientMode()->GetViewport() );
	SetHiddenBits( HIDEHUD_PLAYERDEAD | HIDEHUD_NEEDSUIT );
}

void CHudSlowTime::ApplySchemeSettings( IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );
	SetPaintBackgroundEnabled( false );

	int nScreenWide, nScreenTall;
	surface()->GetScreenSize( nScreenWide, nScreenTall );
	int nWide = nScreenWide / 5;
	int nTall = MAX( 6, nScreenTall / 120 );
	SetBounds( ( nScreenWide - nWide ) / 2, nScreenTall - nTall * 6, nWide, nTall );

	m_BackgroundColor = Color( 0, 0, 0, 128 );
	m_ActiveColor = Color( 255, 176, 0, 220 );
	m_IdleColor = Color( 120, 200, 255, 160 );
}

float CHudSlowTime::GetFraction( C_Portal_Player *pPlayer ) const
{
	float flMaximum = pPlayer->GetSlowTimeMaximum();
	if ( flMaximum <= 0.0f )
		return 0.0f;

	return clamp( pPlayer->GetSlowTimeRemaining() / flMaximum, 0.0f, 1.0f );
}

bool CHudSlowTime::ShouldDraw( void )
{
	C_Portal_Player *pPlayer = C_Portal_Player::GetLocalPortalPlayer();
	if ( !pPlayer || pPlayer->GetSlowTimeMaximum() <= 0.0f )
		return false;

	if ( !pPlayer->IsSlowingTime() && GetFraction( pPlayer ) >= 1.0f )
		return false;

	return CHudElement::ShouldDraw();
}

void CHudSlowTime::Paint( void )
{
	C_Portal_Player *pPlayer = C_Portal_Player::GetLocalPortalPlayer();
	if ( !pPlayer )
		return;

	int nWide, nTall;
	GetSize( nWide, nTall );

	surface()->DrawSetColor( m_BackgroundColor );
	surface()->DrawFilledRect( 0, 0, nWide, nTall );

	int nFill = (int)( nWide * GetFraction( pPlayer ) );
	surface()->DrawSetColor( pPlayer->IsSlowingTime() ? m_ActiveColor : m_IdleColor );
	surface()->DrawFilledRect( 0, 0, nFill, nTall );
}

#endif // USE_SLOWTIME
