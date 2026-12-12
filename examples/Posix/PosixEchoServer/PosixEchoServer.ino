/* A TCP echo server through the POSIX sockets API
 *
 * This example runs a small server on a thread of its own : pdi_socket,
 * pdi_bind and pdi_listen open port 7000, and for each connection pdi_accept
 * hands over a descriptor that pdi_recv and pdi_send echo on until the peer
 * closes. In a thread these calls wait; the loop keeps serving the shell,
 * the portal and every other service meanwhile.
 *
 * Try it from a computer on the same network :
 *   nc <device ip> 7000
 * and every line you type comes back.
 */

#include <PdiStack.h>

#if defined(ENABLE_POSIX_API) && defined(ENABLE_NETWORK_SERVICE) && defined(ENABLE_CONTEXTUAL_EXECUTION)

#include <posix/pdi_posix.h>

#define ECHO_PORT 7000

pdi_pthread_t g_server;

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
 * echo what one connection sends until it closes
 */
void echo_client( int _fd ){

	char buf[128];
	pdi_ssize_t got = 0;
	while( ( got = pdi_recv( _fd, buf, sizeof(buf), 0 ) ) > 0 ){
		pdi_send( _fd, buf, (size_t)got, 0 );
	}
	pdi_close( _fd );
}

/**
 * listen on the port and serve one connection at a time
 */
void *server( void *_arg ){

	int listener = pdi_socket( PDI_AF_INET, PDI_SOCK_STREAM, 0 );
	if( listener < 0 ){
		say( "posix echo    : ", pdi_strerror( pdi_errno ) );
		return nullptr;
	}
	struct pdi_sockaddr_in addr;
	memset( &addr, 0, sizeof(addr) );
	addr.sin_family = PDI_AF_INET;
	addr.sin_port = pdi_htons( ECHO_PORT );
	addr.sin_addr.s_addr = PDI_INADDR_ANY;
	if( pdi_bind( listener, (struct pdi_sockaddr *)&addr, sizeof(addr) ) < 0 || pdi_listen( listener, 2 ) < 0 ){
		say( "posix echo    : ", pdi_strerror( pdi_errno ) );
		pdi_close( listener );
		return nullptr;
	}
	say( "posix echo    : ", "listening on port 7000" );

	for( ;; ){
		int client = pdi_accept( listener, nullptr, nullptr );
		if( client >= 0 ){
			say( "posix echo    : ", "client connected" );
			echo_client( client );
			say( "posix echo    : ", "client closed" );
		}
	}
	return nullptr;
}

#else
  #error "This example needs the POSIX layer ( ENABLE_POSIX_API ), the network service and contextual execution"
#endif


void setup() {

	PdiStack.initialize();
	pdi_pthread_create( &g_server, nullptr, server, nullptr );
}

void loop() {
	PdiStack.serve();
}
