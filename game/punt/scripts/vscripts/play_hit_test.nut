
function TraceToPlayer()
{
	local player = Entities.FindByClassname(null, "player");
	local vPlayerOrigin = player.GetOrigin();
	
	local vPointOrigin = EntityGroup[0].GetOrigin();
	
	local traced = TraceLine(vPointOrigin, vPlayerOrigin, null);
	
	DebugDrawLine(vPointOrigin, vPlayerOrigin, 255, 0, 0, true, 3);
	
	printl(traced);
}

function Think()
{

	local player = Entities.FindByClassname(null, "player");
	local vPlayerOrigin = player.GetCenter();
	
	local vPointOrigin = EntityGroup[0	].GetOrigin();
	
	DebugDrawLine(vPointOrigin, vPlayerOrigin, 255, 0, 0, true, -1);
	
	return 0.1;
}