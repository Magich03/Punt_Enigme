// PURPOSE: Help manage fog and tonemap across different map sections.

DBG <- 1

// Check if our environment entities exist, then return true
function checkEntity()
{
    if (!(Entities.FindByName( null, "tonemap_global" ) == null) && !(Entities.FindByName( null, "fog_controller" ) == null))
    {
        if(DBG) printl( "\nFound environment entitys!" )
        return true
    }
    else
    {
        if(DBG) printl( "\nFailed to find environment entitys!\nNot changing!" )
        return false
    }

}

// Tram Station Intro
function setEnvStationArrive()
{
    if(checkEntity())
    {
        if(DBG) printl( "Changing evironment settings to Arrival Station...\n" )
        
        // Change our tonemaper values.
        DoEntFire( "tonemap_global", "SetAutoExposureMax", "2", 0.0, self, self)
        DoEntFire( "tonemap_global", "SetAutoExposureMin", "1.5", 0.0, self, self)
        DoEntFire( "tonemap_global", "SetBloomScale", "0.4", 0.0, self, self)
        
        // Set out values to lerp the fog to
        DoEntFire( "fog_controller", "SetColorLerpTo", "0 35 70", 0.0, self, self)
        DoEntFire( "fog_controller", "SetColorSecondaryLerpTo", "0 35 70", 0.0, self, self)
        DoEntFire( "fog_controller", "SetStartDistLerpTo", "250.0", 0.0, self, self)
        DoEntFire( "fog_controller", "SetEndDistLerpTo", "2500.0", 0.0, self, self)
        DoEntFire( "fog_controller", "SetMaxDensityLerpTo", "0.8", 0.0, self, self)
        
        // Lerp our fog controller
        DoEntFire( "fog_controller", "StartFogTransition", "", 0.01, self, self)
    }

}

// Tram Station Exit
function setEnvStationLeave()
{
    if(checkEntity())
    {
        if(DBG) printl( "Changing evironment settings to Arrival Station...\n" )
        
        // Change our tonemaper values.
        DoEntFire( "tonemap_global", "SetAutoExposureMax", "2", 0.0, self, self)
        DoEntFire( "tonemap_global", "SetAutoExposureMin", "1.5", 0.0, self, self)
        DoEntFire( "tonemap_global", "SetBloomScale", "0.4", 0.0, self, self)
        
        // Set out values to lerp the fog to
        DoEntFire( "fog_controller", "SetColorLerpTo", "0 21 43", 0.0, self, self)
        DoEntFire( "fog_controller", "SetColorSecondaryLerpTo", "0 35 70", 0.0, self, self)
        DoEntFire( "fog_controller", "SetStartDistLerpTo", "250.0", 0.0, self, self)
        DoEntFire( "fog_controller", "SetEndDistLerpTo", "2500.0", 0.0, self, self)
        DoEntFire( "fog_controller", "SetMaxDensityLerpTo", "0.8", 0.0, self, self)
        
        // Lerp our fog controller
        DoEntFire( "fog_controller", "StartFogTransition", "", 0.01, self, self)
    }

}

//------------------------------
//            SPRING
//------------------------------

function setEnv03()
{


}


























