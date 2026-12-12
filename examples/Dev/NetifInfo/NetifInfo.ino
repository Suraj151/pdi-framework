/* The network interfaces from the sketch
 *
 * This example walks the interfaces the device port registered, once a minute,
 * and prints for each its name, whether it is up, its addresses, the network
 * it joined and the signal, and the traffic counters where the port keeps
 * them. The same table is what ip and ifconfig show in the shell, and what
 * /sys/class/net holds.
 */

#include <PdiStack.h>

#if defined(ENABLE_NETWORK_SERVICE)

#include <interface/pdi/impl/modules/netif/NetifRegistry.h>

#define NETIF_EVERY_MS (60 * MILLISECOND_DURATION_1000)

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
 * one line per interface, and one more with its counters when it has them
 */
void show_interfaces(){

	for( uint8_t i = 0; i < __netif_registry.count(); i++ ){
		iNetifInterface *netif = __netif_registry.at( i );
		netif_info_t info;
		if( nullptr == netif || !netif->getInfo( info ) ){
			continue;
		}
		pdiutil::string line = netif->name();
		line += info.m_up ? " up, " : " down, ";
		line += (pdiutil::string)info.m_ip;
		line += " mask ";
		line += (pdiutil::string)info.m_netmask;
		line += " gw ";
		line += (pdiutil::string)info.m_gateway;
		if( !info.m_ssid.empty() ){
			line += ", ";
			line += info.m_ssid;
			line += " at ";
			line += pdiutil::to_string( info.m_rssi );
			line += " dBm";
		}
		say( " netif : ", line.c_str() );

		netif_counters_t counters;
		if( netif->getCounters( counters ) ){
			line = netif->name();
			line += " received ";
			line += pdiutil::to_string( (int32_t)counters.m_rx_packets );
			line += " packets, sent ";
			line += pdiutil::to_string( (int32_t)counters.m_tx_packets );
			say( " netif : ", line.c_str() );
		}
	}
}

/**
 * wait for an address so the first listing has one, then list once a minute
 */
void first_listing(){

	if( !__i_wifi.localIP().isSet() ){
		__task_scheduler.setTimeout( first_listing, MILLISECOND_DURATION_1000, millis() );
		return;
	}
	show_interfaces();
	__task_scheduler.setInterval( show_interfaces, NETIF_EVERY_MS, millis() );
}

#else
  #error "Network service is disabled ( in devices/DeviceConfig.h of framework library ). please enable it for this example"
#endif


void setup() {

	PdiStack.initialize();
	first_listing();
}

void loop() {
	PdiStack.serve();
}
