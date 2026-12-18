#ifndef RMLUI_PANEL_H
#define RMLUI_PANEL_H
#ifdef _WIN32
#pragma once
#endif

#include "vgui_controls/Panel.h"
#include "utlstring.h"

namespace Rml
{
	class Context;
	class ElementDocument;
	class Element;
}

bool RmlUi_Initialize( const char *pszRootDir );
void RmlUi_Shutdown();
bool RmlUi_IsInitialized();
void RmlUi_SetDefaultStyle( const char *pszRcss );

class CRmlUiPanel : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( CRmlUiPanel, vgui::Panel );

public:
	CRmlUiPanel( vgui::Panel *pParent, const char *pszName, bool bAcceptInput );
	virtual ~CRmlUiPanel();

	bool LoadDocument( const char *pszPath );
	bool HasDocument() const { return m_pDocument != NULL; }
	Rml::Context *GetContext() const { return m_pContext; }
	Rml::ElementDocument *GetDocument() const { return m_pDocument; }
	void ReloadDocument();

	Rml::Element *GetElementById( const char *pszId );
	bool SetElementAttribute( const char *pszId, const char *pszName, const char *pszValue );
	bool SetElementProperty( const char *pszId, const char *pszName, const char *pszValue );
	bool SetElementClass( const char *pszId, const char *pszClass, bool bActive );
	void Spew();
	void Dump();

	virtual void Paint();
	virtual void OnThink();
	virtual bool ScaleWithScreen() const { return true; }
	virtual void PerformLayout();
	virtual void OnCursorMoved( int x, int y );
	virtual void OnCursorExited();
	virtual void OnMousePressed( vgui::MouseCode code );
	virtual void OnMouseDoublePressed( vgui::MouseCode code );
	virtual void OnMouseReleased( vgui::MouseCode code );
	virtual void OnMouseWheeled( int delta );
	virtual void OnKeyCodePressed( vgui::KeyCode code );
	virtual void OnKeyCodeReleased( vgui::KeyCode code );
	virtual void OnKeyTyped( wchar_t unichar );

private:
	friend void RmlUi_Shutdown();
	void CreateContext();
	void DestroyContext();
	int GetKeyModifiers() const;

	Rml::Context *m_pContext;
	Rml::ElementDocument *m_pDocument;
	CUtlString m_ContextName;
	CUtlString m_DocumentPath;
	bool m_bAcceptInput;
	int m_nLastDrawn;
	float m_flLastPaint;
	int m_nDumpedWide;
	int m_nDumpedTall;
};

#endif
