#include "cbase.h"
#include "basecombatweapon_shared.h"
#include "baseviewmodel_shared.h"
#ifdef CLIENT_DLL
#define CPuntWounded C_PuntWounded
#else
#include "eventqueue.h"
#endif
#include "tier0/memdbgon.h"

namespace
{
struct WoundedKey
{
	float time;
	Vector eye;
	QAngle look;
};

const WoundedKey route[] =
{
	{ 0.00f, Vector( 1728, -3808, 251 ), QAngle( 12, 0, 3 ) },
	{ 1.40f, Vector( 1729, -3808, 249 ), QAngle( 3, 0, 1 ) },
	{ 2.20f, Vector( 1740, -3808, 248 ), QAngle( -6, 0, -2 ) },
	{ 3.20f, Vector( 1820, -3808, 250 ), QAngle( -21, -1, 0 ) },
	{ 5.40f, Vector( 1984, -3808, 250 ), QAngle( -26, 0, 0 ) },
	{ 7.96f, Vector( 2176, -3808, 378 ), QAngle( -10, 0, -1 ) },
	{ 9.67f, Vector( 2304, -3808, 378 ), QAngle( -23, 0, 1 ) },
	{ 12.23f, Vector( 2496, -3808, 506 ), QAngle( -3, 1, 0 ) },
	{ 14.55f, Vector( 2670, -3808, 506 ), QAngle( 0, 15, 0 ) },
	{ 15.79f, Vector( 2740, -3808, 503 ), QAngle( 9, 26, -2 ) },
	{ 17.69f, Vector( 2740, -3832, 505 ), QAngle( 19, -52, 0 ) },
	{ 18.85f, Vector( 2740, -3890, 506 ), QAngle( 7, -90, 0 ) },
	{ 20.50f, Vector( 2740, -3990, 505 ), QAngle( -10, -91, 1 ) },
	{ 21.70f, Vector( 2740, -4080, 570 ), QAngle( 6, -88, 0 ) },
	{ 26.97f, Vector( 2740, -4475, 570 ), QAngle( 19, -58, 2 ) },
	{ 28.10f, Vector( 2756, -4535, 560 ), QAngle( 26, -5, 1 ) },
	{ 28.95f, Vector( 2798, -4544, 541 ), QAngle( 32, 1, 0 ) },
	{ 35.10f, Vector( 3050, -4544, 443 ), QAngle( 36, 3, 0 ) },
	{ 40.10f, Vector( 3255, -4544, 362 ), QAngle( 26, 10, 1 ) },
	{ 41.65f, Vector( 3318, -4539, 338 ), QAngle( 24, 42, -3 ) },
	{ 43.14f, Vector( 3338, -4470, 310 ), QAngle( 16, 85, 0 ) },
	{ 45.30f, Vector( 3344, -4310, 310 ), QAngle( 29, 91, 0 ) },
	{ 45.77f, Vector( 3344, -4275, 300 ), QAngle( 32, 90, 2 ) },
	{ 46.32f, Vector( 3344, -4232, 166 ), QAngle( 19, 89, -5 ) },
	{ 46.97f, Vector( 3340, -4207, 168 ), QAngle( 10, 101, -1 ) },
	{ 48.40f, Vector( 3305, -4110, 155 ), QAngle( 8, 98, 1 ) },
	{ 50.52f, Vector( 3300, -3960, 129 ), QAngle( 9, 83, 0 ) },
	{ 52.62f, Vector( 3326, -3805, 104 ), QAngle( 8, 59, 1 ) },
	{ 54.26f, Vector( 3400, -3710, 94 ), QAngle( 1, 55, 0 ) },
	{ 56.62f, Vector( 3450, -3540, 107 ), QAngle( -3, 79, -1 ) },
	{ 57.98f, Vector( 3460, -3440, 122 ), QAngle( 2, 70, 0 ) },
	{ 60.52f, Vector( 3460, -3250, 123 ), QAngle( 1, 49, 1 ) },
	{ 61.73f, Vector( 3480, -3165, 130 ), QAngle( -1, 24, 0 ) },
	{ 62.53f, Vector( 3520, -3125, 133 ), QAngle( 0, 17, -1 ) },
	{ 62.94f, Vector( 3531, -3116, 134 ), QAngle( -3, 32, -2 ) },
	{ 63.43f, Vector( 3531, -3116, 133 ), QAngle( 0, 40, 0 ) },
	{ 64.38f, Vector( 3531, -3116, 132 ), QAngle( 2, 41, 1 ) },
	{ 64.68f, Vector( 3533, -3115, 131 ), QAngle( 6, 38, 2 ) },
	{ 65.39f, Vector( 3564, -3103, 134 ), QAngle( 0, 42, -1 ) },
	{ 66.05f, Vector( 3599, -3090, 135 ), QAngle( -3, 16, -2 ) },
	{ 66.62f, Vector( 3628, -3080, 132 ), QAngle( -5, -38, 2 ) },
	{ 66.93f, Vector( 3642, -3076, 131 ), QAngle( -4, -44, 3 ) },
	{ 67.62f, Vector( 3661, -3072, 129 ), QAngle( -2, 81, -3 ) },
	{ 68.12f, Vector( 3662, -3072, 129 ), QAngle( -3, 88, 1 ) },
	{ 68.90f, Vector( 3662, -3072, 127 ), QAngle( -7, 87, 0 ) },
	{ 69.40f, Vector( 3662, -3072, 126 ), QAngle( -9, 89, 2 ) },
	{ 69.74f, Vector( 3662, -3072, 126 ), QAngle( -4, 90, 0 ) },
	{ 69.90f, Vector( 3668, -3079, 122 ), QAngle( -18, 35, 29 ) },
	{ 70.18f, Vector( 3700, -3082, 121 ), QAngle( 12, 6, 14 ) },
	{ 70.65f, Vector( 3768, -3079, 133 ), QAngle( 5, 3, -7 ) },
	{ 71.19f, Vector( 3838, -3073, 125 ), QAngle( 15, 2, 4 ) },
	{ 71.65f, Vector( 3884, -3072, 130 ), QAngle( 10, 0, 0 ) },
};

float Blend( float t, float start, float end )
{
	float u = clamp( ( t - start ) / ( end - start ), 0.0f, 1.0f );
	return u * u * ( 3 - 2 * u );
}

float Stride( float t )
{
	return ( t - 1.45f ) * 1.64f - clamp( t - 28.1f, 0.0f, 13.55f ) * 0.46f;
}

float Slope( float a, float b )
{
	return a * b <= 0 ? 0.0f : 2 * a * b / ( a + b );
}

void SampleWalk( float t, float balance, Vector &eye, QAngle &look, float &motion )
{
	const int last = ARRAYSIZE( route ) - 1;
	int i = 0;
	while ( i < last - 1 && route[i+1].time < t ) ++i;
	const WoundedKey &a = route[MAX( 0, i-1 )], &b = route[i];
	const WoundedKey &c = route[i+1], &d = route[MIN( i+2, last )];
	const float dt = c.time - b.time;
	const float u = clamp( ( t - b.time ) / dt, 0.0f, 1.0f );
	float speed = 0;
	for ( int j = 0; j < 6; ++j )
	{
		float va = j < 3 ? a.eye[j] : a.look[j-3];
		float vb = j < 3 ? b.eye[j] : b.look[j-3];
		float vc = j < 3 ? c.eye[j] : c.look[j-3];
		float vd = j < 3 ? d.eye[j] : d.look[j-3];
		float v = ( vc - vb ) / dt;
		float m = i > 0 ? Slope( ( vb - va ) / ( b.time - a.time ), v ) : 0;
		float n = i+1 < last ? Slope( v, ( vd - vc ) / ( d.time - c.time ) ) : 0;
		float value = vb + u*u*(3-2*u)*(vc-vb) + dt*u*(1-u)*((1-u)*m-u*n);
		if ( j < 3 ) eye[j] = value;
		else look[j-3] = value;
		if ( j < 2 )
		{
			float dv = 6*u*(1-u)*v + (1-u)*(1-3*u)*m + u*(3*u-2)*n;
			speed += dv * dv;
		}
	}
	motion = clamp( sqrtf( speed ) / 75.0f, 0.0f, 1.0f ) * Blend( t, 1.45f, 2.3f );
	float step = Stride( t ) * M_PI;
	float sway = sinf( step ) * motion;
	float lean = balance * sinf( 2.45f * t );
	eye.z += 0.48f * sinf( 2.6f * t ) - motion * ( 1.12f * cosf( 2*step ) + 0.62f * sinf( step ) );
	look.x += 0.31f * sinf( 2.6f * t ) + 0.44f * sway;
	look.z += 0.78f * sway + 2.4f * lean;
}
}

