/* A producer and a consumer sharing a ring buffer through the POSIX API
 *
 * This example keeps a small ring of readings guarded by a mutex, with two
 * condition variables : the producer thread waits on "not full" before it adds
 * a reading, the consumer thread waits on "not empty" before it takes one, and
 * each signals the other. The producer's readings are the free heap, taken
 * every 200 ms; the consumer prints a running average every eight readings.
 * Both threads stop after PRODUCE_COUNT readings, and the loop joins them.
 */

#include <PdiStack.h>

#if defined(ENABLE_POSIX_API) && defined(ENABLE_CONTEXTUAL_EXECUTION)

#include <posix/pdi_posix.h>

#define RING_SIZE     4
#define PRODUCE_COUNT 32

pdi_pthread_mutex_t g_lock = PDI_PTHREAD_MUTEX_INITIALIZER;
pdi_pthread_cond_t g_not_full = PDI_PTHREAD_COND_INITIALIZER;
pdi_pthread_cond_t g_not_empty = PDI_PTHREAD_COND_INITIALIZER;
uint32_t g_ring[ RING_SIZE ];
int g_head = 0;
int g_count = 0;
pdi_pthread_t g_producer;
pdi_pthread_t g_consumer;
bool g_done = false;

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
 * add one reading to the ring every 200 ms, waiting while the ring is full
 */
void *producer( void *_arg ){

	for( int i = 0; i < PRODUCE_COUNT; i++ ){
		uint32_t reading = (uint32_t)__i_dvc_ctrl.get_free_heap();
		pdi_pthread_mutex_lock( &g_lock );
		while( RING_SIZE == g_count ){
			pdi_pthread_cond_wait( &g_not_full, &g_lock );
		}
		g_ring[ ( g_head + g_count ) % RING_SIZE ] = reading;
		g_count++;
		pdi_pthread_cond_signal( &g_not_empty );
		pdi_pthread_mutex_unlock( &g_lock );
		pdi_usleep( 200000 );
	}
	return nullptr;
}

/**
 * take readings as they come and print the average of every eight
 */
void *consumer( void *_arg ){

	uint32_t sum = 0;
	for( int i = 1; i <= PRODUCE_COUNT; i++ ){
		pdi_pthread_mutex_lock( &g_lock );
		while( 0 == g_count ){
			pdi_pthread_cond_wait( &g_not_empty, &g_lock );
		}
		uint32_t reading = g_ring[ g_head ];
		g_head = ( g_head + 1 ) % RING_SIZE;
		g_count--;
		pdi_pthread_cond_signal( &g_not_full );
		pdi_pthread_mutex_unlock( &g_lock );

		sum += reading;
		if( 0 == i % 8 ){
			pdiutil::string line = "average free heap ";
			line += pdiutil::to_string( (int32_t)( sum / 8 ) );
			say( "posix average : ", line.c_str() );
			sum = 0;
		}
	}
	return nullptr;
}

/**
 * join both threads once they have ended
 */
void check_done(){

	if( g_done ){
		return;
	}
	if( nullptr != g_producer && 0 == pdi_pthread_join( g_producer, nullptr ) ){
		g_producer = nullptr;
	}
	if( nullptr != g_consumer && 0 == pdi_pthread_join( g_consumer, nullptr ) ){
		g_consumer = nullptr;
	}
	if( nullptr == g_producer && nullptr == g_consumer ){
		g_done = true;
		say( "posix ring    : ", "done" );
	}
}

#else
  #error "This example needs the POSIX layer ( ENABLE_POSIX_API ) on a device port with contextual execution"
#endif


void setup() {

	PdiStack.initialize();
	pdi_pthread_create( &g_producer, nullptr, producer, nullptr );
	pdi_pthread_create( &g_consumer, nullptr, consumer, nullptr );
}

void loop() {
	PdiStack.serve();
	check_done();
}
