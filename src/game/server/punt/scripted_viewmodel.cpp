#include "cbase.h"
#include "player.h"
#include "baseviewmodel.h"
#include "basecombatweapon.h"
#include "tier0/memdbgon.h"

class CScriptedViewmodel : public CLogicalEntity
{
public:
	DECLARE_CLASS( CScriptedViewmodel, CLogicalEntity );
	DECLARE_DATADESC();
	DECLARE_ENT_SCRIPTDESC();

	void ScriptPlayActivitySlot( int slot )
	{
		if ( slot >= 1 && slot <= ARRAYSIZE( m_nActivities ) )
			PlayActivity( slot - 1 );
	}

	void ScriptSetActivitySlot( int slot, int activity )
	{
		if ( slot >= 1 && slot <= ARRAYSIZE( m_nActivities ) )
			m_nActivities[slot - 1] = activity;
	}

	CScriptedViewmodel() : m_iszSequence( NULL_STRING ), m_bUseActivity( false ), m_nActivity( -1 ), m_bLockWeapon( false ) { for ( int i = 0; i < 3; ++i ) m_nActivities[i] = 220; }
	void InputPlayActivity1( inputdata_t &data ) { PlayActivity( 0 ); }
	void InputPlayActivity2( inputdata_t &data ) { PlayActivity( 1 ); }
	void InputPlayActivity3( inputdata_t &data ) { PlayActivity( 2 ); }
	void InputSetActivity1( inputdata_t &data ) { m_nActivities[0] = data.value.Int(); }
	void InputSetActivity2( inputdata_t &data ) { m_nActivities[1] = data.value.Int(); }
	void InputSetActivity3( inputdata_t &data ) { m_nActivities[2] = data.value.Int(); }
	void InputSetAnimation( inputdata_t &data )
	{
		m_iszSequence = data.value.StringID();
		m_bUseActivity = false;
	}
	void InputPlayAnimation( inputdata_t & )
	{
		CBasePlayer *player = UTIL_GetLocalPlayer();
		CBaseViewModel *view = player ? player->GetViewModel() : NULL;
		if ( !view || !view->GetModel() )
			return;

		int sequence = -1;
		if ( m_bUseActivity && ( m_nActivity == 210 || m_nActivity == 212 ) )
			sequence = view->SelectWeightedSequence( m_nActivity == 210 ? ACT_VM_DRAW : ACT_VM_IDLE );
		if ( m_bUseActivity && m_nActivity >= 220 && m_nActivity <= 230 )
			sequence = view->SelectWeightedSequence( (Activity)(ACT_VM_G_USE + m_nActivity - 220) );
		if ( sequence < 0 && m_iszSequence != NULL_STRING )
			sequence = view->LookupSequence( STRING( m_iszSequence ) );
		if ( sequence < 0 )
		{
			DevWarning( "scripted_viewmodel: sequence not available on the current model\n" );
			return;
		}

		view->SendViewModelMatchingSequence( sequence );
		const float endTime = gpGlobals->curtime + view->SequenceDuration( sequence );
		CBaseCombatWeapon *active = player->GetActiveWeapon();
		if ( active )
			active->SetWeaponIdleTime( MAX( active->GetWeaponIdleTime(), endTime ) );
		if ( m_bLockWeapon && player->GetNextAttack() < endTime )
			player->SetNextAttack( endTime );
	}
private:
	string_t m_iszSequence;
	bool m_bUseActivity;
	int m_nActivity;
	bool m_bLockWeapon;

	void PlayActivity( int nSlot )
	{
		int nActivity = m_nActivities[nSlot];
		if ( nActivity == -1 ) return;
		if ( nActivity < 220 || nActivity > 230 )
		{
			Warning( "scripted_viewmodel: unsupported activity %d in slot %d\n", nActivity, nSlot + 1 );
			return;
		}
		CBasePlayer *pPlayer = UTIL_GetLocalPlayer();
		CBaseViewModel *pViewModel = pPlayer ? pPlayer->GetViewModel() : NULL;
		if ( pViewModel ) pViewModel->PlayScriptedActivity( nSlot, ACT_VM_G_USE + nActivity - 220 );
	}
	int m_nActivities[3];
};
BEGIN_ENT_SCRIPTDESC( CScriptedViewmodel, CBaseEntity, "First person animation slots" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptPlayActivitySlot, "PlayActivity", "Play overlay slot 1 through 3." )
	DEFINE_SCRIPTFUNC_NAMED( ScriptSetActivitySlot, "SetActivity", "Set an overlay slot (1-3) and its activity." )
END_SCRIPTDESC();

LINK_ENTITY_TO_CLASS( scripted_viewmodel, CScriptedViewmodel );
BEGIN_DATADESC( CScriptedViewmodel )
	DEFINE_KEYFIELD( m_iszSequence, FIELD_STRING, "sequence" ),
	DEFINE_KEYFIELD( m_bUseActivity, FIELD_BOOLEAN, "useact" ),
	DEFINE_KEYFIELD( m_nActivity, FIELD_INTEGER, "actid" ),
	DEFINE_KEYFIELD( m_bLockWeapon, FIELD_BOOLEAN, "lockweapon" ),
	DEFINE_INPUTFUNC( FIELD_STRING, "SetAnimation", InputSetAnimation ),
	DEFINE_INPUTFUNC( FIELD_VOID, "PlayAnimation", InputPlayAnimation ),
	DEFINE_KEYFIELD( m_nActivities[0], FIELD_INTEGER, "activity1" ),
	DEFINE_KEYFIELD( m_nActivities[1], FIELD_INTEGER, "activity2" ),
	DEFINE_KEYFIELD( m_nActivities[2], FIELD_INTEGER, "activity3" ),
	DEFINE_INPUTFUNC( FIELD_VOID, "PlayActivity1", InputPlayActivity1 ),
	DEFINE_INPUTFUNC( FIELD_VOID, "PlayActivity2", InputPlayActivity2 ),
	DEFINE_INPUTFUNC( FIELD_VOID, "PlayActivity3", InputPlayActivity3 ),
	DEFINE_INPUTFUNC( FIELD_INTEGER, "SetActivity1", InputSetActivity1 ),
	DEFINE_INPUTFUNC( FIELD_INTEGER, "SetActivity2", InputSetActivity2 ),
	DEFINE_INPUTFUNC( FIELD_INTEGER, "SetActivity3", InputSetActivity3 ),
END_DATADESC()
