#include "cbase.h"
#include "punt_display_prop.h"
#include "tier0/memdbgon.h"

class CPropFump : public CPuntDisplayProp
{
public:
	DECLARE_CLASS( CPropFump, CPuntDisplayProp );
	const char *DisplayModel() const override { return "models/props_office/gel_fump_trophy.mdl"; }
	const char *DisplaySound() const override { return "Punt.FumpUse"; }
};

LINK_ENTITY_TO_CLASS( prop_fump, CPropFump );
