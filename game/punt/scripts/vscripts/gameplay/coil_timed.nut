// ==================================================
// Copyright LunchHouse Software, 2022
// Purpose: A moveable coil that deactivates after a
//			certain time.
// ==================================================

socket_trigger <- null;

bCurrentlyPowered <- false;

nEnabledSkin <- 2;
nDisabledSkin <- 13;	// this skin will be different depending on the type of coil (mono or timed)

// -------- Output Connections --------
self.ConnectOutput( "OnFullyActivated", "CoilActivate" );
self.ConnectOutput( "OnFullyDischarged", "CoilDeactivate" );

function CacheSocketTrigger(name)   { socket_trigger = name; }

function ClearSocketTrigger()       { socket_trigger = null; }

function CoilActivate()
{
    Assert( (socket_trigger != null), "No corresponding socket trigger found! Make sure the coil is locked first!" );
    
    bCurrentlyPowered = true;
    EntFireByHandle( socket_trigger, "FireUser1", "", 0, null, null);
}

function CoilDeactivate()
{
    Assert( (socket_trigger != null), "No corresponding socket trigger found! Did the coil deactivate outside of a trigger?" );
    
    // If we are removed from the socket, and we are unpowered, don't do anything.
    if (bCurrentlyPowered == true)
    {
        EntFireByHandle( socket_trigger, "FireUser2", "", 0, null, null);
        bCurrentlyPowered = false;
    }
}

function SetEnabledSkin()
{
	EntFireByHandle( self, "Skin", "" + nEnabledSkin, 0, null, null); 
}

function SetDisabledSkin()
{
	EntFireByHandle( self, "Skin", "" + nDisabledSkin, 0, null, null);
}

