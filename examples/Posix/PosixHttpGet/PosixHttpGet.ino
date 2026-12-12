/* An HTTP request by hand through the POSIX API
 *
 * This example looks a host name up with pdi_getaddrinfo, connects to it with
 * pdi_connect, sends a plain HTTP GET with pdi_send and reads the answer with
 * pdi_recv, printing the status line and the number of bytes that came. It runs
 * on a thread of its own, where connecting and reading wait, once the device
 * has joined a network.
 *
 * Set HTTP_HOST and HTTP_PATH to a plain HTTP server you can reach; a name in
 * /etc/hosts or a dotted address works as well as one found through DNS.
 */

#include <PdiStack.h>

#if defined(ENABLE_POSIX_API) && defined(ENABLE_NETWORK_SERVICE) && defined(ENABLE_CONTEXTUAL_EXECUTION)

#include <posix/pdi_posix.h>

#define HTTP_HOST "example.com"
#define HTTP_PORT "80"
#define HTTP_PATH "/"

pdi_pthread_t g_fetcher;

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
 * connect to the first address the name gives, or answer -1
 */
int connect_to( const char *_host, const char *_port ){

	struct pdi_addrinfo hints;
	memset( &hints, 0, sizeof(hints) );
	hints.ai_family = PDI_AF_INET;
	hints.ai_socktype = PDI_SOCK_STREAM;
	struct pdi_addrinfo *found = nullptr;
	int err = pdi_getaddrinfo( _host, _port, &hints, &found );
	if( 0 != err ){
		say( "posix http    : ", pdi_gai_strerror( err ) );
		return -1;
	}
	int fd = pdi_socket( PDI_AF_INET, PDI_SOCK_STREAM, 0 );
	if( fd >= 0 && pdi_connect( fd, found->ai_addr, found->ai_addrlen ) < 0 ){
		say( "posix http    : ", pdi_strerror( pdi_errno ) );
		pdi_close( fd );
		fd = -1;
	}
	pdi_freeaddrinfo( found );
	return fd;
}

/**
 * wait for the network, send the request and read the whole answer
 */
void *fetch( void *_arg ){

	while( !__i_wifi.localIP().isSet() ){
		pdi_sleep( 1 );
	}
	int fd = connect_to( HTTP_HOST, HTTP_PORT );
	if( fd < 0 ){
		return nullptr;
	}
	pdiutil::string request = "GET " HTTP_PATH " HTTP/1.0\r\nHost: " HTTP_HOST "\r\nConnection: close\r\n\r\n";
	pdi_send( fd, request.c_str(), request.size(), 0 );

	char buf[256];
	pdiutil::string status;
	uint32_t total = 0;
	pdi_ssize_t got = 0;
	while( ( got = pdi_recv( fd, buf, sizeof(buf), 0 ) ) > 0 ){
		if( status.empty() ){
			status.append( buf, (size_t)got );
			pdiutil::string::size_type end = status.find( '\r' );
			status = status.substr( 0, ( pdiutil::string::npos == end ) ? status.size() : end );
		}
		total += (uint32_t)got;
	}
	pdi_close( fd );

	say( "posix http    : ", status.c_str() );
	pdiutil::string size = pdiutil::to_string( (int32_t)total );
	size += " bytes in all";
	say( "posix http    : ", size.c_str() );
	return nullptr;
}

#else
  #error "This example needs the POSIX layer ( ENABLE_POSIX_API ), the network service and contextual execution"
#endif


void setup() {

	PdiStack.initialize();
	pdi_pthread_create( &g_fetcher, nullptr, fetch, nullptr );
}

void loop() {
	PdiStack.serve();
}
