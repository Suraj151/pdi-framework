/************************ WiFi Recovery Tests *********************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

How the station recovers from a lost or unreachable network, and when it gives
up and restarts the device.

Author          : Suraj I.
created Date    : 2nd Nov 2026
******************************************************************************/

#include <MountedStack.h>
#include <interface/pdi.h>
#include <service_provider/network/WiFiServiceProvider.h>
#include <service_provider/network/MdnsServiceProvider.h>
#include <pditest.h>

/**
 * The service brought up once on a radio the test drives, with the clock
 * detached so minutes of outage pass in a loop.
 */
static void wifiUp()
{
    static bool up = false;
    if (!up)
    {
        up = true;
        __wifi_service.startService(&__i_wifi);
    }
    __i_dvc_ctrl.useVirtualClock(true);
    __i_dvc_ctrl.clearControlCounters();
}

/**
 * Runs the connectivity check every five seconds for the given span.
 */
static void outageFor(uint32_t seconds)
{
    for (uint32_t s = 0; s < seconds; s += 5)
    {
        __i_dvc_ctrl.advanceVirtualClock(5ULL * 1000000ULL);
        __wifi_service.handleWiFiConnectivity();
    }
}

TEST(wifirecovery, a_station_that_never_joined_keeps_retrying_and_never_restarts_the_device)
{
    wifiUp();
    __status_wifi.wifi_joined_since_boot = false;
    __i_wifi.setAssociationAllowed(false);
    __i_wifi.dropConnection();
    __i_wifi.clearCounters();

    outageFor(600);

    ASSERT_EQ(__i_dvc_ctrl.getResetCount(), 0u);
    ASSERT_TRUE(__i_wifi.getBeginCount() > 0u);
    __i_dvc_ctrl.useVirtualClock(false);
}

TEST(wifirecovery, a_station_that_joined_and_then_lost_its_network_restarts_the_device_after_five_minutes)
{
    wifiUp();
    __i_wifi.setAssociationAllowed(true);
    __i_wifi.setStationIp(ipaddress_t(10, 0, 0, 7));
    char ssid[] = "pdiStack";
    __i_wifi.begin(ssid);
    __wifi_service.handleWiFiConnectivity();
    ASSERT_TRUE(__status_wifi.wifi_joined_since_boot);

    __i_wifi.setAssociationAllowed(false);
    __i_wifi.dropConnection();
    outageFor(240);
    ASSERT_EQ(__i_dvc_ctrl.getResetCount(), 0u);

    outageFor(120);
    ASSERT_TRUE(__i_dvc_ctrl.getResetCount() > 0u);
    __i_dvc_ctrl.useVirtualClock(false);
}

#ifdef ENABLE_SYSLOG_SERVICE

namespace
{
    uint16_t s_lost_lines = 0;
    uint16_t s_back_lines = 0;
    uint16_t s_restart_lines = 0;
    uint16_t s_wifi_lines = 0;
    logger_type_t s_restart_level = INFO_LOG;

    /** Sorts the syslog lines the station writes about its network. */
    void countWifiLines(logger_type_t level, const char *line, uint16_t len)
    {
        pdiutil::string text(line, len);
        if (pdiutil::string::npos == text.find("WiFi")) return;
        s_wifi_lines++;
        if (pdiutil::string::npos != text.find("lost")) s_lost_lines++;
        if (pdiutil::string::npos != text.find("back after")) s_back_lines++;
        if (pdiutil::string::npos != text.find("restarting")) {
            s_restart_lines++;
            s_restart_level = level;
        }
    }

    /** Joins the test network and lets the service see the station up. */
    void joinNetwork()
    {
        __i_wifi.setAssociationAllowed(true);
        __i_wifi.setStationIp(ipaddress_t(10, 0, 0, 7));
        char ssid[] = "pdiStack";
        __i_wifi.begin(ssid);
        __wifi_service.handleWiFiConnectivity();
    }

    /** Clears the counters and routes the syslog to them. */
    void watchSyslog()
    {
        s_lost_lines = s_back_lines = s_restart_lines = s_wifi_lines = 0;
        s_restart_level = INFO_LOG;
        __log_manager.setSyslogSink(&countWifiLines);
    }
}

