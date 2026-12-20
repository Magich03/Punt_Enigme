#include <windows.h>
#include <shobjidl.h>
#include <shellapi.h>
#include <wrl/client.h>
#include <string>

using Microsoft::WRL::ComPtr;
using std::wstring;

#if defined(PUNT_QCGENERATOR)
static const wchar_t title[] = L"PUNT - Generate a static prop QC";
static const COMDLG_FILTERSPEC source = { L"Studio model source", L"*.smd" };
static const wchar_t extension[] = L".smd";
#elif defined(PUNT_STUDIOMDLGUI)
static const wchar_t title[] = L"PUNT - Compile model";
static const COMDLG_FILTERSPEC source = { L"Model compile script", L"*.qc" };
static const wchar_t extension[] = L".qc";
#else
static const wchar_t title[] = L"PUNT - Compile texture";
static const COMDLG_FILTERSPEC source = { L"Source image", L"*.png;*.tga;*.bmp;*.jpg;*.jpeg;*.psd;*.txt" };
#endif

static wstring Directory( const wstring &path )
{
	return path.substr( 0, path.find_last_of( L"\\/" ) );
}

static HRESULT SelectSource( wstring &path, wstring &options )
{
	ComPtr<IFileOpenDialog> open;
	HRESULT hr = CoCreateInstance( CLSID_FileOpenDialog, NULL, CLSCTX_INPROC_SERVER, IID_PPV_ARGS( &open ) );
	if ( FAILED( hr ) ) return hr;
	open->SetTitle( title );
	open->SetOptions( FOS_FILEMUSTEXIST | FOS_FORCEFILESYSTEM | FOS_NOCHANGEDIR );
	open->SetFileTypes( 1, &source );
	ComPtr<IFileDialogCustomize> controls;
	if ( FAILED( hr = open.As( &controls ) ) ) return hr;
#if defined(PUNT_VTEX_GUI3)
	controls->AddCheckButton( 1, L"Normal map", FALSE );
	controls->AddCheckButton( 2, L"Clamp edges", FALSE );
	controls->AddCheckButton( 3, L"Disable mipmaps", FALSE );
	controls->AddCheckButton( 4, L"Disable LOD reduction", FALSE );
	controls->AddCheckButton( 5, L"Trilinear filtering", FALSE );
	controls->AddComboBox( 6 );
	controls->AddControlItem( 6, 1, L"Texture only" );
	controls->AddControlItem( 6, 2, L"Material - LightmappedGeneric" );
	controls->AddControlItem( 6, 3, L"Material - VertexLitGeneric" );
	controls->AddControlItem( 6, 4, L"Material - UnlitGeneric" );
	controls->SetSelectedControlItem( 6, 1 );
	controls->AddComboBox( 7 );
	controls->AddControlItem( 7, 1, L"Compression from settings or automatic" );
	controls->AddControlItem( 7, 2, L"DXT1 - opaque" );
	controls->AddControlItem( 7, 3, L"DXT5 - alpha" );
	controls->AddControlItem( 7, 4, L"RGBA8888 - uncompressed" );
	controls->SetSelectedControlItem( 7, 1 );
#elif defined(PUNT_STUDIOMDLGUI)
	controls->AddCheckButton( 1, L"Fast build", FALSE );
#endif
	if ( FAILED( hr = open->Show( NULL ) ) ) return hr;
	BOOL checked;
#if defined(PUNT_VTEX_GUI3)
	if ( SUCCEEDED( controls->GetCheckButtonState( 1, &checked ) ) && checked ) options += L" -normal";
	if ( SUCCEEDED( controls->GetCheckButtonState( 2, &checked ) ) && checked ) options += L" -clamp";
	if ( SUCCEEDED( controls->GetCheckButtonState( 3, &checked ) ) && checked ) options += L" -nomip";
	if ( SUCCEEDED( controls->GetCheckButtonState( 4, &checked ) ) && checked ) options += L" -nolod";
	if ( SUCCEEDED( controls->GetCheckButtonState( 5, &checked ) ) && checked ) options += L" -trilinear";
	DWORD material = 1;
	if ( SUCCEEDED( controls->GetSelectedControlItem( 6, &material ) ) )
	{
		if ( material == 2 ) options += L" -shader LightmappedGeneric";
		if ( material == 3 ) options += L" -shader VertexLitGeneric";
		if ( material == 4 ) options += L" -shader UnlitGeneric";
	}
	DWORD compression = 1;
	if ( SUCCEEDED( controls->GetSelectedControlItem( 7, &compression ) ) )
	{
		if ( compression == 2 ) options += L" -dxt1";
		if ( compression == 3 ) options += L" -dxt5";
		if ( compression == 4 ) options += L" -nocompress";
	}
#elif defined(PUNT_STUDIOMDLGUI)
	if ( SUCCEEDED( controls->GetCheckButtonState( 1, &checked ) ) && checked ) options += L" -fastbuild";
#endif
	ComPtr<IShellItem> item;
	if ( FAILED( hr = open->GetResult( &item ) ) ) return hr;
	PWSTR name = NULL;
	if ( FAILED( hr = item->GetDisplayName( SIGDN_FILESYSPATH, &name ) ) ) return hr;
	path = name;
	CoTaskMemFree( name );
	return S_OK;
}

