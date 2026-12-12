/* Users from the sketch
 *
 * This example adds a user the way useradd does : the next free uid, a group
 * of the same number, a home directory under /home, and a hashed password in
 * the user store. It then looks the user up by name and by uid, checks the
 * password, and prints the owner and group names of the home directory.
 *
 * Log in as the user afterwards over telnet, ssh or the portal; root can
 * remove it with userdel. Pick your own password : the one below is only a
 * placeholder for the example.
 */

#include <PdiStack.h>

#if defined(ENABLE_AUTH_SERVICE) && defined(ENABLE_STORAGE_SERVICE)

#include <service_provider/user/UserStoreService.h>

#define DEMO_USER     "demo"
#define DEMO_PASSWORD "Change.Me-2026"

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
 * add the user with its home, unless it is there already
 */
void add_user(){

	user_record_t record;
	if( __user_store_service.findUserByName( DEMO_USER, record ) ){
		say( " users : ", DEMO_USER " is there already" );
		return;
	}
	user_record_t probe;
	uint16_t uid = USER_STORE_ROOT_UID + 1;
	while( __user_store_service.findUserByUid( uid, probe ) ){
		uid++;
	}
	record.m_uid = uid;
	record.m_gid = uid;
	record.m_username = DEMO_USER;
	UserStoreService::homePath( DEMO_USER, record.m_home );
	record.m_shell = CHARPTR_WRAP( USER_STORE_DEFAULT_SHELL );
	if( !__user_store_service.addUser( record, DEMO_PASSWORD ) ){
		say( " users : ", "could not add " DEMO_USER );
		return;
	}
	__user_store_service.makeHome( record );
	say( " users : ", "added " DEMO_USER );
}

/**
 * look the user up both ways, check its password and name its home's owner
 */
void show_user(){

	user_record_t byname;
	if( !__user_store_service.findUserByName( DEMO_USER, byname ) ){
		say( " users : ", DEMO_USER " is not there" );
		return;
	}
	user_record_t byuid;
	bool same = __user_store_service.findUserByUid( byname.m_uid, byuid ) && byuid.m_username == byname.m_username;
	pdiutil::string line = DEMO_USER " has uid ";
	line += pdiutil::to_string( (int32_t)byname.m_uid );
	line += same ? ", found by uid too" : ", NOT found by uid";
	say( " users : ", line.c_str() );

	say( " users : ", __user_store_service.verifyPassword( DEMO_USER, DEMO_PASSWORD ) ? "password accepted" : "password NOT accepted" );
	say( " users : ", __user_store_service.verifyPassword( DEMO_USER, "wrong" ) ? "a wrong password was accepted" : "a wrong password is refused" );

	pdiutil::string owner;
	pdiutil::string group;
	__user_store_service.resolveOwnerNames( byname.m_uid, byname.m_gid, owner, group );
	line = "home ";
	line += byname.m_home;
	line += " belongs to ";
	line += owner;
	line += ":";
	line += group;
	say( " users : ", line.c_str() );
}

#else
  #error "This example needs the auth service ( ENABLE_AUTH_SERVICE ) and the storage service"
#endif


void setup() {

	PdiStack.initialize();
	add_user();
	show_user();
}

void loop() {
	PdiStack.serve();
}