TEST(wifirecovery, a_lost_network_and_its_return_each_leave_one_syslog_line)
{
    wifiUp();
    joinNetwork();
    watchSyslog();

    __i_wifi.setAssociationAllowed(false);
    __i_wifi.dropConnection();
    outageFor(60);
    uint16_t lostWhileDown = s_lost_lines;
    uint16_t linesWhileDown = s_wifi_lines;

    joinNetwork();
    __wifi_service.handleWiFiConnectivity();
    uint16_t back = s_back_lines;

    __log_manager.setSyslogSink(nullptr);
    __i_dvc_ctrl.useVirtualClock(false);

    ASSERT_EQ(lostWhileDown, (uint16_t)1);
    ASSERT_EQ(linesWhileDown, (uint16_t)1);
    ASSERT_EQ(back, (uint16_t)1);
}

TEST(wifirecovery, a_restart_for_want_of_a_network_is_in_the_syslog_before_it_happens)
{
    wifiUp();
    joinNetwork();
    watchSyslog();

    __i_wifi.setAssociationAllowed(false);
    __i_wifi.dropConnection();
    uint32_t resetsBefore = __i_dvc_ctrl.getResetCount();
    outageFor(360);
    uint32_t resets = __i_dvc_ctrl.getResetCount() - resetsBefore;
    uint16_t restartLines = s_restart_lines;
    logger_type_t level = s_restart_level;

    __log_manager.setSyslogSink(nullptr);
    joinNetwork();
    __i_dvc_ctrl.useVirtualClock(false);

    ASSERT_TRUE(resets > 0u);
    ASSERT_EQ(restartLines, (uint16_t)resets);
    ASSERT_EQ((int)level, (int)ERROR_LOG);
}

TEST(wifirecovery, a_station_that_never_joined_writes_no_lost_line)
{
    wifiUp();
    __status_wifi.wifi_joined_since_boot = false;
    __status_wifi.wifi_connected = false;
    watchSyslog();

    __i_wifi.setAssociationAllowed(false);
    __i_wifi.dropConnection();
    outageFor(60);
    uint16_t lines = s_wifi_lines;

    __log_manager.setSyslogSink(nullptr);
    joinNetwork();
    __i_dvc_ctrl.useVirtualClock(false);

    ASSERT_EQ(lines, (uint16_t)0);
}


TEST(wifirecovery, restarting_wifi_and_mdns_many_times_holds_no_extra_event_listeners)
{
    wifiUp();

    for (int i = 0; i < 40; i++)
    {
        __wifi_service.stopService();
        __wifi_service.startService(&__i_wifi);
#ifdef ENABLE_MDNS_SERVICE
        __mdns_service.stopService();
        __mdns_service.startService(nullptr);
#endif
    }

    int16_t id = __utl_event.add_event_listener(EVENT_TIME_MINUTE, [](void *) {});
    ASSERT_TRUE(EVENT_LISTENER_ID_INVALID != id);
    __utl_event.remove_event_listener(id);
    __i_dvc_ctrl.useVirtualClock(false);
}

#endif

/**
 * Stores the two interface gates and restarts the service on them, the way
 * `net` applies a change.
 */
static void storeGates(bool sta, bool ap)
{
    pditest::mountedDb();
    wifi_config_table table;
    __database_service.get_wifi_config_table(&table);
    table.sta_enable = sta;
    table.ap_enable = ap;
    __database_service.set_wifi_config_table(&table);
    __wifi_service.restartService(&__i_wifi);
}

static bool accessPointUp()
{
    return 0 != ((int)__i_wifi.getMode() & MOCK_WIFI_AP);
}

/**
 * An outage long enough to reach the radio reset, with the scheduler run on the
 * same clock so the reset's delayed bring-up happens.
 */