#ifdef PUNT_QCGENERATOR
static bool GenerateQC( const wstring &path, const wstring &output )
{
	wstring name = path.substr( path.find_last_of( L"\\/" ) + 1 );
	if ( name.size() <= 4 || name.find_first_of( L"\"$\r\n" ) != wstring::npos ) return false;
	wstring text = L"$modelname \"props/" + name.substr( 0, name.size() - 4 ) + L".mdl\"\r\n"
		L"$body \"body\" \"" + name + L"\"\r\n$staticprop\r\n$surfaceprop \"default\"\r\n"
		L"$cdmaterials \"models/props/\"\r\n$sequence \"idle\" \"" + name + L"\" fps 30\r\n";
	char bytes[4096];
	BOOL lossy = FALSE;
	int size = WideCharToMultiByte( CP_ACP, 0, text.c_str(), (int)text.size(), bytes, sizeof( bytes ), NULL,
		GetACP() == CP_UTF8 ? NULL : &lossy );
	if ( size <= 0 || lossy ) return false;
	HANDLE file = CreateFileW( output.c_str(), GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL );
	if ( file == INVALID_HANDLE_VALUE ) return false;
	DWORD written = 0;
	bool ok = WriteFile( file, bytes, size, &written, NULL ) && written == (DWORD)size;
	CloseHandle( file );
	if ( !ok ) DeleteFileW( output.c_str() );
	return ok;
}
#else
static bool Compile( const wstring &path, wstring options )
{
	wchar_t module[MAX_PATH];
	DWORD length = GetModuleFileNameW( NULL, module, MAX_PATH );
	if ( !length || length >= MAX_PATH ) return false;
	wstring bin = Directory( module );
#ifdef PUNT_STUDIOMDLGUI
	wstring program = bin + L"\\studiomdl.exe";
	wstring root = Directory( bin );
	if ( !_wcsicmp( bin.substr( root.size() + 1 ).c_str(), L"x64" ) ) root = Directory( root );
	wchar_t project[MAX_PATH];
	length = GetEnvironmentVariableW( L"VProject", project, MAX_PATH );
	wstring game = length && length < MAX_PATH ? project : root + L"\\punt";
	if ( game.find( L'"' ) != wstring::npos ) return false;
	while ( !game.empty() && game.back() == L'\\' ) game.pop_back();
	if ( GetFileAttributesW( ( game + L"\\gameinfo.txt" ).c_str() ) == INVALID_FILE_ATTRIBUTES ) return false;
	options += L" -nop4 -game \"" + game + L"\"";
#else
	wstring program = bin + L"\\vtex.exe";
#endif
	wstring cmd = L"\"" + program + L"\"" + options + L" \"" + path + L"\"";
	STARTUPINFOW start = {};
	start.cb = sizeof( start );
	PROCESS_INFORMATION process = {};
	if ( !CreateProcessW( program.c_str(), &cmd[0], NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL,
		Directory( path ).c_str(), &start, &process ) ) return false;
	CloseHandle( process.hThread );
	DWORD code = 1;
	bool ok = WaitForSingleObject( process.hProcess, INFINITE ) == WAIT_OBJECT_0 &&
		GetExitCodeProcess( process.hProcess, &code ) && code == 0;
	CloseHandle( process.hProcess );
	return ok;
}
#endif

