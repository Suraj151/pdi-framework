/* Power profiles from the sketch
 *
 * This example shows the power service's profile, then moves the device to the
 * saver profile for a minute, without keeping it in the config file, and back
 * to the profile it had. The saver profile lowers the clock and lets the radio
 * save power between beacons where the device port can, so the device answers
 * a little slower while it is in it. From the shell :
 *   power
 *   power profile balanced
 */

#include <PdiStack.h>

#if defined(ENABLE_POWER_SERVICE)

#include <service_provider/device/PowerServiceProvider.h>

#define SAVER_FOR_MS (60 * MILLISECOND_DURATION_1000)

uint8_t g_before = POWER_PROFILE_BALANCED;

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
 * the name of a profile
 */
const char *profile_name( uint8_t _profile ){

	if( POWER_PROFILE_PERFORMANCE == _profile ) return "performance";
	if( POWER_PROFILE_SAVER == _profile ) return "saver";
	return "balanced";
}

/**
 * say which profile is in use and the radio saving level
 */
void show_profile( const char *_when ){

	pdiutil::string line = _when;
	line += " ";
	line += profile_name( __power_service.profile() );
	line += ", radio saving level ";
	line += pdiutil::to_string( (int32_t)__power_service.radio() );
	say( " power : ", line.c_str() );
}

/**
 * go back to the profile the device had
 */
void restore_profile(){

	__power_service.setProfile( g_before, false );
	show_profile( "back to" );
}

#else
  #error "The power service is disabled ( ENABLE_POWER_SERVICE in devices/DeviceConfig.h of the framework library ), or the device port has none"
#endif


void setup() {

	PdiStack.initialize();

	g_before = __power_service.profile();
	show_profile( "starting in" );
	if( PDI_OK == __power_service.setProfile( POWER_PROFILE_SAVER, false ) ){
		show_profile( "now in" );
		__task_scheduler.setTimeout( restore_profile, SAVER_FOR_MS, millis() );
	}else{
		say( " power : ", "the saver profile is not available on this device" );
	}
}

void loop() {
	PdiStack.serve();
}