class CPuntWounded : public CBaseCombatWeapon
{
public:
	DECLARE_CLASS( CPuntWounded, CBaseCombatWeapon );
	DECLARE_NETWORKCLASS();
	bool HasAnyAmmo() override { return true; }
	void PrimaryAttack() override {}
	void SecondaryAttack() override {}
	CNetworkVar( float, m_flWalkStart );
	CNetworkVar( float, m_flBalance );
	CNetworkVar( float, m_flPace );
	CNetworkVar( float, m_flBlindStart );
#ifndef CLIENT_DLL
	DECLARE_DATADESC();
	DECLARE_ENT_SCRIPTDESC();
	void ScriptSetSpeed( float speed, float duration );
	void ScriptSetBalancePose( float weight, float duration );
	void ScriptPlayGesture( int gesture, bool restart );
	float m_flTargetBalance, m_flBalanceRate, m_flTargetSpeed, m_flSpeedRate;
	void BeginWalk( inputdata_t &data );
	void WalkThink();
	int m_iLastStep;
#endif
};

IMPLEMENT_NETWORKCLASS_ALIASED( PuntWounded, DT_PuntWounded )
BEGIN_NETWORK_TABLE( CPuntWounded, DT_PuntWounded )
#ifdef CLIENT_DLL
	RecvPropFloat( RECVINFO( m_flWalkStart ) ),
	RecvPropFloat( RECVINFO( m_flBalance ) ),
	RecvPropFloat( RECVINFO( m_flPace ) ),
	RecvPropFloat( RECVINFO( m_flBlindStart ) ),
