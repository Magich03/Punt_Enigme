#include "cbase.h"
#include "materialsystem/imaterialsystem.h"
#include "tier0/memdbgon.h"

class C_LightPunctual : public C_BaseEntity
{
public:
	DECLARE_CLASS( C_LightPunctual, C_BaseEntity );
	DECLARE_CLIENTCLASS();
	C_LightPunctual() : m_pLight( NULL ) {}
	~C_LightPunctual() { ReleaseLight(); }
	void UpdateOnRemove() { ReleaseLight(); BaseClass::UpdateOnRemove(); }
	void OnDataChanged( DataUpdateType_t updateType )
	{
		BaseClass::OnDataChanged( updateType );
		UpdateLight();
		SetNextClientThink( CLIENT_THINK_ALWAYS );
	}
	void ClientThink() { UpdateLight(); }
	virtual void InitLight()
	{
		m_pLight->InitPoint( GetAbsOrigin(), m_vLightColor, m_flLightRadius, m_flLinearAttn, m_flQuadraticAttn );
	}
	void UpdateLight()
	{
		IPunctualLightsMgr *pManager = materials->GetPunctualLightsManager();
		if ( !pManager ) return;
		if ( !m_pLight )
		{
			if ( pManager->IsFull() ) return;
			m_pLight = pManager->CreateLight();
		}
		if ( !m_pLight ) return;
		InitLight();
		m_pLight->SetDiffuseEnabled( m_bDiffuseEnabled );
		m_pLight->SetSpecularEnabled( m_bSpecularEnabled );
	}
	void ReleaseLight()
	{
		if ( m_pLight && materials && materials->GetPunctualLightsManager() )
			materials->GetPunctualLightsManager()->DestroyLight( m_pLight );
		m_pLight = NULL;
	}
	Vector m_vLightColor;
	float m_flLightRadius, m_flLinearAttn, m_flQuadraticAttn;
	bool m_bDiffuseEnabled, m_bSpecularEnabled;
	IPunctualLight *m_pLight;
};

IMPLEMENT_CLIENTCLASS_DT( C_LightPunctual, DT_LightPunctual, CLightPunctual )
	RecvPropVector( RECVINFO( m_vLightColor ) ),
	RecvPropFloat( RECVINFO( m_flLightRadius ) ),
	RecvPropFloat( RECVINFO( m_flLinearAttn ) ),
	RecvPropFloat( RECVINFO( m_flQuadraticAttn ) ),
	RecvPropBool( RECVINFO( m_bDiffuseEnabled ) ),
	RecvPropBool( RECVINFO( m_bSpecularEnabled ) ),
END_RECV_TABLE()

class C_LightPunctualPoint : public C_LightPunctual
{
public:
	DECLARE_CLASS( C_LightPunctualPoint, C_LightPunctual );
	DECLARE_CLIENTCLASS();
};
IMPLEMENT_CLIENTCLASS_DT( C_LightPunctualPoint, DT_LightPunctualPoint, CLightPunctualPoint )
END_RECV_TABLE()

class C_LightPunctualSpot : public C_LightPunctual
{
public:
	DECLARE_CLASS( C_LightPunctualSpot, C_LightPunctual );
	DECLARE_CLIENTCLASS();
	void InitLight()
	{
		Vector direction;
		AngleVectors( GetAbsAngles(), &direction );
		m_pLight->InitSpot( GetAbsOrigin(), m_vLightColor, direction, m_flLightRadius,
			m_flLightOuterCone, m_flLightInnerCone, m_flLinearAttn, m_flQuadraticAttn );
	}
	float m_flLightInnerCone, m_flLightOuterCone;
};
IMPLEMENT_CLIENTCLASS_DT( C_LightPunctualSpot, DT_LightPunctualSpot, CLightPunctualSpot )
	RecvPropFloat( RECVINFO( m_flLightInnerCone ) ),
	RecvPropFloat( RECVINFO( m_flLightOuterCone ) ),
END_RECV_TABLE()