static void outageThroughRadioReset(uint32_t seconds)
{
    __task_scheduler.setUtilityInterface(&__i_dvc_ctrl);
    __status_wifi.wifi_joined_since_boot = false;
    __i_wifi.setAssociationAllowed(false);
    __i_wifi.dropConnection();
    for (uint32_t s = 0; s < seconds; s += 5)
    {
        __i_dvc_ctrl.advanceVirtualClock(5ULL * 1000000ULL);
        __wifi_service.handleWiFiConnectivity();
        __i_dvc_ctrl.advanceVirtualClock(1000ULL * 1000ULL);
        for (int turn = 0; turn < 64; turn++)
        {
            __task_scheduler.handle_tasks();
        }
    }
}

TEST(wifirecovery, an_access_point_turned_off_stays_off_through_a_radio_reset)
{
    wifiUp();
    storeGates(true, false);
    ASSERT_FALSE(accessPointUp());

    outageThroughRadioReset(300);

    ASSERT_FALSE(accessPointUp());
    storeGates(true, false);
    __i_dvc_ctrl.useVirtualClock(false);
}

TEST(wifirecovery, an_access_point_turned_on_comes_back_after_a_radio_reset)
{
    wifiUp();
    storeGates(true, true);
    ASSERT_TRUE(accessPointUp());

    outageThroughRadioReset(300);

    ASSERT_TRUE(accessPointUp());
    storeGates(true, false);
    __i_dvc_ctrl.useVirtualClock(false);
}

/**
 * Keeps only the given stations, tried in the order given, every one of them in
 * range, and restarts the service on them joined to the first.
 */
static void keepStations(std::initializer_list<const char *> ssids, std::initializer_list<const char *> inrange)
{
    pditest::mountedDb();
    __task_scheduler.setUtilityInterface(&__i_dvc_ctrl);
    wifi_config_table table;
    __database_service.get_wifi_config_table(&table);
    for (uint8_t i = 0; i < WIFI_STA_MAX; i++)
    {
        table.putStation(i, "", 0, nullptr, 0, 0);
    }
    uint8_t slot = 0;
    for (const char *ssid : ssids)
    {
        table.putStation(slot, ssid, (uint16_t)strlen(ssid), "pw", 2, (uint8_t)(slot + 1));
        slot++;
    }
    table.sta_enable = true;
    table.ap_enable = false;
    __database_service.set_wifi_config_table(&table);

    __i_wifi.clearScanResults();
    for (const char *ssid : inrange)
    {
        __i_wifi.addScanResult(ssid, -50, 6);
    }
    __i_wifi.setJoinOnlyInRange(true);
    __i_wifi.setAssociationAllowed(true);
    __i_wifi.setStationIp(ipaddress_t(10, 0, 0, 7));
    __i_ping.clearScript();
    __i_ping.init_ping(&__i_wifi);
    __i_ping.setDefaultReachable(false);
    __status_wifi.last_internet_millis = __i_dvc_ctrl.millis_now();
    __wifi_service.restartService(&__i_wifi);
    __i_wifi.clearCounters();
}

static void leaveStations()
{
    __i_wifi.setJoinOnlyInRange(false);
    __i_wifi.clearScanResults();
    __i_wifi.setAssociationAllowed(true);
    __i_ping.clearScript();
    pditest::mountedDb();
    wifi_config_table table;
    __database_service.get_wifi_config_table(&table);
    table.clear();
    __database_service.set_wifi_config_table(&table);
    __wifi_service.restartService(&__i_wifi);
    __i_dvc_ctrl.useVirtualClock(false);
}

/**
 * Runs the link and internet checks every five seconds for the given span,
 * with the scheduler run in between, and whether the station mode stayed on.
 */
static bool runChecksFor(uint32_t seconds)
{
    bool stationAlwaysOn = true;
    for (uint32_t s = 0; s < seconds; s += 5)
    {
        __i_dvc_ctrl.advanceVirtualClock(5ULL * 1000000ULL);
        __wifi_service.handleWiFiConnectivity();
        __wifi_service.handleInternetConnectivity();
        for (int turn = 0; turn < 64; turn++)
        {
            __i_dvc_ctrl.advanceVirtualClock(20ULL * 1000ULL);
            __task_scheduler.handle_tasks();
        }
        stationAlwaysOn = stationAlwaysOn && (0 != ((int)__i_wifi.getMode() & MOCK_WIFI_STA));
    }
    return stationAlwaysOn;
}

