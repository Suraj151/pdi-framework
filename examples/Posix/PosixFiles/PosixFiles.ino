/* Files and directories through the POSIX API
 *
 * This example uses the POSIX layer from the sketch : it makes a directory,
 * writes a file with pdi_open and pdi_write, seeks and reads part of it back,
 * asks its size with pdi_stat, lists the directory with pdi_opendir and
 * pdi_readdir, and reports any failure with pdi_strerror.
 *
 * Every call goes through the same filesystem and permissions as the shell, so
 * after it has run you can log in and look :
 *   ls -la /posix
 *   cat /posix/hello.txt
 *
 * The POSIX layer is built when ENABLE_POSIX_API is defined; program loading
 * turns it on where the device port supports it.
 */

#include <PdiStack.h>

#if defined(ENABLE_POSIX_API) && defined(ENABLE_STORAGE_SERVICE)

#include <posix/pdi_posix.h>

#define DEMO_DIR  "/posix"
#define DEMO_FILE DEMO_DIR "/hello.txt"

/**
 * print a labelled line of text on the serial console
 */
void say( const char *_label, const char *_text ){

	iTerminalInterface *terminal = __i_dvc_ctrl.getTerminal();
	if( nullptr == terminal ){
		return;
	}
	terminal->with_timestamp()->write( _label );
	terminal->writeln( _text );
}

/**
 * print what went wrong with the last call, by its error number
 */
void fail( const char *_what ){

	pdiutil::string line = _what;
	line += " : ";
	line += pdi_strerror( pdi_errno );
	say( "posix failed  : ", line.c_str() );
}

/**
 * write a file, read part of it back from an offset and print its size
 */
void file_demo(){

	if( pdi_mkdir( DEMO_DIR, 0755 ) < 0 && EEXIST != pdi_errno ){
		fail( "mkdir " DEMO_DIR );
		return;
	}

	int fd = pdi_open( DEMO_FILE, O_CREAT | O_WRONLY | O_TRUNC, 0644 );
	if( fd < 0 ){
		fail( "open " DEMO_FILE );
		return;
	}
	const char text[] = "hello from the POSIX layer\n";
	pdi_write( fd, text, sizeof(text) - 1 );
	pdi_close( fd );

	fd = pdi_open( DEMO_FILE, O_RDONLY );
	if( fd < 0 ){
		fail( "open for reading" );
		return;
	}
	char word[8] = {0};
	pdi_lseek( fd, 6, SEEK_SET );
	pdi_read( fd, word, 4 );
	pdi_close( fd );
	say( "posix read    : ", word );

	struct pdi_stat st;
	if( 0 == pdi_stat( DEMO_FILE, &st ) ){
		pdiutil::string size = pdiutil::to_string( (int32_t)st.st_size );
		size += " bytes";
		say( "posix size    : ", size.c_str() );
	}
}

/**
 * list the names in the demo directory
 */
void dir_demo(){

	PDI_DIR *dir = pdi_opendir( DEMO_DIR );
	if( nullptr == dir ){
		fail( "opendir " DEMO_DIR );
		return;
	}
	struct pdi_dirent *entry = nullptr;
	while( nullptr != ( entry = pdi_readdir( dir ) ) ){
		say( "posix entry   : ", entry->d_name );
	}
	pdi_closedir( dir );
}

#else
  #error "The POSIX layer is off. Define ENABLE_POSIX_API ( in the device port's device_config.h or on the build line ), or enable program loading, which turns it on, for this example"
#endif


void setup() {

	PdiStack.initialize();

	file_demo();
	dir_demo();
	say( "posix files   : ", "done" );
}

void loop() {
	PdiStack.serve();
}
