#pragma once

#include <vector>

class JoltPhysicsObject;

// Iterates the contacts an object currently has (recorded by JoltPhysicsContactListener).
// Used by the game for paint on props/turrets, crush damage, NPC/prop contacts, trains, ...
class JoltPhysicsFrictionSnapshot final : public IPhysicsFrictionSnapshot
{
public:
	explicit JoltPhysicsFrictionSnapshot( JoltPhysicsObject *pObject );

	bool IsValid() override;

	IPhysicsObject *GetObject( int index ) override;
	int GetMaterial( int index ) override;

	void GetContactPoint( Vector &out ) override;

	void GetSurfaceNormal( Vector &out ) override;
	float GetNormalForce() override;
	float GetEnergyAbsorbed() override;

	void RecomputeFriction() override;
	void ClearFrictionForce() override;

	void MarkContactForDelete() override;
	void DeleteAllMarkedContacts( bool wakeObjects ) override;

	void NextFrictionData() override;
	float GetFrictionCoefficient() override;

private:
	struct Contact
	{
		JoltPhysicsObject *pOther = nullptr;
		Vector vNormal = vec3_origin;	// points away from the source object (toward pOther)
		Vector vPoint = vec3_origin;
		int nSurfaceProp = 0;		// this object's touched part
		int nOtherSurfaceProp = 0;	// the other object's touched part (e.g. the map face)
		bool bMarkedForDelete = false;
	};

	JoltPhysicsObject *m_pObject = nullptr;
	std::vector< Contact > m_Contacts;
	size_t m_nIndex = 0;
};
