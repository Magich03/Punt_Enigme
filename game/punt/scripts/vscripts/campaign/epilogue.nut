started <- -1.0
walking <- false
fallen <- false

escort <- null
escortStart <- -1.0
segment <- 0
step <- 0
escortYaw <- 0.0
escortYawTarget <- 0.0
escortEndYaw <- 0.0
lastEscortThink <- -1.0
walkStart <- -1.0
lastAim <- -1.0
leadBody <- null
leadYaw <- 270.0
leadAdv <- 0.0
coverYaw <- 126.0
coverInit <- false
const LEAD_REACH = 33.0      // pelvis -> rifle butt at the moment of the blow (soldier.mdl "intercept" 9.78s)

function Smooth01(x) { if (x <= 0.0) return 0.0; if (x >= 1.0) return 1.0; return x * x * (3.0 - 2.0 * x) }
// root motion baked into the "intercept" sequence (must match soldier_build.int_dist)
function LeadAdvance(tau)
{
    // mirrors int_dist() in the soldier generator: three paces in, then the lunge into the blow
    local a = (tau - 6.03) / 0.54
    if (a < 0.0) a = 0.0
    if (a > 3.0) a = 3.0
    return 11.0 * a + 18.0 * Smooth01((tau - 9.46) / 0.30)
}
function TurnTowards(cur, target, dt, rate)
{
    local diff = target - cur
    while (diff > 180.0) diff -= 360.0
    while (diff < -180.0) diff += 360.0
    local st = diff * (1.0 - exp(-dt * 6.0))
    local mx = rate * dt
    if (st > mx) st = mx
    if (st < -mx) st = -mx
    return cur + st
}
function SmoothPathAt(t)
{
    // box-filtered path: rounds the corners so the walk turns through them instead of snapping
    local s = PathAt(t - 0.3) + PathAt(t - 0.15) + PathAt(t) + PathAt(t + 0.15) + PathAt(t + 0.3)
    return s * 0.2
}

function PathAt(t)
{
    if (t <= escortPath[0][0]) return escortPath[0][1]
    for (local k = 1; k < escortPath.len(); k++)
    {
        if (t <= escortPath[k][0])
        {
            local a = escortPath[k - 1]; local b = escortPath[k]
            return a[1] + (b[1] - a[1]) * ((t - a[0]) / (b[0] - a[0]))
        }
    }
    return escortPath[escortPath.len() - 1][1]
}

const ESCORT_GO = 18.55

escortPath <- [
    // waits down the walkway holding the player at gunpoint, then leads (soldier.mdl "escort" is built from this same path)
    [10.00, Vector(2756, -3990, 448)],
    [18.55, Vector(2756, -3990, 448)],
    [19.65, Vector(2754, -4064, 512)],
    [23.90, Vector(2750, -4423, 512)],
    [24.65, Vector(2749, -4486, 512)],
    [25.28, Vector(2751, -4530, 502)],
    [25.93, Vector(2786, -4544, 492)],
    [28.50, Vector(2895, -4544, 449)],
    [35.00, Vector(3166, -4544, 344)],
    [38.55, Vector(3316, -4544, 285)],
    [39.20, Vector(3342, -4535, 274)],
    [39.97, Vector(3342, -4490, 256)],
    [40.33, Vector(3341, -4466, 256)],
    [43.39, Vector(3326, -4303, 256)],
    [43.61, Vector(3325, -4289, 256)],
    [44.28, Vector(3324, -4230, 101)],
    [44.87, Vector(3323, -4204, 100)],
    [45.85, Vector(3294, -4136, 94)],
    [47.15, Vector(3284, -4044, 78)],
    [48.75, Vector(3297, -3931, 61)],
    [50.45, Vector(3320, -3808, 41)],
    [51.69, Vector(3393, -3718, 31)],
    [52.74, Vector(3426, -3630, 31)],
    [54.07, Vector(3454, -3505, 49)],
    [55.74, Vector(3465, -3349, 56)],
    [56.96, Vector(3480, -3240, 59)],
    [57.65, Vector(3530, -3188, 59)],
    [58.75, Vector(3622, -3159, 61)],
    [59.36, Vector(3672, -3140, 81)],
    [59.78, Vector(3680, -3122, 74)],
    [60.00, Vector(3680, -3122, 74)]
]

