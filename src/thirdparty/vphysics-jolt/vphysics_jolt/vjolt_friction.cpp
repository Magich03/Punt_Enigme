#include "cbase.h"

#include "vjolt_friction.h"
#include "vjolt_object.h"
#include "vjolt_environment.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-------------------------------------------------------------------------------------------------

JoltPhysicsFrictionSnapshot::JoltPhysicsFrictionSnapshot( JoltPhysicsObject *pObject )
	: m_pObject( pObject )
{
	std::vector< JoltPhysicsContactListener::ContactRecord > records;
	pObject->GetEnvironment()->GetContactListener()->GetContactsForObject( pObject, records );

	m_Contacts.reserve( records.size() );
	for ( const auto &record : records )
	{
		Contact contact;
		const bool bFirst = record.pObject1 == pObject;
		contact.pOther  = bFirst ? record.pObject2 : record.pObject1;
		contact.vNormal = bFirst ? record.vNormal : -record.vNormal;
		contact.vPoint  = record.vPoint;
		contact.nSurfaceProp      = bFirst ? record.nSurfaceProp1 : record.nSurfaceProp2;
		contact.nOtherSurfaceProp = bFirst ? record.nSurfaceProp2 : record.nSurfaceProp1;
		m_Contacts.push_back( contact );
	}
}

//-------------------------------------------------------------------------------------------------

bool JoltPhysicsFrictionSnapshot::IsValid()
{
	return m_nIndex < m_Contacts.size();
}

//-------------------------------------------------------------------------------------------------

IPhysicsObject *JoltPhysicsFrictionSnapshot::GetObject( int index )
{
	if ( index == 0 )
		return m_pObject;
	return IsValid() ? m_Contacts[ m_nIndex ].pOther : nullptr;
}

int JoltPhysicsFrictionSnapshot::GetMaterial( int index )
{
	if ( !IsValid() )
		return 0;
	return index == 0 ? m_Contacts[ m_nIndex ].nSurfaceProp : m_Contacts[ m_nIndex ].nOtherSurfaceProp;
}

//-------------------------------------------------------------------------------------------------

void JoltPhysicsFrictionSnapshot::GetContactPoint( Vector &out )
{
	out = IsValid() ? m_Contacts[ m_nIndex ].vPoint : vec3_origin;
}

//-------------------------------------------------------------------------------------------------

void JoltPhysicsFrictionSnapshot::GetSurfaceNormal( Vector &out )
{
	out = IsValid() ? m_Contacts[ m_nIndex ].vNormal : vec3_origin;
}

float JoltPhysicsFrictionSnapshot::GetNormalForce()
{
	if ( !IsValid() )
		return 0.0f;

	// Jolt does not expose the solved contact impulse here, so estimate the normal force from
	// weight, like a resting contact: an object lying on top of us presses with its weight,
	// and we press on whatever we lie on with ours.
	Vector vGravity;
	m_pObject->GetEnvironment()->GetGravity( &vGravity );
	const float flGravity = vGravity.Length();
	if ( flGravity <= 0.0f )
		return 0.0f;
	const Vector vUp = -vGravity / flGravity;

	const Contact &contact = m_Contacts[ m_nIndex ];
	const float flUp = DotProduct( contact.vNormal, vUp );

	float flForce = 0.0f;
	if ( flUp > 0.0f && contact.pOther->IsMoveable() )
		flForce += flUp * contact.pOther->GetMass() * flGravity;
	if ( flUp < 0.0f && m_pObject->IsMoveable() )
		flForce += -flUp * m_pObject->GetMass() * flGravity;
	return flForce;
}

float JoltPhysicsFrictionSnapshot::GetEnergyAbsorbed()
{
	return 0.0f;
}

//-------------------------------------------------------------------------------------------------

void JoltPhysicsFrictionSnapshot::RecomputeFriction()
{
	// Jolt recomputes friction from the bodies every step.
}

void JoltPhysicsFrictionSnapshot::ClearFrictionForce()
{
}

//-------------------------------------------------------------------------------------------------

void JoltPhysicsFrictionSnapshot::MarkContactForDelete()
{
	if ( IsValid() )
		m_Contacts[ m_nIndex ].bMarkedForDelete = true;
}

void JoltPhysicsFrictionSnapshot::DeleteAllMarkedContacts( bool wakeObjects )
{
	// Jolt rebuilds contacts every step, so there is nothing to delete; waking the objects lets
	// the solver separate them (the game also disables the collision pair when it needs to).
	if ( !wakeObjects )
		return;

	for ( const Contact &contact : m_Contacts )
	{
		if ( !contact.bMarkedForDelete )
			continue;
		m_pObject->Wake();
		contact.pOther->Wake();
	}
}

//-------------------------------------------------------------------------------------------------

void JoltPhysicsFrictionSnapshot::NextFrictionData()
{
	if ( IsValid() )
		m_nIndex++;
}

float JoltPhysicsFrictionSnapshot::GetFrictionCoefficient()
{
	if ( !IsValid() )
		return 0.0f;
	const float f0 = m_pObject->GetBody()->GetFriction();
	const float f1 = m_Contacts[ m_nIndex ].pOther->GetBody()->GetFriction();
	return sqrtf( f0 * f1 );
}
