/* Serving several clients from the loop with pdi_poll
 *
 * This example runs a line server on port 7001 without any thread : the
 * listening socket and every client socket are put in one pdi_pollfd table,
 * and on each pass of the loop pdi_poll, with a timeout of 0, says which of
 * them have something to read. A new connection is accepted, a line from a
 * client is answered with its length, and a client that closes is dropped.
 * The loop never waits, so the shell and the portal keep serving meanwhile.
 *
 * Try it from two terminals at once :
 *   nc <device ip> 7001
 */

#include <PdiStack.h>

#if defined(ENABLE_POSIX_API) && defined(ENABLE_NETWORK_SERVICE)

#include <posix/pdi_posix.h>

#define POLL_PORT    7001
#define POLL_CLIENTS 3

struct pdi_pollfd g_fds[ 1 + POLL_CLIENTS ];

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
 * open the listening socket as the table's first entry, the client slots empty
 */
bool open_listener(){

	for( int i = 0; i <= POLL_CLIENTS; i++ ){
		g_fds[i].fd = -1;
		g_fds[i].events = PDI_POLLIN;
		g_fds[i].revents = 0;
	}
	int fd = pdi_socket( PDI_AF_INET, PDI_SOCK_STREAM, 0 );
	struct pdi_sockaddr_in addr;
	memset( &addr, 0, sizeof(addr) );
	addr.sin_family = PDI_AF_INET;
	addr.sin_port = pdi_htons( POLL_PORT );
	addr.sin_addr.s_addr = PDI_INADDR_ANY;
	if( fd < 0 || pdi_bind( fd, (struct pdi_sockaddr *)&addr, sizeof(addr) ) < 0 || pdi_listen( fd, POLL_CLIENTS ) < 0 ){
		say( "posix poll    : ", pdi_strerror( pdi_errno ) );
		if( fd >= 0 ) pdi_close( fd );
		return false;
	}
	g_fds[0].fd = fd;
	say( "posix poll    : ", "listening on port 7001" );
	return true;
}

/**
 * take a waiting connection into a free slot, or close it when all are taken
 */
void take_client(){

	int client = pdi_accept( g_fds[0].fd, nullptr, nullptr );
	if( client < 0 ){
		return;
	}
	for( int i = 1; i <= POLL_CLIENTS; i++ ){
		if( g_fds[i].fd < 0 ){
			g_fds[i].fd = client;
			say( "posix poll    : ", "client connected" );
			return;
		}
	}
	const char busy[] = "busy, try later\n";
	pdi_send( client, busy, sizeof(busy) - 1, 0 );
	pdi_close( client );
}

/**
 * answer what a client sent with its length, or drop the client once it closed
 */
void serve_client( int _slot ){

	char buf[128];
	pdi_ssize_t got = pdi_recv( g_fds[_slot].fd, buf, sizeof(buf), 0 );
	if( got <= 0 ){
		pdi_close( g_fds[_slot].fd );
		g_fds[_slot].fd = -1;
		say( "posix poll    : ", "client closed" );
		return;
	}
	pdiutil::string reply = "got ";
	reply += pdiutil::to_string( (int32_t)got );
	reply += " bytes\n";
	pdi_send( g_fds[_slot].fd, reply.c_str(), reply.size(), 0 );
}

/**
 * one pass : ask which sockets are ready and serve each of them once
 */
void poll_pass(){

	if( g_fds[0].fd < 0 || pdi_poll( g_fds, 1 + POLL_CLIENTS, 0 ) <= 0 ){
		return;
	}
	if( g_fds[0].revents & PDI_POLLIN ){
		take_client();
	}
	for( int i = 1; i <= POLL_CLIENTS; i++ ){
		if( g_fds[i].fd >= 0 && ( g_fds[i].revents & ( PDI_POLLIN | PDI_POLLHUP ) ) ){
			serve_client( i );
		}
	}
}

#else
  #error "This example needs the POSIX layer ( ENABLE_POSIX_API ) and the network service"
#endif


void setup() {

	PdiStack.initialize();
	open_listener();
}

void loop() {
	PdiStack.serve();
	poll_pass();
}
