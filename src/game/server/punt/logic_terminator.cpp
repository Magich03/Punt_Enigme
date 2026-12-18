#include "cbase.h"
#include "tier0/memdbgon.h"

class CLogicTerminator : public CLogicalEntity
{
public:
	DECLARE_CLASS( CLogicTerminator, CLogicalEntity );
	DECLARE_DATADESC();
	void Terminate( inputdata_t &data )
	{
		if ( m_szEntityName == NULL_STRING ) return;
		CBaseEntity *target = gEntList.FindEntityByName( NULL, m_szEntityName, this, data.pActivator, data.pCaller );
		if ( target && !target->IsPlayer() && target->entindex() != 0 )
			UTIL_Remove( target );
	}
private:
	string_t m_szEntityName;
};
LINK_ENTITY_TO_CLASS( logic_terminator, CLogicTerminator );
BEGIN_DATADESC( CLogicTerminator )
	DEFINE_KEYFIELD( m_szEntityName, FIELD_STRING, "TargetEntityName" ),
	DEFINE_INPUTFUNC( FIELD_VOID, "TerminateTargetEntity", Terminate ),
END_DATADESC()
