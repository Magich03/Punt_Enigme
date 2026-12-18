musicStage <- -1

function ProgressCycle()
{
    if (musicStage >= 6) return
    if (musicStage >= 0 && EntityGroup[musicStage])
        EntFireByHandle(EntityGroup[musicStage], "StopSound", "", 0, null, null)
    ++musicStage
    if (musicStage < 6 && EntityGroup[musicStage])
        EntFireByHandle(EntityGroup[musicStage], "PlaySound", "", 0, null, null)
}
