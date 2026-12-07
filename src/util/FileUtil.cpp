//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

#include "FileUtil.h"
#include "tinydir.h"
#include <regex>


#ifdef __APPLE__
#include <mach-o/dyld.h>    /* _NSGetExecutablePath */
#endif

#ifdef WIN32
#include <windows.h>
#include <Shlwapi.h>
#include <direct.h>
#else
#include <unistd.h>
#include <libgen.h>
#include <pwd.h>
#endif

#ifdef __FreeBSD__
#include <libgen.h>
#endif

#include <APIDefines.h>
#include <ProcessUtil.h>

#include <algorithm>
#include <filesystem>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <system_error>

vector< string > ScanFolder( const char* dir_path )
{
    vector< string > file_vec;
    tinydir_dir dir;

    //==== Open Path ====//
    if ( tinydir_open( &dir, dir_path ) == -1 )
    {
        tinydir_close( &dir );
        return file_vec;
    }

    //==== Load Files ====//
    while ( dir.has_next )
    {
        tinydir_file file;
        if ( tinydir_readfile( &dir, &file ) == -1 )
        {
        }
        else if ( file.is_dir )
        {
        }
        else
        {
            file_vec.emplace_back( file.name );
        }
        tinydir_next( &dir );
    }
    tinydir_close( &dir );

    return file_vec;
}

int ScanFolder()
{
    tinydir_dir dir;
    if ( tinydir_open( &dir, "." ) == -1 )
    {
        perror( "Error opening file" );
        goto bail;
    }

    while ( dir.has_next )
    {
        tinydir_file file;
        if ( tinydir_readfile( &dir, &file ) == -1 )
        {
            perror( "Error getting file" );
            goto bail;
        }

        printf( "%s", file.name );
        if ( file.is_dir )
        {
            printf( "/" );
        }
        printf( "\n" );

        tinydir_next( &dir );
    }

bail:
    tinydir_close( &dir );
    return 0;
}


//DIR *dir;
//struct dirent *ent;
//if ((dir = opendir ("c:\\")) != nullptr)
//{
//  /* print all the files and directories within directory */
//  while ((ent = readdir (dir)) != nullptr)
//  {
//      printf ("%s\n", ent->d_name);
//  }
//  closedir (dir);
//}
//else
//{
//  /* could not open directory */
//  perror ("");
//  return EXIT_FAILURE;
//}
//return 0;

string PathToExe()
{

    int bufsize = 255;
    char *path = nullptr;
    bool done = false;

#ifdef __FreeBSD__
    char exepath[PATH_MAX];

    ::realpath("/proc/curproc/file", exepath);

    return dirname(exepath);
#endif

// Pre-loop initialization.
#ifdef WIN32
    // Will contain exe path
    HMODULE hModule = GetModuleHandle(nullptr);
    if (hModule != nullptr)
    {
#endif

    while( !done )
    {
        path = (char*) realloc( path, bufsize * sizeof(char));

#ifdef WIN32
        DWORD size = GetModuleFileName(hModule, path, bufsize);
        if( size < bufsize )
        {
            char *cpath = (char*) malloc( 2 * bufsize * sizeof(char) );
            PathCanonicalize( cpath, path );
            if ( cpath )
            {
                free( path );
                path = cpath;
            }
            PathRemoveFileSpec( path );
            done = true;
        }
#else

#ifdef __APPLE__
        uint32_t size = bufsize;
        if (_NSGetExecutablePath(path, &size) == 0)
        {
            done = true;
        }
#else
        ssize_t size = readlink("/proc/self/exe", path, bufsize);
        if ( size < bufsize - 1 )
        {
            path[size] = '\0';
            done = true;
        }
#endif
        if ( done )
        {
            char* cpath = nullptr;
            cpath = realpath( path, nullptr );
            if ( cpath )
            {
                free( path );
                path = cpath;
            }

            // dirname may answer in storage of its own, so its answer is copied out
            char *ppath = (char*) malloc( ( strlen( path ) + 1 ) * sizeof(char) );
            strcpy( ppath, path );
            char *dpath = dirname( ppath );
            if ( dpath )
            {
                char *npath = (char*) malloc( ( strlen( dpath ) + 1 ) * sizeof(char) );
                strcpy( npath, dpath );
                free( path );
                path = npath;
            }
            free( ppath );
        }
#endif

        bufsize *= 2;
    }  // while( !done )

// Handle pre-loop initialization failure.
#ifdef WIN32
    }
    else
    {
        path = (char*) realloc( path, bufsize * sizeof(char));
        path[0] = '\0';
    }
#endif

    string spath( path );

    free( path );

    return spath;
}