#else
	SendPropTime( SENDINFO( m_flWalkStart ) ),
	SendPropFloat( SENDINFO( m_flBalance ), 9, 0, 0.0f, 1.0f ),
	SendPropFloat( SENDINFO( m_flPace ), 12, 0, 0.0f, 256.0f ),
	SendPropTime( SENDINFO( m_flBlindStart ) ),
#endif
END_NETWORK_TABLE()

#ifdef CLIENT_DLL
LINK_ENTITY_TO_CLASS( weapon_gunless_wounded, C_PuntWounded );

static void WoundedLayer( CBaseViewModel *vm, int index, const char *name, float cycle, float weight )
{
	if ( vm->GetNumAnimOverlays() <= index ) return;
	CAnimationLayer *layer = vm->GetAnimOverlay( index );
	if ( weight <= 0 )
	{
		layer->SetWeight( 0 );
		return;
	}
	int seq = vm->LookupSequence( name );
	if ( seq < 0 ) return;
	if ( layer->GetSequence() != seq )
	{
		layer->Reset();
		layer->SetSequence( seq );
	}
	layer->SetOrder( index );
	layer->SetWeight( weight );
	layer->SetCycle( cycle );
}

void PuntWoundedView( C_BasePlayer *player, Vector &eye, QAngle &look )
{
	if ( !player || player->GetLaggedMovementValue() > 0 || player->GetVehicle() || !player->GetActiveWeapon() ) return;
	CPuntWounded *arms = dynamic_cast< CPuntWounded * >( player->GetActiveWeapon() );
	if ( !arms || arms->m_flWalkStart <= 0 ) return;
	float t = MAX( 0.0f, gpGlobals->curtime - arms->m_flWalkStart );
	float motion;
	SampleWalk( t, arms->m_flBalance, eye, look, motion );
	CBaseViewModel *vm = player->GetViewModel();
	if ( !vm || vm->GetOwningWeapon() != arms || !vm->GetModelPtr() ) return;
	motion = MIN( motion, clamp( arms->m_flPace.Get() / 75.0f, 0.0f, 1.0f ) );
	vm->SetPoseParameter( "balance", arms->m_flBalance );
	vm->SetPoseParameter( "locomotion_forward", motion );
	WoundedLayer( vm, 3, "vm_anim_walk_loop", fmodf( t / 3.1667f, 1.0f ), motion );
	float blind = arms->m_flBlindStart > 0 ? ( gpGlobals->curtime - arms->m_flBlindStart ) / 2.7667f : 0.0f;
	WoundedLayer( vm, 4, "g_wounded_blinded", clamp( blind, 0.0f, 0.999f ),
		Blend( blind, 0, 0.09f ) * ( 1 - Blend( blind, 0.88f, 1.0f ) ) );
}
#else
LINK_ENTITY_TO_CLASS( weapon_gunless_wounded, CPuntWounded );
BEGIN_ENT_SCRIPTDESC( CPuntWounded, CBaseCombatWeapon, "Wounded first-person movement" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptSetSpeed, "SetSpeed", "" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptSetBalancePose, "SetBalancePose", "" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptPlayGesture, "PlayGesture", "" )
END_SCRIPTDESC();

