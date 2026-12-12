/* Running a loaded program from the sketch
 *
 * On a device port that loads programs, this example starts the program file
 * at PROGRAM_PATH on a task of its own with programSpawn, giving it two
 * arguments, and reads its exit status with programWait, which answers
 * PDI_ERR_AGAIN while the program runs. The same program runs from the shell
 * with exec; this is how a sketch does it without the POSIX layer.
 *
 * Put a program on the device first, for example with sftp or the portal's
 * upload, as /apps/hello.app.elf. Its main gets the path and the two words as
 * argv, and its return is the status printed here.
 */

#include <PdiStack.h>

#if defined(ENABLE_PROGRAM_EXEC)

#include <interface/pdi/impl/modules/exec/ProgramProcess.h>

#define PROGRAM_PATH "/apps/hello.app.elf"

pdiutil::task_id_t g_program = -1;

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
 * start the program with its arguments, keeping its status to wait for
 */
void start_program(){

	const char *argv[] = { PROGRAM_PATH, "one", "two" };
	int32_t err = programSpawn( PROGRAM_PATH, 3, argv, nullptr, true, g_program );
	if( PDI_OK != err ){
		pdiutil::string line = "could not start, error ";
		line += pdiutil::to_string( err );
		say( " program : ", line.c_str() );
		return;
	}
	pdiutil::string line = "started, pid ";
	line += pdiutil::to_string( (int32_t)g_program );
	say( " program : ", line.c_str() );
}

/**
 * report the program's status once it has ended
 */
void check_program(){

	if( g_program < 0 ){
		return;
	}
	int32_t status = 0;
	if( PDI_ERR_AGAIN == programWait( g_program, status ) ){
		return;
	}
	g_program = -1;
	pdiutil::string line = "ended with status ";
	line += pdiutil::to_string( status );
	say( " program : ", line.c_str() );
}

#else
  #error "This example needs a device port that loads programs ( ENABLE_PROGRAM_EXEC )"
#endif


void setup() {

	PdiStack.initialize();
	start_program();
}

void loop() {
	PdiStack.serve();
	check_program();
}