string PathToHome()
{
#ifdef WIN32
    char * homedir;
    homedir = getenv( "USERPROFILE" );

    if ( !homedir )
    {
        char * drive = getenv( "HOMEDRIVE" );
        char * path = getenv( "HOMEPATH" );
        if ( drive && path )
        {
            return string( drive ) + string( path );
        }
        return string();
    }
    else
    {
        return string( homedir );
    }
#else
    char * homedir;
    homedir = getenv( "HOME" );

    if ( !homedir )
    {
        struct passwd* pwd = getpwuid(getuid());
        if (pwd)
        {
            homedir = pwd->pw_dir;
        }
    }

    if( homedir )
    {
        return string( homedir );
    }
    return string();
#endif
}

string PathToCWD()
{
    char buff[FILENAME_MAX];
#ifdef WIN32
    if ( !_getcwd( buff, FILENAME_MAX ) )
    {
        return string();
    }
#else
    if ( !getcwd( buff, FILENAME_MAX ) )
    {
        return string();
    }
#endif
    return string( buff );
}

bool CheckForFile( const string &path, const string &file )
{
    string pathfile = path + string( "/" ) + file;
    return FileExist( pathfile );
}

bool FileExist( const string & file )
{
    return std::filesystem::exists( file );
}

// mkdir is not portable: MSVC spells it _mkdir, takes no mode, and declares it in
// <direct.h> rather than <sys/stat.h>, so every raw use of it in this tree has needed its
// own #ifdef, and one written without one does not compile at all.  std::filesystem says
// the same thing once, everywhere.
bool MakeDirectory( const string & path )
{
    std::error_code ec;

    std::filesystem::create_directories( path, ec );

    // create_directories reports false when the directory was already there, which is not a
    // failure for any caller here.  Ask the question the callers actually mean.
    return std::filesystem::is_directory( path, ec );
}

// function is used to wait for the result to show up on the file system
int WaitForFile( const string &filename )
{
    // Wait until the results show up on the file system
    int n_wait = 0;
    // wait no more than 5 seconds = (50*100)/1000
    bool lastfile = FileExist( filename );
    while ( !lastfile && ( n_wait < 100 ) )
    {
        n_wait++;
        SleepForMilliseconds( 50 );
        lastfile = FileExist( filename );
    }

    if ( lastfile )
    {
        return vsp::VSP_OK;
    }

    SleepForMilliseconds( 100 );  //additional wait for file

    if ( FileExist( filename ) )
    {
        return vsp::VSP_OK;
    }
    else
    {
        return vsp::VSP_FILE_DOES_NOT_EXIST;
    }
}

int WaitForFiles( const vector < string > & fnames )
{
    int n_wait = 0;
    int ifile = 0;
    int nfile = fnames.size();

    bool lastfile = false;

    while ( ( ifile < nfile ) && ( n_wait < 100 ) )
    {
        lastfile = FileExist( fnames[ifile] );
        if ( lastfile )
        {
            ifile++;
        }
        else
        {
            n_wait++;
            SleepForMilliseconds( 50 );
        }
    }

    if ( lastfile )
    {
        return vsp::VSP_OK;
    }
    else
    {
        return vsp::VSP_FILE_DOES_NOT_EXIST;
    }
}

// This is similar to basename() on linux and returns the last portion of the pathfile string
string GetFilename( const string &pathfile )
{
    /*  _splitpath is defined on windows only
    char drive[1000];       // Drive     : Output
    char dir[1000];         // Directory : Output
    char fname[1000];       // Filename  : Output
    char ext[1000];         // Extension : Output
    _splitpath(pathfile.c_str(),drive,dir,fname,ext);
    strcat(fname,ext);
    return fname;
    */

    string sepToken;
    sepToken = "/";

    // split headerstr into fieldnames
    std::vector<string>fileParts;
    int n_parts = 0;
    char * pch;
    char strbuf[1000];
    strcpy( strbuf, pathfile.c_str() );
    pch = strtok ( strbuf, sepToken.c_str() );
    while ( pch != nullptr )
    {
        n_parts++;
        fileParts.emplace_back( pch );
        pch = strtok ( nullptr, sepToken.c_str() );
    }

    return fileParts.back();

}

