// ==================================================
// Copyright LunchHouse Software, 2022
// Purpose: The boss fight player class.
// ==================================================

// developer only

class CNXPlayer
{
	constructor(health, scope)
	{
		m_nHealth = health;
		m_refPlayerScope = scope;
	}
	
	dev_godmode = false;
	
	// Member Variables
	m_nHealth = null;
	
	m_nShockFloorHealth = 3;
	
	// Player scope
	m_refPlayerScope = null;
	
}

function CNXPlayer::SetHealthAmount(hp)
{
    m_nHealth = hp;
	m_nShockFloorHealth = hp;
}

function CNXPlayer::SubtractHealth()
{
    // round health back to zero if we go bellow 0
	if(!dev_godmode)
	{
		printl("Damaging player...");
		m_refPlayerScope.self.EmitSound("Player.FightDamage");
		m_nHealth = ( (m_nHealth - 1) < 0 ) ? 0 : (m_nHealth - 1);
	}
}

function CNXPlayer::SubtractShockHealth()
{
    // round health back to zero if we go bellow 0
	if(!dev_godmode)
	{
		printl("Damaging player...");
		m_refPlayerScope.self.EmitSound("Player.FightDamage");
		m_nShockFloorHealth = ( (m_nShockFloorHealth - 1) < 0 ) ? 0 : (m_nShockFloorHealth - 1);
	}
}

