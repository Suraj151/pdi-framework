/* The device's name on the local network
 *
 * This example prints the name the mDNS service answers to, <host>.local, once
 * the device has an address, and adds a service of the sketch's own to the ones
 * the device advertises : a TCP service of type _demo on port 7002. A computer
 * on the same network finds both without knowing the address :
 *   ping <host>.local
 *   avahi-browse -r _demo._tcp        (or dns-sd -B _demo._tcp)
 *
 * The services the framework serves itself, telnet, ssh and the portal, are
 * advertised already.
 */

#include <PdiStack.h>

#if defined(ENABLE_MDNS_SERVICE)

#include <service_provider/network/MdnsServiceProvider.h>

#define DEMO_SERVICE_PORT 7002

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
 * wait for an address, then say the name and add the sketch's service
 */
void advertise(){

	if( !__i_wifi.localIP().isSet() ){
		__task_scheduler.setTimeout( advertise, MILLISECOND_DURATION_1000, millis() );
		return;
	}
	pdiutil::string name = __mdns_service.getHostname();
	name += ".local at ";
	name += (pdiutil::string)__i_wifi.localIP();
	say( " mdns : ", name.c_str() );

	if( __mdns_service.addService( "_demo", "_tcp", DEMO_SERVICE_PORT ) ){
		say( " mdns : ", "advertising _demo._tcp on port 7002" );
	}else{
		say( " mdns : ", "could not add _demo._tcp, the service table is full" );
	}
}

#else
  #error "The mDNS service is disabled ( ENABLE_MDNS_SERVICE in devices/DeviceConfig.h of the framework library ). please enable it for this example"
#endif


void setup() {

	PdiStack.initialize();
	advertise();
}

void loop() {
	PdiStack.serve();
}
