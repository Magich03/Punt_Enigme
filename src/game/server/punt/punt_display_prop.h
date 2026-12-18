#pragma once

#include "baseanimating.h"

class CPuntDisplayProp : public CBaseAnimating
{
public:
	DECLARE_CLASS( CPuntDisplayProp, CBaseAnimating );
	DECLARE_DATADESC();
	void Precache() override;
	void Spawn() override;
	void UpdateOnRemove() override;
	int ObjectCaps() override { return BaseClass::ObjectCaps() | FCAP_IMPULSE_USE; }

protected:
	virtual const char *DisplayModel() const = 0;
	virtual const char *DisplaySound() const = 0;

private:
	void ActivateProp( CBaseEntity *, CBaseEntity *, USE_TYPE, float );
	void Explode( inputdata_t & );
	float m_flNextUse;
};