string GetBasename( const string &fname )
{
    //==== Figure Out Basename ====//
    string base_name = fname;
    std::string::size_type loc = base_name.find_last_of( '.' );
    if ( loc != base_name.npos )
    {
        base_name = base_name.substr( 0, loc );
    }
    return base_name;
}

void GetPathFile( const string &pathfile, string &path, string &file )
{
    std::string::size_type loc = pathfile.find_last_of( "/\\" );

    if ( loc == string::npos ) // No slash found.
    {
        path = ".";
        file = pathfile;
    }
    else
    {
        path = pathfile.substr( 0, loc );  // No trailing slash.
        file = pathfile.substr( loc + 1 ); // No leading slash.
    }
}

void AppendFile_BtoA( FILE* fpa, FILE* fpb )
{
    if ( fpa && fpb )
    {
        // Obtain B file size:
        fseek( fpb, 0, SEEK_END );
        long lSize = ftell( fpb );
        rewind( fpb );

        // Allocate memory to contain the whole file:
        char * buffer = (char*)malloc( sizeof( char )*lSize + 1 );
        if ( buffer == nullptr )
        {
            printf( "AppendFile_BtoA memory error\n" );
            return;
        }

        // Copy B file into the buffer:
        size_t result = fread( buffer, 1, lSize, fpb );
        buffer[ result ] = '\0';
        if ( result != lSize )
        {
            printf( "AppendFile_BtoA reading error\n" );
        }

        // The whole file is now loaded in the memory buffer. Write to A file
        fprintf( fpa, "%s", buffer );

        // Free memory
        free( buffer );
    }
}

void EnforceFilter( string &in, const string & filter )
{
    string desiredext = filter.substr( 1, string::npos ); // Skip leading character probably '*'.
    string desiredlower = desiredext;
    std::transform( desiredlower.begin(), desiredlower.end(), desiredlower.begin(), ::tolower );

    std::string::size_type extIndex = in.find_last_of( '.' );

    if( extIndex == std::string::npos )
    {
        in += desiredext;
    }
    else
    {
        std::string ext = in.substr( extIndex, in.size() - extIndex );
        std::transform( ext.begin(), ext.end(), ext.begin(), ::tolower );
        if( ext != desiredlower ) // compare in lower case
        {
            in += desiredext;
        }
    }
}

std::vector< fs::path > get_files_matching_pattern( const std::string& full_pattern )
{
    string base_path, base_fname;
    GetPathFile( full_pattern, base_path, base_fname );

    return get_files_matching_pattern( base_path, base_fname );
}

// Function to get a list of files matching a wildcard pattern
std::vector < fs::path > get_files_matching_pattern( const fs::path &directory, const std::string &pattern )
{
    std::vector < fs::path > matching_files;
    // Convert wildcard pattern to regex
    std::string regex_pattern = pattern;
    // Escape special regex characters except * and ?
    for ( size_t i = 0; i < regex_pattern.length(); ++i )
    {
        if ( regex_pattern[ i ] == '.' ||
             regex_pattern[ i ] == '+' ||
             regex_pattern[ i ] == '(' ||
             regex_pattern[ i ] == ')' ||
             regex_pattern[ i ] == '[' ||
             regex_pattern[ i ] == ']' ||
             regex_pattern[ i ] == '^' ||
             regex_pattern[ i ] == '$' )
        {
            regex_pattern.insert( i, "\\" );
            i++;
        }

        if ( regex_pattern[ i ] == '*' )
        {
            regex_pattern.insert( i, "." );
            i++;
        }
    }

    std::replace( regex_pattern.begin(), regex_pattern.end(), '?', '.' );
    std::regex re( regex_pattern );

    if ( fs::exists( directory ) && fs::is_directory( directory ) )
    {
        for ( const auto &entry: fs::directory_iterator( directory ) )
        {
            if ( fs::is_regular_file( entry ) && std::regex_match( entry.path().filename().string(), re ) )
            {
                matching_files.push_back( entry.path() );
            }
        }
    }
    return matching_files;
}

void remove_files( const std::vector< fs::path > &file_list )
{
    for ( const auto &file_path: file_list )
    {
        try
        {
            std::filesystem::remove( file_path );
        }
        catch ( const std::filesystem::filesystem_error &e )
        {
            // Error attempting to remove file.
        }
    }
}