escortSteps <- [
    18.40, 18.68, 18.98, 19.30, 19.65, 20.00, 20.35, 20.69, 21.04, 21.39,
    21.74, 22.08, 22.43, 22.78, 23.12, 23.47, 23.82, 24.16, 24.51, 24.86,
    25.21, 25.55, 25.90, 26.38, 26.87, 27.36, 27.86, 28.35, 28.84, 29.33,
    29.82, 30.32, 30.81, 31.30, 31.79, 32.28, 32.77, 33.27, 33.76, 34.25,
    34.74, 35.23, 35.73, 36.22, 36.71, 37.20, 37.69, 38.19, 38.68, 39.17,
    39.56, 39.97, 40.32, 40.76, 41.21, 41.66, 42.11, 42.56, 43.01, 43.46,
    44.28, 44.43, 44.89, 45.25, 45.61, 45.96, 46.32, 46.68, 47.04, 47.40,
    47.75, 48.11, 48.47, 48.83, 49.18, 49.54, 49.90, 50.26, 50.62, 50.97,
    51.33, 51.69, 52.00, 52.31, 52.61, 52.92, 53.23, 53.54, 53.84, 54.15,
    54.46, 54.76, 55.07, 55.38, 55.69, 55.99, 56.30, 56.61, 56.92, 57.22,
    57.53, 57.84, 58.14, 58.45, 58.76, 59.07, 59.37, 59.68
]

function BeginEscort()
{
    escort = Entities.FindByName(null, "patrol_cover")
    if (!escort) return
    escortStart = Time()
    escort.SetAbsOrigin(escortPath[0][1])
    escortEndYaw = escort.GetAngles().y
    escortYaw = escortEndYaw
    escortYawTarget = escortEndYaw
    EntFire("patrol_cover", "SetAnimation", "escort", 0)
}

function EscortThink()
{
    if (!escort || !escort.IsValid()) return 0.5
    local t = Time() - escortStart + escortPath[0][0]
    while (segment + 1 < escortPath.len() && t >= escortPath[segment + 1][0])
        segment++
    local p = escortPath[segment]
    if (segment + 1 == escortPath.len())
    {
        escort.SetAbsOrigin(p[1])
        coverYaw = escortYaw; coverInit = true
        escort = null
        return 0.5
    }
    local q = escortPath[segment + 1]
    escort.SetAbsOrigin(SmoothPathAt(t))
    // face along the direction he is actually moving (no crab-walking), turning at a human rate
    local now = Time()
    local dt = lastEscortThink < 0.0 ? 0.01 : now - lastEscortThink
    lastEscortThink = now
    local here = SmoothPathAt(t - 0.1)
    local ahead = SmoothPathAt(t + 0.2)
    local dx = ahead.x - here.x
    local dy = ahead.y - here.y
    if (t < ESCORT_GO - 0.25)
    {
        local pl = Entities.FindByClassname(null, "player")
        if (pl) { local e = pl.EyePosition(); escortYawTarget = atan2(e.y - here.y, e.x - here.x) * 57.29578 }
    }
    else if (dx * dx + dy * dy > 1.0)
        escortYawTarget = atan2(dy, dx) * 57.29578
    escortYaw = TurnTowards(escortYaw, escortYawTarget, dt, 260.0)
    escort.SetAngles(0, escortYaw, 0)
    if (step < escortSteps.len() && t >= escortSteps[step])
    {
        escort.EmitSound(t < 44.2 ? "PUNT.Escort.Deck" : "PUNT.Escort.Snow")
        step++
    }
    return 0.01
}

