/* Threads, a mutex, a semaphore and a message queue through the POSIX API
 *
 * This example starts three threads with pdi_pthread_create : two add to one
 * counter under a mutex, and a third waits on a semaphore, then sends lines
 * over a message queue that the loop reads as they come. The loop never waits,
 * so it asks pdi_pthread_join and pdi_mq_receive again on its next pass until
 * they answer; inside a thread the same calls wait.
 *
 * Each thread shows in ps while it runs.
 *
 * Threads need contextual execution, which the POSIX layer turns on where the
 * device port supports it.
 */

#include <PdiStack.h>

#if defined(ENABLE_POSIX_API) && defined(ENABLE_CONTEXTUAL_EXECUTION)

#include <posix/pdi_posix.h>

#define ADDS_PER_THREAD 50
#define QUEUE_NAME      "/demo"
#define QUEUE_LINES     3

pdi_pthread_mutex_t g_lock = PDI_PTHREAD_MUTEX_INITIALIZER;
pdi_sem_t g_go;
uint32_t g_counter = 0;
pdi_pthread_t g_adders[2];
pdi_pthread_t g_sender;
pdi_mqd_t g_queue = (pdi_mqd_t)-1;
bool g_joined = false;
int g_received = 0;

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
 * add to the shared counter under the mutex, giving the loop its turn between adds
 */
void *adder( void *_arg ){

	for( int i = 0; i < ADDS_PER_THREAD; i++ ){
		pdi_pthread_mutex_lock( &g_lock );
		g_counter++;
		pdi_pthread_mutex_unlock( &g_lock );
		pdi_usleep( 1000 );
	}
	return nullptr;
}

/**
 * wait for the go signal, then send the lines over the queue
 */
void *sender( void *_arg ){

	pdi_sem_wait( &g_go );
	pdi_mqd_t queue = pdi_mq_open( QUEUE_NAME, O_WRONLY );
	for( int i = 0; i < QUEUE_LINES; i++ ){
		pdiutil::string line = "line ";
		line += pdiutil::to_string( (int32_t)(i + 1) );
		pdi_mq_send( queue, line.c_str(), line.size() + 1, 0 );
		pdi_usleep( 100000 );
	}
	pdi_mq_close( queue );
	return nullptr;
}

/**
 * read what the sender queued and, once the adders ended, report the counter
 */
void check_threads(){

	if( !g_joined ){
		bool both = true;
		for( int i = 0; i < 2; i++ ){
			if( nullptr != g_adders[i] && 0 == pdi_pthread_join( g_adders[i], nullptr ) ){
				g_adders[i] = nullptr;
			}
			both = both && ( nullptr == g_adders[i] );
		}
		if( both ){
			g_joined = true;
			pdiutil::string total = pdiutil::to_string( (int32_t)g_counter );
			total += ( 2 * ADDS_PER_THREAD == g_counter ) ? " as expected" : " NOT as expected";
			say( "posix counter : ", total.c_str() );
			pdi_sem_post( &g_go );
		}
	}

	char line[32];
	while( g_received < QUEUE_LINES && pdi_mq_receive( g_queue, line, sizeof(line), nullptr ) > 0 ){
		say( "posix queue   : ", line );
		if( ++g_received == QUEUE_LINES ){
			pdi_pthread_join( g_sender, nullptr );
			pdi_mq_close( g_queue );
			pdi_mq_unlink( QUEUE_NAME );
			say( "posix threads : ", "done" );
		}
	}
}

#else
  #error "The POSIX layer or contextual execution is off. Define ENABLE_POSIX_API ( in the device port's device_config.h or on the build line ), on a device port that supports contextual execution, for this example"
#endif


void setup() {

	PdiStack.initialize();

	pdi_sem_init( &g_go, 0, 0 );
	struct pdi_mq_attr attr = { 0, 4, 32, 0 };
	g_queue = pdi_mq_open( QUEUE_NAME, O_CREAT | O_RDONLY | O_NONBLOCK, 0600, &attr );

	pdi_pthread_create( &g_adders[0], nullptr, adder, nullptr );
	pdi_pthread_create( &g_adders[1], nullptr, adder, nullptr );
	pdi_pthread_create( &g_sender, nullptr, sender, nullptr );
}

void loop() {
	PdiStack.serve();
	check_threads();
}
