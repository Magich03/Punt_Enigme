$modelname "punt/outpost/sentry.mdl"
$cdmaterials "models/punt/outpost"
$surfaceprop "cloth"
$bbox -114 -36 -6 44 54 96
$cbox -114 -36 -6 44 54 96
$body "sentry_mask" "sentry_mask.smd"
$body "sentry" "sentry.smd"
$body "sentry_fatigues" "sentry_fatigues.smd"
$body "sentry_hands" "sentry_hands.smd"
$body "sentry_rifle" "sentry_rifle.smd"
$sequence sentry_idle "sentry_idle.smd" fps 1 loop
$sequence intercept "intercept.smd" fps 30
$sequence cover "cover.smd" fps 30
$sequence cover_idle "cover_idle.smd" fps 1 loop
$sequence escort "escort.smd" fps 20
