$modelname "characters/soldier/soldier.mdl"
$body "head" "soldier_head.smd"
$body "coat" "soldier_coat.smd"
$body "gloves" "soldier_gloves.smd"
$body "rifle" "soldier_rifle.smd"
$cdmaterials "models/characters/soldier/"
$surfaceprop "flesh"
$bbox -16 -16 0 16 16 72
$cbox -16 -16 0 16 16 72
$illumposition 0 0 36
$sequence sentry_idle "sentry_idle.smd" fps 30 loop
$sequence intercept "intercept.smd" fps 30
$sequence cover "cover.smd" fps 30
$sequence cover_idle "cover_idle.smd" fps 30 loop
$sequence escort "escort.smd" fps 20