function AimThink(rt)
{
    local now = Time()
    local dt = lastAim < 0.0 ? 0.01 : now - lastAim
    lastAim = now
    if (dt > 0.1) dt = 0.1
    local p = Entities.FindByClassname(null, "player")
    if (!p) return
    local eye = p.EyePosition()
    local tau = rt - 60.0
    local lead = Entities.FindByName(null, "patrol_lead")
    if (lead && tau < 9.9)
    {
        if (leadBody == null) { leadBody = lead.GetOrigin(); leadYaw = lead.GetAngles().y }
        local adv = LeadAdvance(tau)
        local dx = eye.x - leadBody.x
        local dy = eye.y - leadBody.y
        local dist = sqrt(dx * dx + dy * dy)
        if (dist > 1.0)
        {
            // walk the body straight at the player and arrive exactly at striking distance
            local left = LeadAdvance(20.0) - leadAdv
            local k = left > 0.5 ? (dist - LEAD_REACH) / left : 0.0
            // only a small correction, so the boots never skate
            if (k < 0.85) k = 0.85
            if (k > 1.2) k = 1.2
            local mv = (adv - leadAdv) * k
            leadBody = Vector(leadBody.x + dx / dist * mv, leadBody.y + dy / dist * mv, leadBody.z)
            leadYaw = TurnTowards(leadYaw, atan2(dy, dx) * 57.29578, dt, tau < 5.0 ? 120.0 : 200.0)
        }
        leadAdv = adv
        local r = leadYaw / 57.29578
        lead.SetAbsOrigin(Vector(leadBody.x - cos(r) * adv, leadBody.y - sin(r) * adv, leadBody.z))
        lead.SetAngles(0, leadYaw, 0)
    }
    local cover = Entities.FindByName(null, "patrol_cover")
    if (cover && escort == null)
    {
        if (!coverInit) { coverYaw = cover.GetAngles().y; coverInit = true }
        local o = cover.GetOrigin()
        coverYaw = TurnTowards(coverYaw, atan2(eye.y - o.y, eye.x - o.x) * 57.29578, dt, 140.0)
        cover.SetAngles(0, coverYaw, 0)
    }
}

function Precache()
{
    self.PrecacheSoundScript("PUNT.Outpost.Order")
    self.PrecacheSoundScript("PUNT.Escort.Deck")
    self.PrecacheSoundScript("PUNT.Escort.Snow")
}

function GuardOrder()
{
    local guard = Entities.FindByName(null, "patrol_lead")
    if (guard) guard.EmitSound("PUNT.Outpost.Order")
}

function Begin()
{
    if (started >= 0.0) return
    local p = Entities.FindByClassname(null, "player")
    if (!p) { EntFire("epilogue", "CallScriptFunction", "Begin", 0.1); return }
    started = Time()
    DoEntFire("leave_gear", "Strip", "", 0, p, self)
    DoEntFire("stay", "ModifySpeed", "0", 0, p, self)
    DoEntFire("wounded_arms", "Use", "", 0.02, p, self)
}

function Walking()
{
    if (walking) return
    walking = true
    walkStart = Time()
    EntFire("epilogue", "CallScriptFunction", "BeginEscort", escortPath[0][0])
    EntFire("post_alarm", "Volume", "2", 62.29)
    EntFire("mus_vista_traverse", "Volume", "4", 62.28)
    EntFire("mus_vista_traverse", "Volume", "2.5", 62.42)
    EntFire("epilogue", "CallScriptFunction", "GuardOrder", 62.91)
    EntFire("mus_vista_traverse", "Volume", "4", 64.80)
    EntFire("mus_vista_traverse", "Volume", "6", 65.22)
    local p = Entities.FindByClassname(null, "player")
    if (p) DoEntFire("!activator", "RunScriptFile", "wasteland/fp_cinematic/fp_cm_GlobalWeaponAccess", 0.0, p, self)
}

function Think()
{
    if (started < 0.0) return 0.1
    if (fallen) return 1.0
    if (walking)
    {
        local r = escortStart < 0.0 ? 0.04 : EscortThink()
        local rt = Time() - walkStart
        if (rt > 59.9 && rt < 70.3) { AimThink(rt); return 0.01 }
        return r
    }
    local p = Entities.FindByClassname(null, "player")
    if (p && Time() > started + 0.12)
        DoEntFire("weapon_gunless_wounded", "BeginWalk", "", 0, p, self)
    return 0.12
}

function Fall()
{
    if (fallen) return
    local p = Entities.FindByClassname(null, "player")
    if (!p) return
    fallen = true
    DoEntFire("@vehicle_body_home", "EnterVehicle", "", 0.02, p, self)
    EntFire("closing_titles", "Trigger", "", 0.04)
}

