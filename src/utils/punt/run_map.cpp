// Command sequence runner for Hammer's F9 dialog. Execute each task directly.
#include <windows.h>
#include <shellapi.h>
#include <conio.h>
#include <io.h>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>
namespace fs = std::filesystem;

static int Execute( const std::string &bytes )
{
    const int count = MultiByteToWideChar( CP_ACP, 0, bytes.c_str(), -1, nullptr, 0 );
    if ( count <= 1 ) return ERROR_INVALID_PARAMETER;
    std::vector<wchar_t> text( count );
    MultiByteToWideChar( CP_ACP, 0, bytes.c_str(), -1, text.data(), count );
    int argc = 0;
    wchar_t **args = CommandLineToArgvW( text.data(), &argc );
    if ( !args || !argc ) return ERROR_INVALID_PARAMETER;
    std::vector<std::wstring> argv( args, args + argc );
    LocalFree( args );
    wprintf( L"> %s\n", text.data() );
    fflush( stdout );
    auto is = [&](const wchar_t *cmd) { return !_wcsicmp( argv[0].c_str(), cmd ); };
    if ( is( L"cd" ) && argc == 2 ) fs::current_path( argv[1] );
    else if ( is( L"copy" ) && argc == 3 )
        fs::copy_file( argv[1], argv[2], fs::copy_options::overwrite_existing );
    else if ( is( L"ren" ) && argc == 3 ) fs::rename( argv[1], argv[2] );
    else if ( is( L"del" ) && argc == 2 )
    {
        if ( fs::is_regular_file( argv[1] ) ) fs::remove( argv[1] );
    }
    else
    {
        STARTUPINFOW start{ sizeof(start) };
        PROCESS_INFORMATION proc{};
        if ( !CreateProcessW( nullptr, text.data(), nullptr, nullptr, TRUE, 0, nullptr, nullptr, &start, &proc ) )
            return GetLastError();
        CloseHandle( proc.hThread );
        DWORD code = 1;
        if ( WaitForSingleObject( proc.hProcess, INFINITE ) == WAIT_OBJECT_0 )
            GetExitCodeProcess( proc.hProcess, &code );
        CloseHandle( proc.hProcess );
        return int(code);
    }
    return 0;
}

int wmain( int argc, wchar_t **argv )
{
    bool wait = false;
    int result = 0;
    try
    {
        for ( int arg = 1; arg < argc && !result; ++arg )
        {
            if ( !_wcsicmp( argv[arg], L"-WaitForKeypress" ) ) { wait = true; continue; }
            std::wstring encoded( argv[arg] );
            if ( encoded.size() % 2 ) return ERROR_INVALID_DATA;
            std::string decoded;
            for ( size_t i = 0; i < encoded.size(); i += 2 )
            {
                unsigned lo = encoded[i] - 'a', hi = encoded[i+1] - 'a';
                if ( lo > 15 || hi > 15 || !(lo | hi) ) return ERROR_INVALID_DATA;
                decoded += char( lo | hi << 4 );
            }
            result = Execute( decoded );
        }
    }
    catch ( const std::exception &error )
    {
        fprintf( stderr, "%s\n", error.what() );
        result = 1;
    }
    if ( result ) fprintf( stderr, "Map build stopped with code %d.\n", result );
    if ( wait && _isatty( _fileno(stdin) ) ) { wprintf( L"Press any key to close.\n" ); _getch(); }
    return result;
}
