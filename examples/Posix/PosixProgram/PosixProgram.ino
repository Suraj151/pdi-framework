/* Starting a loaded program and reading its status through the POSIX API
 *
 * On a device port that loads programs, this example starts the program file
 * at PROGRAM_PATH with pdi_spawn, giving it two arguments, and reads its exit
 * status with pdi_waitpid. The loop never waits, so it asks with PDI_WNOHANG
 * on each pass until the program has ended.
 *
 * Put a program on the device first, for example with sftp or the portal's
 * upload, as /apps/hello.app.elf. The program's main gets the path and the
 * two words as argv, and whatever it returns, or passes to pdi_exit, is the
 * status printed here.
 */

#include <PdiStack.h>

#if defined(ENABLE_POSIX_API) && defined(ENABLE_PROGRAM_EXEC)

#include <posix/pdi_posix.h>

#define PROGRAM_PATH "/apps/hello.app.elf"

pdi_pid_t g_program = 0;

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
 * start the program with its arguments
 */
void start_program(){

	char *const argv[] = { (char *)PROGRAM_PATH, (char *)"one", (char *)"two", nullptr };
	int err = pdi_spawn( &g_program, PROGRAM_PATH, argv );
	if( 0 != err ){
		say( "posix spawn   : ", pdi_strerror( err ) );
		g_program = 0;
		return;
	}
	pdiutil::string line = "started, pid ";
	line += pdiutil::to_string( (int32_t)g_program );
	say( "posix spawn   : ", line.c_str() );
}

/**
 * report the program's status once it has ended
 */
void check_program(){

	if( 0 == g_program ){
		return;
	}
	int status = 0;
	pdi_pid_t ended = pdi_waitpid( g_program, &status, PDI_WNOHANG );
	if( 0 == ended ){
		return;
	}
	g_program = 0;
	if( ended < 0 ){
		say( "posix wait    : ", pdi_strerror( pdi_errno ) );
		return;
	}
	pdiutil::string line = "ended with status ";
	line += pdiutil::to_string( (int32_t)PDI_WEXITSTATUS( status ) );
	say( "posix wait    : ", line.c_str() );
}

#else
  #error "This example needs a device port that loads programs ( ENABLE_PROGRAM_EXEC ), which turns the POSIX layer on"
#endif


void setup() {

	PdiStack.initialize();
	start_program();
}

void loop() {
	PdiStack.serve();
	check_program();
}
