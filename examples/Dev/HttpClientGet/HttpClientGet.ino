/* An HTTP GET from the sketch
 *
 * This example asks a web server for a page with the framework's HTTP client
 * once the device has joined a network. GetAsync returns at once; the request
 * runs on a background task where the device port has one, and the callback
 * gets the client back on the loop once the answer is in, with its status code
 * and body.
 *
 * Set HTTP_URL to a plain HTTP address you can reach. The client keeps at most
 * HTTP_MAX_BODY bytes of the body; a larger page is cut there.
 */

#include <PdiStack.h>

#if defined(ENABLE_HTTP_CLIENT)

#include <transports/http/HTTPClient.h>

#define HTTP_URL      "http://example.com/"
#define HTTP_MAX_BODY 1024

Http_Client g_http;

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
 * print the status code and the size of the body that came back
 */
void on_answer( void *_client ){

	Http_Client *client = reinterpret_cast<Http_Client *>( _client );
	pdiutil::string line = "status ";
	line += pdiutil::to_string( (int32_t)client->GetRespStatusCode() );
	char *body = nullptr;
	int16_t length = 0;
	client->GetResponse( body, length );
	line += ", ";
	line += pdiutil::to_string( (int32_t)length );
	line += " bytes of body";
	say( " http get : ", line.c_str() );
	client->End();
}

/**
 * wait for an address, then send the request
 */
void start_request(){

	if( !__i_wifi.localIP().isSet() ){
		__task_scheduler.setTimeout( start_request, 1000, millis() );
		return;
	}
	g_http.SetClient( __i_instance.getNewTcpClientInstance() );
	g_http.SetMaxRespBufferSize( HTTP_MAX_BODY );
	if( !g_http.Begin() ){
		say( " http get : ", "could not begin" );
		return;
	}
	say( " http get : ", "asking " HTTP_URL );
	g_http.GetAsync( HTTP_URL, on_answer );
}

#else
  #error "The HTTP client is disabled ( ENABLE_HTTP_CLIENT in devices/DeviceConfig.h of the framework library ). please enable it for this example"
#endif


void setup() {

	PdiStack.initialize();
	start_request();
}

void loop() {
	PdiStack.serve();
}
