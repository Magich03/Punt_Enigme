// ==================================================
// Copyright LunchHouse Software, 2022
// Purpose: Controls the shields in phase 3.
// ==================================================

// EntityGroup[0]: shield brushes
// EntityGroup[1]: shield_rotatorX
// EntityGroup[2]: shield_rotatorY

bFirstEnabled <- true;

function ShowShields()
{
    // Show the shields
    EntFireByHandle( EntityGroup[0], "Enable", "", 0, null, null );
}

function HideShields()
{
    // Hide the shields
    EntFireByHandle( EntityGroup[0], "Disable", "", 0, null, null );
}

function SetShieldSpeed(speed)
{
    if( bFirstEnabled )
    {
        EntFireByHandle( EntityGroup[1], "Start", "", 0, null, null );
        EntFireByHandle( EntityGroup[2], "Start", "", 0, null, null );
        
        bFirstEnabled = false;
    }
    
    EntFireByHandle( EntityGroup[1], "SetSpeed", ("" + speed), 0, null, null );
    EntFireByHandle( EntityGroup[2], "SetSpeed", ("" + speed), 0, null, null );
}