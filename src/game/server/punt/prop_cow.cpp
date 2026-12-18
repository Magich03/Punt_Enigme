#include "cbase.h"
#include "punt_display_prop.h"
#include "tier0/memdbgon.h"

class CPropCow : public CPuntDisplayProp
{
public:
	DECLARE_CLASS( CPropCow, CPuntDisplayProp );
	const char *DisplayModel() const override { return "models/props_cow/moooooooo.mdl"; }
	const char *DisplaySound() const override { return "Punt.CowUse"; }
};

LINK_ENTITY_TO_CLASS( prop_cow, CPropCow );
