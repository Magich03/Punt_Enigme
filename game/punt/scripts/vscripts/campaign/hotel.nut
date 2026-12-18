stage <- 0
lastPrompt <- -10.0
issued <- false
farewellStarted <- false
farewellFinished <- false

route <- [
    Vector(1362,1368,64), Vector(1356,1398,64), Vector(1336,1408,64),
    Vector(1170,1408,64), Vector(1080,1472,64), Vector(0,1472,64),
    Vector(-128,1472,32), Vector(-288,1472,32), Vector(-288,1590,32),
    Vector(-288,1686,64), Vector(-288,1790,64), Vector(-340,1824,64),
    Vector(-446,1824,64)
]
waypoint <- -1
waiting <- false

function WalkToNext()
{
    ++waypoint
    if (waypoint == route.len())
    {
        EntFire("molly", "WaitForPlayer", "1")
        return
    }
    local v = route[waypoint]
    EntFire("molly", "WalkTo", format("%d %d %d", v.x.tointeger(), v.y.tointeger(), v.z.tointeger()))
}

function Escort(playerPos)
{
    local molly = Entities.FindByName(null, "molly")
    if (!molly || waypoint < 0 || waypoint == route.len()) return
    local here = molly.GetOrigin()
    local behind = playerPos.x > here.x + 75 || (here.x < -160 && playerPos.y < here.y - 100)
    local pause = behind && (playerPos - here).Length() > (waiting ? 210 : 330)
    if (waiting != pause)
    {
        waiting = pause
        EntFire("molly", "WaitForPlayer", waiting ? "1" : "0")
    }
    if (!waiting && (here - route[waypoint]).Length() < 2.5)
        WalkToNext()
}

function GiveGun()
{
    if (stage != 2 || issued) return
    local p = Entities.FindByClassname(null, "player")
    if (!p) return
    issued = true
    EntFire("issue_gun", "Kill")
    EntFire("hotel_command", "Command", "puntgun_enabled 0")
    DoEntFire("issue_equipment", "Use", "", 0.05, p, self)
    EntFire("hotel_command", "Command", "puntgun_disable", 0.1)
}

function CheckIn()
{
    if (stage != 2) return
    GiveGun()
    stage = 3
    EntFire("briefing", "Trigger", "", 0.35)
}

function CallTram()
{
    if (stage != 3) return
    stage = 4
    WalkToNext()
    EntFire("arrive", "Trigger")
    EntFire("platform_gate", "Open")
    EntFire("hotel_gate", "Display")
}

function Board()
{
    if (stage == 4) { stage = 5; EntFire("boarding_gate","Disable") }
}

function FarewellDone()
{
    farewellFinished = true
}

function Think()
{
    local p = Entities.FindByClassname(null, "player")
    if (!p) return 0.1
    local v = p.GetOrigin()
    if (stage == 0 && v.x > 1190 && v.y > 320)
    {
        stage = 1
        EntFire("hotel_entry", "Open")
    }
    if (stage == 1 && (v - Vector(1344,1344,64)).Length() < 280)
    {
        stage = 2
        EntFire("typing","Cancel")
        EntFire("welcome", "Start", "", 0.16)
        EntFire("hotel_music", "FadeOut", "4")
    }
    if (stage < 2 && v.x < 1010 && v.y > 1340 && v.y < 1610 && Time() > lastPrompt + 8.0)
    {
        EntFire("hotel_wait", "Display")
        lastPrompt = Time()
    }
    if (stage == 4 || stage == 5)
        Escort(v)
    if (stage == 5 && !farewellStarted && waypoint == route.len() && v.x < -120 && v.y > 1530 && v.y < 2190)
    {
        farewellStarted = true
        EntFire("farewell", "Trigger")
    }
    if (stage == 5 && farewellFinished && v.x < -661 && v.x > -783 && v.y > 1690 && v.y < 2138 && v.z > 40 && v.z < 164)
    {
        stage = 6
        EntFire("depart", "Trigger")
    }
    if (stage >= 3 && stage < 6 && v.z < 34 && v.x < -586)
    {
        p.SetVelocity(Vector(0,0,0))
        p.SetOrigin(Vector(-355,1922,70))
    }
    return 0.05
}