BEGIN_DATADESC( CPuntWounded )
	DEFINE_FIELD( m_flBalance, FIELD_FLOAT ),
	DEFINE_FIELD( m_flPace, FIELD_FLOAT ),
	DEFINE_FIELD( m_flBlindStart, FIELD_TIME ),
	DEFINE_FIELD( m_flTargetBalance, FIELD_FLOAT ),
	DEFINE_FIELD( m_flBalanceRate, FIELD_FLOAT ),
	DEFINE_FIELD( m_flTargetSpeed, FIELD_FLOAT ),
	DEFINE_FIELD( m_flSpeedRate, FIELD_FLOAT ),
	DEFINE_FIELD( m_flWalkStart, FIELD_TIME ),
	DEFINE_FIELD( m_iLastStep, FIELD_INTEGER ),
	DEFINE_INPUTFUNC( FIELD_VOID, "BeginWalk", BeginWalk ),
	DEFINE_THINKFUNC( WalkThink ),
END_DATADESC()

void CPuntWounded::ScriptSetSpeed( float speed, float duration )
{
	m_flTargetSpeed = clamp( speed, 0.0f, 256.0f );
	m_flSpeedRate = fabsf( m_flTargetSpeed - m_flPace ) / MAX( duration, TICK_INTERVAL );
}

void CPuntWounded::ScriptSetBalancePose( float weight, float duration )
{
	m_flTargetBalance = clamp( weight, 0.0f, 1.0f );
	m_flBalanceRate = fabsf( m_flTargetBalance - m_flBalance ) / MAX( duration, TICK_INTERVAL );
}

void CPuntWounded::ScriptPlayGesture( int gesture, bool restart )
{
	if ( gesture == 57 && ( restart || m_flBlindStart <= 0 || gpGlobals->curtime - m_flBlindStart >= 2.7667f ) )
		m_flBlindStart = gpGlobals->curtime;
}

void CPuntWounded::BeginWalk( inputdata_t &data )
{
	CBasePlayer *player = ToBasePlayer( GetOwner() );
	if ( !player || player->GetActiveWeapon() != this || m_flWalkStart > 0 ) return;
	m_flWalkStart = gpGlobals->curtime;
	m_iLastStep = -1;
	m_flPace = m_flTargetSpeed = 75.0f;
	m_flBalance = m_flTargetBalance = 0.0f;
	m_flSpeedRate = m_flBalanceRate = 0.0f;
	m_flBlindStart = 0.0f;
	player->SetMoveType( MOVETYPE_NONE );
	player->SetAbsVelocity( vec3_origin );
	g_EventQueue.AddEvent( "first_steps", "Trigger", variant_t(), 0.0f, player, this );
	WalkThink();
}

void CPuntWounded::WalkThink()
{
	CBasePlayer *player = ToBasePlayer( GetOwner() );
	if ( !player || m_flWalkStart <= 0 ) return;
	m_flBalance = Approach( m_flTargetBalance, m_flBalance, m_flBalanceRate * TICK_INTERVAL );
	m_flPace = Approach( m_flTargetSpeed, m_flPace, m_flSpeedRate * TICK_INTERVAL );
	float t = gpGlobals->curtime - m_flWalkStart;
	Vector eye;
	QAngle look;
	float motion;
	SampleWalk( t, m_flBalance, eye, look, motion );
	player->SetAbsOrigin( eye - player->GetViewOffset() );
	int step = (int)floorf( Stride( t ) );
	if ( step > m_iLastStep )
	{
		m_iLastStep = step;
		if ( motion > 0.28f )
		{
			const char *surface = t < 14.5f ? "stone" : t < 42.4f ? "metal" : t < 70.3f ? "snow" : "wood";
			g_EventQueue.AddEvent( CFmtStr( "walk_%s%d", surface, step % 4 ), "PlaySound", variant_t(), 0.0f, player, this );
		}
	}
	if ( t >= route[ARRAYSIZE( route )-1].time )
	{
		player->SnapEyeAngles( route[ARRAYSIZE( route )-1].look );
		player->SetMoveType( MOVETYPE_WALK );
		g_EventQueue.AddEvent( "collapse", "Trigger", variant_t(), 0.0f, player, this );
		return;
	}
	SetContextThink( &CPuntWounded::WalkThink, gpGlobals->curtime + TICK_INTERVAL, "WoundedWalk" );
}
#endif
PRECACHE_WEAPON_REGISTER( weapon_gunless_wounded );
