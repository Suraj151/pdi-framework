/* A capped data log with stdio streams and the system log through the POSIX API
 *
 * Every ten seconds this example appends a line to a CSV file with pdi_fopen and
 * pdi_fprintf, stamped with pdi_time, and once the file passes LOG_MAX bytes it
 * reads the last line back with pdi_fgets, starts the file over and reports the
 * rotation to the system log with pdi_syslog, where the shell's logs show it.
 *
 * After it has run for a while :
 *   cat /posix/readings.csv
 *   cat /var/log/syslog.info
 */

#include <PdiStack.h>

#if defined(ENABLE_POSIX_API) && defined(ENABLE_STORAGE_SERVICE)

#include <posix/pdi_posix.h>

#define LOG_DIR      "/posix"
#define LOG_PATH     LOG_DIR "/readings.csv"
#define LOG_MAX      1024
#define LOG_EVERY_MS (10 * MILLISECOND_DURATION_1000)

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
 * read the last line of the log, then start the file over and say so
 */
void rotate(){

	char line[64] = {0};
	char last[64] = {0};
	PDI_FILE *in = pdi_fopen( LOG_PATH, "r" );
	if( nullptr != in ){
		while( nullptr != pdi_fgets( line, sizeof(line), in ) ){
			memcpy( last, line, sizeof(last) );
		}
		pdi_fclose( in );
	}
	PDI_FILE *out = pdi_fopen( LOG_PATH, "w" );
	if( nullptr != out ){
		pdi_fputs( "time,free_heap\n", out );
		pdi_fclose( out );
	}
	pdi_syslog( PDI_LOG_INFO, "readings log started over, last line %s", last );
	say( "posix log     : ", "started over" );
}

/**
 * append one reading, starting the file over once it has grown past LOG_MAX
 */
void log_reading(){

	struct pdi_stat st;
	if( 0 == pdi_stat( LOG_PATH, &st ) && st.st_size > LOG_MAX ){
		rotate();
	}
	PDI_FILE *out = pdi_fopen( LOG_PATH, "a" );
	if( nullptr == out ){
		say( "posix log     : ", pdi_strerror( pdi_errno ) );
		return;
	}
	pdi_fprintf( out, "%ld,%u\n", (long)pdi_time( nullptr ), (unsigned)__i_dvc_ctrl.get_free_heap() );
	pdi_fclose( out );
}

#else
  #error "This example needs the POSIX layer ( ENABLE_POSIX_API ) and the storage service"
#endif


void setup() {

	PdiStack.initialize();

	pdi_mkdir( LOG_DIR, 0755 );
	pdi_openlog( "readings", 0, 0 );
	log_reading();
	__task_scheduler.setInterval( log_reading, LOG_EVERY_MS, millis() );
	say( "posix log     : ", "logging every 10 s to " LOG_PATH );
}

void loop() {
	PdiStack.serve();
}