TEST(wifirecovery, a_lost_link_joins_the_first_station_by_priority_in_range)
{
    __i_dvc_ctrl.useVirtualClock(true);
    keepStations({"alpha", "bravo", "charlie"}, {"alpha", "bravo", "charlie"});
    ASSERT_STREQ(__i_wifi.SSID().c_str(), "alpha");

    __i_wifi.clearScanResults();
    __i_wifi.addScanResult("charlie", -40, 6);
    __i_wifi.addScanResult("bravo", -70, 6);
    __i_wifi.dropConnection();
    runChecksFor(40);

    ASSERT_TRUE(__i_wifi.isConnected());
    ASSERT_STREQ(__i_wifi.SSID().c_str(), "bravo");
    leaveStations();
}

TEST(wifirecovery, with_no_station_in_range_the_next_by_priority_is_tried_in_turn)
{
    __i_dvc_ctrl.useVirtualClock(true);
    keepStations({"alpha", "bravo", "charlie"}, {"alpha", "bravo", "charlie"});

    __i_wifi.clearScanResults();
    __i_wifi.dropConnection();
    std::string tried;
    for (int i = 0; i < 12; i++)
    {
        runChecksFor(10);
        std::string now = __i_wifi.SSID().c_str();
        if (tried.empty() || tried.substr(tried.size() - now.size()) != now)
        {
            tried += now;
        }
    }

    ASSERT_FALSE(__i_wifi.isConnected());
    ASSERT_TRUE(std::string::npos != tried.find("bravo"));
    ASSERT_TRUE(std::string::npos != tried.find("charlie"));
    leaveStations();
}

TEST(wifirecovery, one_station_without_internet_keeps_its_network)
{
    __i_dvc_ctrl.useVirtualClock(true);
    keepStations({"alpha"}, {"alpha"});
    ASSERT_TRUE(__i_wifi.isConnected());

    bool stationOn = runChecksFor(300);

    ASSERT_TRUE(stationOn);
    ASSERT_TRUE(__i_wifi.isConnected());
    ASSERT_STREQ(__i_wifi.SSID().c_str(), "alpha");
    ASSERT_EQ(__i_wifi.getDisconnectCount(), 0u);
    leaveStations();
}

TEST(wifirecovery, without_internet_a_station_moves_to_another_in_range_without_turning_the_station_off)
{
    __i_dvc_ctrl.useVirtualClock(true);
    keepStations({"alpha", "bravo"}, {"alpha", "bravo"});
    ASSERT_STREQ(__i_wifi.SSID().c_str(), "alpha");

    bool stationOn = runChecksFor(90);

    ASSERT_TRUE(stationOn);
    ASSERT_TRUE(__i_wifi.isConnected());
    ASSERT_STREQ(__i_wifi.SSID().c_str(), "bravo");
    leaveStations();
}

TEST(wifirecovery, when_no_station_in_range_has_internet_it_settles_instead_of_switching_on)
{
    __i_dvc_ctrl.useVirtualClock(true);
    keepStations({"alpha", "bravo"}, {"alpha", "bravo"});

    runChecksFor(90);
    ASSERT_STREQ(__i_wifi.SSID().c_str(), "bravo");
    uint32_t afterSwitch = __i_wifi.getDisconnectCount();

    runChecksFor(400);

    ASSERT_TRUE(__i_wifi.isConnected());
    ASSERT_STREQ(__i_wifi.SSID().c_str(), "bravo");
    ASSERT_EQ(__i_wifi.getDisconnectCount(), afterSwitch);
    leaveStations();
}

TEST(wifirecovery, without_internet_a_station_out_of_range_is_not_switched_to)
{
    __i_dvc_ctrl.useVirtualClock(true);
    keepStations({"alpha", "bravo"}, {"alpha"});

    runChecksFor(200);

    ASSERT_TRUE(__i_wifi.isConnected());
    ASSERT_STREQ(__i_wifi.SSID().c_str(), "alpha");
    ASSERT_EQ(__i_wifi.getDisconnectCount(), 0u);
    leaveStations();
}
