/* Network time from the sketch
 *
 * This example waits for the time service to take the time from the network,
 * then prints the UTC time and the local time, shifted by the zone set with
 * timedatectl, once a minute from the task scheduler.
 *
 * Until the clock is set the time reads as unknown, so code that stamps data
 * should check it first, as this example does. From the shell :
 *   date
 *   timedatectl
 */

#include <PdiStack.h>

#define TIME_EVERY_MS (60 * MILLISECOND_DURATION_1000)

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
 * print the time in UTC and in the local zone, or say it is not set yet
 */
void show_time(){

	if( !__i_ntp.is_valid_ntptime() ){
		say( " time : ", "not set yet, waiting for the network" );
		return;
	}
	uint32_t now = (uint32_t)__i_ntp.get_ntp_time();
	char text[24];
	EpochToDateTimeString( now, text, sizeof(text) );
	say( " time utc   : ", text );
	EpochToDateTimeString( now + __time_service.localOffset(), text, sizeof(text) );
	say( " time local : ", text );
}

/**
 * check every second until the clock is set, then once a minute
 */
void wait_for_time(){

	show_time();
	if( __i_ntp.is_valid_ntptime() ){
		__task_scheduler.setInterval( show_time, TIME_EVERY_MS, millis() );
		return;
	}
	__task_scheduler.setTimeout( wait_for_time, 1000, millis() );
}


void setup() {

	PdiStack.initialize();
	wait_for_time();
}

void loop() {
	PdiStack.serve();
}
