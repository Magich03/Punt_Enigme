local player = null;

while(player = Entities.FindByClassname(player, "player"))
{
	if(player)
	{
		// get the player's current weapon:
		printl("Getting weapon...");
		local weapon = player.GetActiveWeapon();
		printl("Holstering weapon...");
		weapon.Holster(); // play holster animation
		printl("Remove all items...");
		player.RemoveAllItems(true); // strip player weapons
	}
}