static int Run( const wchar_t *arg )
{
	wstring path, options;
	if ( arg )
	{
		wchar_t full[MAX_PATH];
		DWORD length = GetFullPathNameW( arg, MAX_PATH, full, NULL );
		if ( !length || length >= MAX_PATH ) return 2;
		path = full;
	}
	else
	{
		HRESULT hr = SelectSource( path, options );
		if ( hr == HRESULT_FROM_WIN32( ERROR_CANCELLED ) ) return 0;
		if ( FAILED( hr ) ) return 1;
	}
	size_t dot = path.find_last_of( L"./\\" );
	DWORD attributes = GetFileAttributesW( path.c_str() );
	if ( dot == wstring::npos || attributes == INVALID_FILE_ATTRIBUTES || ( attributes & FILE_ATTRIBUTE_DIRECTORY ) ) return 2;
#ifdef PUNT_VTEX_GUI3
	wstring suffix = path.substr( dot );
	if ( _wcsicmp( suffix.c_str(), L".tga" ) && _wcsicmp( suffix.c_str(), L".png" ) &&
		 _wcsicmp( suffix.c_str(), L".bmp" ) && _wcsicmp( suffix.c_str(), L".jpg" ) && _wcsicmp( suffix.c_str(), L".jpeg" ) &&
		 _wcsicmp( suffix.c_str(), L".txt" ) && _wcsicmp( suffix.c_str(), L".psd" ) ) return 2;
	wstring output = path.substr( 0, dot ) + L".vtf";
	if ( GetFileAttributesW( output.c_str() ) != INVALID_FILE_ATTRIBUTES &&
		( arg || MessageBoxW( NULL, output.c_str(), L"Replace existing texture?", MB_YESNO | MB_DEFBUTTON2 ) != IDYES ) ) return 2;
	if ( options.find( L" -shader " ) != wstring::npos )
	{
		wstring material = path.substr( 0, dot ) + L".vmt";
		if ( GetFileAttributesW( material.c_str() ) != INVALID_FILE_ATTRIBUTES &&
			MessageBoxW( NULL, material.c_str(), L"Replace existing material?", MB_YESNO | MB_DEFBUTTON2 ) != IDYES ) return 2;
	}
#else
	if ( _wcsicmp( path.c_str() + dot, extension ) ) return 2;
#endif
#ifdef PUNT_QCGENERATOR
	return GenerateQC( path, path.substr( 0, dot ) + L".qc" ) ? 0 : 1;
#else
	return Compile( path, options ) ? 0 : 1;
#endif
}

int WINAPI WinMain( HINSTANCE, HINSTANCE, LPSTR, int )
{
	if ( FAILED( CoInitializeEx( NULL, COINIT_APARTMENTTHREADED ) ) ) return 1;
	int count = 0;
	LPWSTR *args = CommandLineToArgvW( GetCommandLineW(), &count );
	int result = count == 1 || count == 2 ? Run( count == 2 ? args[1] : NULL ) : 2;
	if ( count == 1 && result )
		MessageBoxW( NULL, L"Check the input file, destination and write permissions. Existing QC files are preserved.", title, MB_ICONERROR );
	LocalFree( args );
	CoUninitialize();
	return result;
}
