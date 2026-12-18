#ifndef PUNT_RML_MENUS_H
#define PUNT_RML_MENUS_H
#ifdef _WIN32
#pragma once
#endif

namespace vgui
{
	class Panel;
}

typedef void ( *PuntMenuCallback_t )( void );

bool PuntRmlUi_Init();
void PuntRmlMenus_Create( vgui::Panel *pParent );
void PuntRmlMenus_Shutdown();
bool PuntRmlMenus_IsActive();
bool PuntRmlMenus_ReplacesMainMenu();
bool PuntRmlMenus_ReplacesPauseMenu();
bool PuntRmlMenus_WantsEscape();
void PuntRmlMenus_Update( vgui::Panel *pParent, bool bUIVisible, bool bLevelLoading, bool bConnected, bool bBackgroundLevel );
void PuntRmlMenus_SetLoadingProgress( float flProgress );
void PuntRmlMenus_BeginLoading( const char *pszLevel );
bool PuntRmlMenus_ShowMessage( const char *pszTitle, const char *pszText, const wchar_t *pwszText, bool bCancel, PuntMenuCallback_t pfnOk, PuntMenuCallback_t pfnCancel );

#endif
