function PlayCredits()
{
    local cards = [
        ["A GAME BY", "LunchHouse Software"],
        ["PROJECT LEAD", "Tristan \"Box&Rocks\" Halcomb"],
        ["DEVELOPMENT, DESIGN & PRODUCTION", "Caylee Morris"],
        ["FINALE & CINEMATIC SCRIPTING", "Greg"],
        ["DYNAMIC AMBIENCE & TRAIN AUDIO", "Matthew Harmon"],
        ["EARLY MUSIC", "Zafire Flame Dragoon\nThe Hamster Alliance"],
        ["EARLIER PUNT PROJECTS", "Corrupted Studios\nReepblue   /   Ethosaur"]
    ]

    EntFire("end_title", "Display")
    local delay = 5.5
    foreach (card in cards)
    {
        EntFire("credits_label", "SetText", card[0], delay)
        EntFire("credits_names", "SetText", card[1], delay)
        EntFire("credits_label", "Display", "", delay + 0.05)
        EntFire("credits_names", "Display", "", delay + 0.30)
        delay += 5.5
    }
    local music = "credits_music"
    EntFire(music, "FadeOut", "8", delay - 3.0)
    EntFire("end_line", "Display", "", delay)
    EntFire("punt_credits", "CallScriptFunction", "LeaveCredits", delay + 5.8)
}

function LeaveCredits()
{
    SendToConsole("disconnect")
}
