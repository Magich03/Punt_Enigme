#ifndef PUNT_LIGHTING_WARNINGS_H
#define PUNT_LIGHTING_WARNINGS_H
#pragma once

enum PuntLightingIssue_t
{
	PUNT_PREVIEW = 1 << 0,
	PUNT_NO_PROP_LIGHTING = 1 << 1,
	PUNT_LDR_ONLY = 1 << 2,
	PUNT_NO_CUBEMAPS = 1 << 3,
	PUNT_NO_PROP_LIGHTMAPS = 1 << 4,
	PUNT_NO_VIS = 1 << 5,
	PUNT_UNLIT = 1 << 6
};

extern unsigned int g_nPuntLightingIssues;
extern unsigned int g_nPuntCompileWarnings;
extern unsigned int g_nPuntLightingRevision;

#endif
