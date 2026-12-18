DoIncludeScript("finale/CNXCore", this);

coreInstance <- CNXCore();

printl("Phase: " + coreInstance.m_eCurrentPhase);
printl("# of sectors: " + coreInstance.m_iZoneSectors);

function OnPostSpawn()
{
	coreInstance.PopulateHazardZoneArray();
}