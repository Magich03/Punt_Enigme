// ==============================================================
// Copyright LunchHouse Software, 2022
// Purpose: An electric floor that damages the player.
// ==============================================================

self.ConnectOutput("OnTrigger", "Shock")

function Shock()
{
    if (!activator) return
    if (activator.GetClassname() != "player")
    {
        local scope = activator.GetScriptScope()
        if (scope && "DestroySelfPit" in scope) scope.DestroySelfPit()
        return
    }
    local contact = Entities.FindByName(null, "nx_floor_hit")
    if (contact)
    {
        contact.SetOrigin(activator.GetOrigin() + Vector(0, 0, 6))
        EntFireByHandle(contact, "SparkOnce", "", 0, activator, self)
    }
    EntFire("attack_hurt_trigger", "Enable")
    EntFire("attack_hurt_trigger", "Disable", "", 0.25)
    EntFire("attack_shake", "StartShake")
    c_Player.SubtractShockHealth()
    if (c_Player.m_nShockFloorHealth <= 0)
        EntFire("player", "SetHealth", "0")
}
