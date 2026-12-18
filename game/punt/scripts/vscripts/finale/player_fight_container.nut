// ==================================================
// Copyright LunchHouse Software, 2022
// Purpose: The boss fight player container.
// ==================================================

DoIncludeScript("finale/CNXPlayer", this);

self.PrecacheSoundScript("Player.FightDamage");

printl("Adding!");

::c_Player <- CNXPlayer(3, this);