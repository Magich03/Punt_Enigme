$modelname "punt/outpost/checkpoint.mdl"
$body "checkpoint" "checkpoint.smd"
$body "station" "station.smd"
$body "ridge" "ridge.smd"
$body "depot" "depot.smd"
$body "utilities" "utilities.smd"
$body "shelter" "shelter.smd"
$cdmaterials "models/punt/outpost"
$surfaceprop "metal"
$bbox -1863 -2634 -918 1804 1326 927
$cbox -1863 -2634 -918 1804 1326 927
$sequence post_idle "post_idle.smd" fps 1 loop snap
$sequence post_fall "post_fall.smd" fps 30 snap
