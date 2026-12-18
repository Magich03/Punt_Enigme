// ==================================================
// Copyright LunchHouse Software, 2022
// Purpose: Socket used for moveable punt coils.
// ==================================================

// -------- Output Connections --------
self.ConnectOutput( "OnStartTouch", "ConnectCoil" );
self.ConnectOutput( "OnEndTouch", "DisconnectCoil" );

// If a coil touches us, tell it to save our handle
function ConnectCoil()
{
    local coil = activator;
	coil.ValidateScriptScope();
    //Assert( coil.ValidateScriptScope(), "Unable to validate script scope! Does the coil have an approptiate script attachted to it?" );
    
    local scope_coil = coil.GetScriptScope();
    scope_coil.CacheSocketTrigger(caller);  // our scope should be the caller here
}

function DisconnectCoil()
{
    local coil = activator;
    coil.ValidateScriptScope();
    //Assert( coil.ValidateScriptScope(), "Unable to validate script scope! Does the coil have an approptiate script attachted to it?" );
	
    local scope_coil = coil.GetScriptScope();
    scope_coil.CoilDeactivate();
	scope_coil.SetDisabledSkin();	// will set the skin to the corresponding greyed-out version
    scope_coil.ClearSocketTrigger();
}