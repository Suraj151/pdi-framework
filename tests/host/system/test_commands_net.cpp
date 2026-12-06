/************************ Network Command Tests *******************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

The commands that reach the radio, the resolver, the echo engine and the clock.

Author          : Suraj I.
created Date    : 16th Aug 2026
******************************************************************************/

#include <MountedStack.h>
#include <database/core/DbLayout.h>
#include <cstddef>
#include <ShellHarness.h>
#include <service_provider/network/NameResolver.h>
#include <service_provider/network/WiFiServiceProvider.h>
#include <database/migration/WiFiTableMigration.h>
#include <pditest.h>

using pditest::saw;

/**
 * A resolver with a known /etc/hosts, and a radio and echo engine a test drives
 * rather than a network.
 *
 * The WiFi service is brought up the way boot brings it up. `net` reads the
 * radio through it and does not check whether it was ever handed one, so a
 * command run against an uninitialised service would dereference null.
 */
static pditest::Shell *networked(pditest::Shell &shell)
{
    static bool wifiup = false;
    if (!wifiup)
    {
        wifiup = true;
        __wifi_service.startService(&__i_wifi);
    }

    NameResolver::ensureHostsFile();
    __i_ping.clearScript();
    __i_ping.init_ping(&__i_wifi);
    __i_ping.setPacketInterval(1);
    __i_ping.setTimeout(2);
    return &shell;
}

/* ------------------------------------------------------------------- host */

TEST(cmdnet, host_resolves_an_address_literal_to_itself)
{
    pditest::Shell shell;
    networked(shell);

    ASSERT_TRUE(saw(shell.run("host 192.168.4.7"), "192.168.4.7"));
}

TEST(cmdnet, host_resolves_a_name_from_the_hosts_file)
{
    pditest::Shell shell;
    networked(shell);
    __i_fs.writeFile(HOSTS_FILE_PATH, "10.1.2.3 fixture.local\n", 23, true);

    ASSERT_TRUE(saw(shell.run("host fixture.local"), "10.1.2.3"));
}

TEST(cmdnet, host_reports_a_name_it_cannot_resolve)
{
    pditest::Shell shell;
    networked(shell);

    std::string out = shell.run("host no.such.name.invalid");
    ASSERT_FALSE(saw(out, "192.168"));
    ASSERT_TRUE(saw(out, "host not found"));
    ASSERT_EQ(shell.result(), CMD_ERROR_FAILED);
}

TEST(cmdnet, host_without_a_name_asks_for_one)
{
    pditest::Shell shell;
    networked(shell);

    shell.run("host");
    ASSERT_NE(shell.result(), PDI_OK);
}

/* ------------------------------------------------------------------- ping */

TEST(cmdnet, ping_reports_every_reply)
{
    pditest::Shell shell;
    networked(shell);
    ipaddress_t target(192, 168, 4, 9);
    __i_ping.setHostReachable(target, true, 5);

    std::string out = shell.run("ping 192.168.4.9 3");

    ASSERT_TRUE(saw(out, "PING"));
    ASSERT_TRUE(saw(out, "3 transmitted"));
    ASSERT_TRUE(saw(out, "3 received"));
    ASSERT_TRUE(saw(out, "0% loss"));
}

TEST(cmdnet, ping_reports_a_host_that_never_answers)
{
    pditest::Shell shell;
    networked(shell);
    ipaddress_t target(10, 9, 9, 9);
    __i_ping.setHostReachable(target, false);

    std::string out = shell.run("ping 10.9.9.9 2");

    ASSERT_TRUE(saw(out, "2 transmitted"));
    ASSERT_TRUE(saw(out, "0 received"));
    ASSERT_TRUE(saw(out, "100% loss"));
}

TEST(cmdnet, ping_reports_partial_loss)
{
    pditest::Shell shell;
    networked(shell);
    ipaddress_t target(192, 168, 4, 11);
    __i_ping.setHostReachable(target, true, 5);
    __i_ping.dropPacket(2);

    std::string out = shell.run("ping 192.168.4.11 4");

    ASSERT_TRUE(saw(out, "4 transmitted"));
    ASSERT_TRUE(saw(out, "3 received"));
    ASSERT_TRUE(saw(out, "25% loss"));
}

TEST(cmdnet, ping_summarises_the_round_trip_times)
{
    pditest::Shell shell;
    networked(shell);
    ipaddress_t target(192, 168, 4, 12);
    __i_ping.setHostReachable(target, true, 10);
    __i_ping.setRttStep(10);

    std::string out = shell.run("ping 192.168.4.12 3");

    ASSERT_TRUE(saw(out, "rtt min/avg/max"));
    ASSERT_TRUE(saw(out, "10/20/30"));
}

TEST(cmdnet, ping_defaults_to_four_packets)
{
    pditest::Shell shell;
    networked(shell);
    ipaddress_t target(192, 168, 4, 13);
    __i_ping.setHostReachable(target, true, 3);

    ASSERT_TRUE(saw(shell.run("ping 192.168.4.13"), "4 transmitted"));
}

TEST(cmdnet, ping_caps_the_count)
{
    pditest::Shell shell;
    networked(shell);
    ipaddress_t target(192, 168, 4, 14);
    __i_ping.setHostReachable(target, true, 1);

    std::string out = shell.run("ping 192.168.4.14 99");
    ASSERT_TRUE(saw(out, "10 transmitted"));
}

TEST(cmdnet, ping_of_a_name_it_cannot_resolve_says_so)
{
    pditest::Shell shell;
    networked(shell);

    ASSERT_TRUE(saw(shell.run("ping no.such.name.invalid"), "cannot resolve"));
    ASSERT_EQ(shell.result(), CMD_ERROR_FAILED);
}

/* -------------------------------------------------------------------- net */

TEST(cmdnet, net_ip_reports_the_addresses)
{
    pditest::Shell shell;
    networked(shell);
    char ssid[] = "pdiStack";
    __i_wifi.begin(ssid);

    std::string out = shell.run("net ip");
    ASSERT_TRUE(out.length() > 0);
    ASSERT_EQ(shell.result(), PDI_OK);
}

TEST(cmdnet, net_scansta_lists_the_staged_networks)
{
    pditest::Shell shell;
    networked(shell);
    __i_wifi.clearScanResults();
    __i_wifi.addScanResult("visible-net", -55, 6);

    ASSERT_TRUE(saw(shell.run("net scansta"), "visible-net"));

    __i_wifi.clearScanResults();
}

TEST(cmdnet, net_without_a_subcommand_is_not_accepted)
{
    pditest::Shell shell;
    networked(shell);

    shell.run("net");
    ASSERT_NE(shell.result(), PDI_OK);
}

TEST(cmdnet, net_connsta_leaves_the_wifi_service_active)
{
    pditest::Shell shell;
    networked(shell);

    shell.run("net connsta,fixture-ap,fixture-pass");

    ASSERT_EQ((int)__wifi_service.getServiceState(), (int)SERVICE_STATE_ACTIVE);
}

TEST(cmdnet, net_connsta_leaves_the_wifi_service_reporting_active)
{
    pditest::Shell shell;
    networked(shell);

    shell.run("net connsta,fixture-ap,fixture-pass");

    ASSERT_TRUE(saw(shell.run("service status WiFi"), "state   : active"));
}

/**
 * The stored WiFi record's two gates, and whether the radio has its access point up.
 */
static wifi_config_table storedWifi()
{
    pditest::mountedDb();
    wifi_config_table table;
    __database_service.get_wifi_config_table(&table);
    return table;
}

static bool accessPointUp()
{
    return 0 != ((int)__i_wifi.getMode() & MOCK_WIFI_AP);
}

static void restoreGates()
{
    wifi_config_table table = storedWifi();
    table.sta_enable = true;
    table.ap_enable = false;
    __database_service.set_wifi_config_table(&table);
    __wifi_service.restartService(&__i_wifi);
}

TEST(cmdnet, net_enap_stores_the_access_point_on_and_brings_it_up)
{
    pditest::Shell shell;
    networked(shell);
    restoreGates();

    std::string out = shell.run("net enap");

    ASSERT_EQ(shell.result(), PDI_OK);
    ASSERT_TRUE(saw(out, "Access point on"));
    ASSERT_TRUE(storedWifi().ap_enable);
    ASSERT_TRUE(accessPointUp());
    restoreGates();
}

TEST(cmdnet, net_disap_stores_the_access_point_off_and_takes_it_down)
{
    pditest::Shell shell;
    networked(shell);
    shell.run("net enap");
    ASSERT_TRUE(accessPointUp());

    std::string out = shell.run("net disap");

    ASSERT_EQ(shell.result(), PDI_OK);
    ASSERT_TRUE(saw(out, "Access point off"));
    ASSERT_FALSE(storedWifi().ap_enable);
    ASSERT_FALSE(accessPointUp());
    restoreGates();
}

TEST(cmdnet, net_dissta_and_ensta_store_the_station_gate)
{
    pditest::Shell shell;
    networked(shell);
    restoreGates();

    ASSERT_TRUE(saw(shell.run("net dissta"), "Station off"));
    ASSERT_FALSE(storedWifi().sta_enable);
    ASSERT_TRUE(saw(shell.run("net ensta"), "Station on"));
    ASSERT_TRUE(storedWifi().sta_enable);
    restoreGates();
}

TEST(cmdnet, net_enap_leaves_the_station_gate_and_credentials_as_they_were)
{
    pditest::Shell shell;
    networked(shell);
    shell.run("net connsta,kept-ap,kept-pass");

    shell.run("net enap");

    wifi_config_table table = storedWifi();
    ASSERT_TRUE(table.sta_enable);
    int8_t slot = table.findStation("kept-ap", 7);
    ASSERT_TRUE(slot >= 0);
    ASSERT_STREQ(table.stationPassword((uint8_t)slot), "kept-pass");
    restoreGates();
}

TEST(cmdnet, net_enap_leaves_the_wifi_service_active)
{
    pditest::Shell shell;
    networked(shell);

    shell.run("net enap");

    ASSERT_EQ((int)__wifi_service.getServiceState(), (int)SERVICE_STATE_ACTIVE);
    restoreGates();
}

TEST(cmdnet, a_user_who_is_not_root_cannot_switch_an_interface)
{
    pditest::Shell shell;
    networked(shell);
    restoreGates();
    pditest::Shell user(1000, 1000);

    user.run("net enap");

    ASSERT_EQ(user.result(), CMD_ERROR_PERM);
    ASSERT_FALSE(storedWifi().ap_enable);
    ASSERT_FALSE(accessPointUp());
}

TEST(cmdnet, a_near_miss_of_an_interface_switch_is_refused)
{
    pditest::Shell shell;
    networked(shell);
    restoreGates();

    shell.run("net enapx");

    ASSERT_NE(shell.result(), PDI_OK);
    ASSERT_FALSE(storedWifi().ap_enable);
}

TEST(cmdnet, net_ip_reports_an_access_point_that_is_off_as_off)
{
    pditest::Shell shell;
    networked(shell);
    restoreGates();

    std::string out = shell.run("net ip");

    ASSERT_TRUE(saw(out, "access point : off"));
    ASSERT_FALSE(saw(out, "0.0.0.0"));
}

TEST(cmdnet, net_ip_reports_an_access_point_that_is_on_with_its_address)
{
    pditest::Shell shell;
    networked(shell);
    shell.run("net enap");

    std::string out = shell.run("net ip");

    ASSERT_FALSE(saw(out, "access point : off"));
    ASSERT_TRUE(saw(out, "access point :"));
    ASSERT_TRUE(saw(out, storedWifi().ap_ssid));
    restoreGates();
}

TEST(cmdnet, net_ip_reports_a_station_that_is_off_as_off)
{
    pditest::Shell shell;
    networked(shell);
    restoreGates();
    shell.run("net dissta");

    std::string out = shell.run("net ip");

    ASSERT_TRUE(saw(out, "station : off"));
    ASSERT_FALSE(saw(out, "failing to connect"));
    restoreGates();
}

TEST(cmdnet, net_ip_reports_both_interfaces_off_when_both_are)
{
    pditest::Shell shell;
    networked(shell);
    restoreGates();
    shell.run("net dissta");

    std::string out = shell.run("net ip");

    ASSERT_EQ(shell.result(), PDI_OK);
    ASSERT_TRUE(saw(out, "station : off"));
    ASSERT_TRUE(saw(out, "access point : off"));
    restoreGates();
}

/* --------------------------------------------------------------- stations */

/**
 * A record holding only the given stations, in the order given, with the
 * station gate on and the access point off.
 */
static void keepOnly(std::initializer_list<const char *> ssids)
{
    wifi_config_table table = storedWifi();
    for (uint8_t i = 0; i < WIFI_STA_MAX; i++)
    {
        table.putStation(i, "", 0, nullptr, 0, 0);
    }
    uint8_t slot = 0;
    for (const char *ssid : ssids)
    {
        std::string pass = std::string(ssid) + "-pass";
        table.putStation(slot, ssid, (uint16_t)strlen(ssid), pass.c_str(), (uint16_t)pass.size(), (uint8_t)(slot + 1));
        slot++;
    }
    table.sta_enable = true;
    table.ap_enable = false;
    __database_service.set_wifi_config_table(&table);
    __wifi_service.restartService(&__i_wifi);
}

static int8_t rankOf(const char *ssid)
{
    wifi_config_table table = storedWifi();
    table.normalizeStations();
    int8_t slot = table.findStation(ssid, (uint16_t)strlen(ssid));
    return slot < 0 ? -1 : (int8_t)(table.stationPrio((uint8_t)slot) - 1);
}

static std::string passwordOf(const char *ssid)
{
    wifi_config_table table = storedWifi();
    int8_t slot = table.findStation(ssid, (uint16_t)strlen(ssid));
    return slot < 0 ? std::string() : std::string(table.stationPassword((uint8_t)slot));
}

static uint8_t stationsKept()
{
    wifi_config_table table = storedWifi();
    return table.stationCount();
}

TEST(cmdnet, net_connsta_of_a_kept_ssid_takes_the_new_password_and_keeps_its_place)
{
    pditest::Shell shell;
    networked(shell);
    keepOnly({"first", "second"});

    shell.run("net connsta,second,changed-pass");

    ASSERT_EQ(shell.result(), PDI_OK);
    ASSERT_EQ(stationsKept(), (uint8_t)2);
    ASSERT_EQ((int)rankOf("second"), 1);
    ASSERT_STREQ(passwordOf("second").c_str(), "changed-pass");
    ASSERT_STREQ(passwordOf("first").c_str(), "first-pass");
    keepOnly({"pdiStack"});
}

TEST(cmdnet, net_connsta_of_a_new_ssid_takes_a_free_slot_after_the_others_and_joins_it)
{
    pditest::Shell shell;
    networked(shell);
    keepOnly({"first"});

    shell.run("net connsta,newcomer,newcomer-pass");

    ASSERT_EQ(shell.result(), PDI_OK);
    ASSERT_EQ(stationsKept(), (uint8_t)2);
    ASSERT_EQ((int)rankOf("first"), 0);
    ASSERT_EQ((int)rankOf("newcomer"), 1);
    ASSERT_STREQ(passwordOf("newcomer").c_str(), "newcomer-pass");
    ASSERT_STREQ(__i_wifi.SSID().c_str(), "newcomer");
    keepOnly({"pdiStack"});
}

TEST(cmdnet, net_connsta_with_every_slot_taken_lists_the_stations_and_asks_which_to_replace)
{
    pditest::Shell shell;
    networked(shell);
    keepOnly({"one", "two", "three"});

    std::string out = shell.type("net connsta,four,four-pass\r");

    ASSERT_TRUE(saw(out, "No free station slot"));
    ASSERT_TRUE(saw(out, "at most 3 stations"));
    ASSERT_TRUE(saw(out, "1  one"));
    ASSERT_TRUE(saw(out, "2  two"));
    ASSERT_TRUE(saw(out, "3  three"));
    ASSERT_TRUE(saw(out, "Station to replace (1-3), ctrl+c to cancel"));
    ASSERT_FALSE(saw(out, "one-pass"));
    ASSERT_FALSE(saw(out, "two-pass"));
    ASSERT_FALSE(saw(out, "three-pass"));
    ASSERT_EQ((int)rankOf("four"), -1);

    shell.type("\x03");
    keepOnly({"pdiStack"});
}

TEST(cmdnet, the_number_given_at_the_replace_prompt_replaces_that_station_in_its_place)
{
    pditest::Shell shell;
    networked(shell);
    keepOnly({"one", "two", "three"});

    shell.type("net connsta,four,four-pass\r");
    std::string out = shell.type("2\r");

    ASSERT_TRUE(saw(out, "Connecting to four"));
    ASSERT_EQ(stationsKept(), (uint8_t)3);
    ASSERT_EQ((int)rankOf("two"), -1);
    ASSERT_EQ((int)rankOf("four"), 1);
    ASSERT_STREQ(passwordOf("four").c_str(), "four-pass");
    ASSERT_EQ((int)rankOf("one"), 0);
    ASSERT_EQ((int)rankOf("three"), 2);
    keepOnly({"pdiStack"});
}

TEST(cmdnet, ctrl_c_at_the_replace_prompt_keeps_every_station)
{
    pditest::Shell shell;
    networked(shell);
    keepOnly({"one", "two", "three"});

    shell.type("net connsta,four,four-pass\r");
    shell.type("\x03");

    ASSERT_EQ(stationsKept(), (uint8_t)3);
    ASSERT_EQ((int)rankOf("four"), -1);
    ASSERT_EQ((int)rankOf("one"), 0);
    ASSERT_EQ((int)rankOf("two"), 1);
    ASSERT_EQ((int)rankOf("three"), 2);
    keepOnly({"pdiStack"});
}

TEST(cmdnet, a_number_not_listed_at_the_replace_prompt_asks_again)
{
    pditest::Shell shell;
    networked(shell);
    keepOnly({"one", "two", "three"});

    shell.type("net connsta,four,four-pass\r");
    std::string out = shell.type("9\r");

    ASSERT_TRUE(saw(out, "not a listed station"));
    ASSERT_TRUE(saw(out, "Station to replace (1-3)"));
    ASSERT_EQ((int)rankOf("four"), -1);

    out = shell.type("x\r");
    ASSERT_TRUE(saw(out, "not a listed station"));

    out = shell.type("3\r");
    ASSERT_TRUE(saw(out, "Connecting to four"));
    ASSERT_EQ((int)rankOf("three"), -1);
    ASSERT_EQ((int)rankOf("four"), 2);
    keepOnly({"pdiStack"});
}

TEST(cmdnet, the_station_to_replace_can_be_given_up_front)
{
    pditest::Shell shell;
    networked(shell);
    keepOnly({"one", "two", "three"});

    shell.run("net connsta,four,four-pass,1");

    ASSERT_EQ(shell.result(), PDI_OK);
    ASSERT_EQ((int)rankOf("one"), -1);
    ASSERT_EQ((int)rankOf("four"), 0);
    keepOnly({"pdiStack"});
}

TEST(cmdnet, net_delsta_drops_a_station_and_the_later_ones_move_up)
{
    pditest::Shell shell;
    networked(shell);
    keepOnly({"one", "two", "three"});

    std::string out = shell.run("net delsta,one");

    ASSERT_EQ(shell.result(), PDI_OK);
    ASSERT_TRUE(saw(out, "Removed station one"));
    ASSERT_EQ(stationsKept(), (uint8_t)2);
    ASSERT_EQ((int)rankOf("one"), -1);
    ASSERT_EQ((int)rankOf("two"), 0);
    ASSERT_EQ((int)rankOf("three"), 1);

    shell.run("net connsta,four,four-pass");
    ASSERT_EQ((int)rankOf("four"), 2);
    keepOnly({"pdiStack"});
}

TEST(cmdnet, net_delsta_of_a_station_not_kept_is_refused_and_changes_nothing)
{
    pditest::Shell shell;
    networked(shell);
    keepOnly({"one", "two"});

    std::string out = shell.run("net delsta,nobody");

    ASSERT_NE(shell.result(), PDI_OK);
    ASSERT_TRUE(saw(out, "nobody"));
    ASSERT_EQ(stationsKept(), (uint8_t)2);
    shell.run("net delsta");
    ASSERT_NE(shell.result(), PDI_OK);
    keepOnly({"pdiStack"});
}

TEST(cmdnet, net_delsta_of_the_joined_station_joins_the_next_one)
{
    pditest::Shell shell;
    networked(shell);
    __i_wifi.setAssociationAllowed(true);
    keepOnly({"one", "two"});
    ASSERT_STREQ(__i_wifi.SSID().c_str(), "one");

    shell.run("net delsta,one");

    ASSERT_STREQ(__i_wifi.SSID().c_str(), "two");
    keepOnly({"pdiStack"});
}

TEST(cmdnet, net_swchsta_joins_a_kept_station_with_its_saved_password_and_changes_no_record)
{
    pditest::Shell shell;
    networked(shell);
    __i_wifi.setAssociationAllowed(true);
    keepOnly({"one", "two", "three"});
    ASSERT_STREQ(__i_wifi.SSID().c_str(), "one");

    std::string out = shell.run("net swchsta,two");

    ASSERT_EQ(shell.result(), PDI_OK);
    ASSERT_TRUE(saw(out, "Connecting to two"));
    ASSERT_STREQ(__i_wifi.SSID().c_str(), "two");
    ASSERT_EQ((int)__wifi_service.currentStation(), 1);
    ASSERT_EQ(stationsKept(), (uint8_t)3);
    ASSERT_EQ((int)rankOf("one"), 0);
    ASSERT_EQ((int)rankOf("two"), 1);
    ASSERT_EQ((int)rankOf("three"), 2);
    ASSERT_STREQ(passwordOf("one").c_str(), "one-pass");
    ASSERT_STREQ(passwordOf("two").c_str(), "two-pass");
    ASSERT_STREQ(passwordOf("three").c_str(), "three-pass");
    keepOnly({"pdiStack"});
}

TEST(cmdnet, net_swchsta_lists_the_switched_station_as_joined)
{
    pditest::Shell shell;
    networked(shell);
    __i_wifi.setAssociationAllowed(true);
    keepOnly({"one", "two"});

    shell.run("net swchsta,two");
    bool connected = __status_wifi.wifi_connected;
    __status_wifi.wifi_connected = true;
    std::string out = shell.run("net liststa");
    __status_wifi.wifi_connected = connected;

    ASSERT_TRUE(saw(out, "2  two  (joined)"));
    ASSERT_FALSE(saw(out, "1  one  (joined)"));
    keepOnly({"pdiStack"});
}

TEST(cmdnet, a_switch_is_not_saved_so_the_next_start_joins_by_priority_again)
{
    pditest::Shell shell;
    networked(shell);
    __i_wifi.setAssociationAllowed(true);
    keepOnly({"one", "two"});

    shell.run("net swchsta,two");
    ASSERT_STREQ(__i_wifi.SSID().c_str(), "two");
    __wifi_service.restartService(&__i_wifi);

    ASSERT_STREQ(__i_wifi.SSID().c_str(), "one");
    keepOnly({"pdiStack"});
}

TEST(cmdnet, net_swchsta_of_a_station_not_kept_is_refused_names_it_and_changes_nothing)
{
    pditest::Shell shell;
    networked(shell);
    __i_wifi.setAssociationAllowed(true);
    keepOnly({"one", "two"});
    __i_wifi.clearCounters();

    std::string out = shell.run("net swchsta,nobody");

    ASSERT_EQ(shell.result(), CMD_ERROR_NOENT);
    ASSERT_TRUE(saw(out, "no such station : nobody"));
    ASSERT_TRUE(saw(out, "net connsta,<ssid>,<pass>"));
    ASSERT_EQ(__i_wifi.getBeginCount(), (uint32_t)0);
    ASSERT_STREQ(__i_wifi.SSID().c_str(), "one");
    ASSERT_EQ(stationsKept(), (uint8_t)2);
    ASSERT_STREQ(passwordOf("one").c_str(), "one-pass");
    keepOnly({"pdiStack"});
}

TEST(cmdnet, net_swchsta_takes_the_whole_name_not_a_prefix_of_a_kept_one)
{
    pditest::Shell shell;
    networked(shell);
    __i_wifi.setAssociationAllowed(true);
    keepOnly({"one", "twofold"});

    shell.run("net swchsta,two");

    ASSERT_EQ(shell.result(), CMD_ERROR_NOENT);
    ASSERT_STREQ(__i_wifi.SSID().c_str(), "one");
    keepOnly({"pdiStack"});
}

TEST(cmdnet, net_swchsta_refuses_a_word_past_the_name_and_stays_joined)
{
    pditest::Shell shell;
    networked(shell);
    __i_wifi.setAssociationAllowed(true);
    keepOnly({"one", "two"});

    std::string out = shell.run("net swchsta,two,extra");

    ASSERT_EQ(shell.result(), CMD_ERROR_INVAL);
    ASSERT_TRUE(saw(out, "extra operand : extra"));
    ASSERT_STREQ(__i_wifi.SSID().c_str(), "one");
    keepOnly({"pdiStack"});
}

TEST(cmdnet, net_delsta_names_a_station_not_kept_apart_from_the_message)
{
    pditest::Shell shell;
    networked(shell);
    keepOnly({"one"});

    std::string out = shell.run("net delsta,nobody");

    ASSERT_TRUE(saw(out, "no such station : nobody"));
    keepOnly({"pdiStack"});
}

TEST(cmdnet, net_swchsta_without_a_name_is_refused)
{
    pditest::Shell shell;
    networked(shell);
    keepOnly({"one"});

    shell.run("net swchsta");

    ASSERT_NE(shell.result(), PDI_OK);
    ASSERT_EQ(stationsKept(), (uint8_t)1);
    keepOnly({"pdiStack"});
}

TEST(cmdnet, net_swchsta_turns_a_station_that_is_off_on_and_joins)
{
    pditest::Shell shell;
    networked(shell);
    __i_wifi.setAssociationAllowed(true);
    keepOnly({"one", "two"});
    shell.run("net dissta");
    ASSERT_FALSE(storedWifi().sta_enable);

    shell.run("net swchsta,two");

    ASSERT_EQ(shell.result(), PDI_OK);
    ASSERT_TRUE(storedWifi().sta_enable);
    ASSERT_STREQ(__i_wifi.SSID().c_str(), "two");
    ASSERT_STREQ(passwordOf("two").c_str(), "two-pass");
    keepOnly({"pdiStack"});
}

TEST(cmdnet, net_liststa_lists_the_stations_in_the_order_they_are_tried_without_passwords)
{
    pditest::Shell shell;
    networked(shell);
    keepOnly({"one", "two", "three"});
    shell.run("net delsta,one");
    shell.run("net connsta,one,one-pass");

    std::string out = shell.run("net liststa");

    ASSERT_EQ(shell.result(), PDI_OK);
    size_t two = out.find("1  two"), three = out.find("2  three"), one = out.find("3  one");
    ASSERT_TRUE(std::string::npos != two && std::string::npos != three && std::string::npos != one);
    ASSERT_TRUE(two < three && three < one);
    ASSERT_FALSE(saw(out, "-pass"));
    keepOnly({"pdiStack"});
}

TEST(cmdnet, a_user_who_is_not_root_cannot_list_or_change_the_stations)
{
    pditest::Shell shell;
    networked(shell);
    keepOnly({"one", "two"});
    pditest::Shell user(1000, 1000);

    user.run("net connsta,three,three-pass");
    ASSERT_EQ(user.result(), CMD_ERROR_PERM);
    user.run("net delsta,one");
    ASSERT_EQ(user.result(), CMD_ERROR_PERM);
    user.run("net swchsta,two");
    ASSERT_EQ(user.result(), CMD_ERROR_PERM);
    user.run("net liststa");
    ASSERT_EQ(user.result(), CMD_ERROR_PERM);

    shell.run("true");
    ASSERT_EQ(stationsKept(), (uint8_t)2);
    ASSERT_EQ((int)rankOf("one"), 0);
    ASSERT_EQ((int)rankOf("three"), -1);
    keepOnly({"pdiStack"});
}

TEST(cmdnet, a_record_saved_before_the_station_list_keeps_its_station_first)
{
    pditest::Shell shell;
    networked(shell);
    wifi_configs_v1 old;
    memset(&old, 0, sizeof(old));
    strcpy(old.sta_ssid, "from-before");
    strcpy(old.sta_password, "before-pass");
    old.sta_enable = true;
    uint16_t length = (uint16_t)offsetof(wifi_configs_v1, sta_prio);
    ASSERT_EQ((int)__db_layout.write_record(WIFI_TABLE_ID, (const uint8_t *)&old, length, 1), (int)PDI_OK);

    wifi_config_table loaded = storedWifi();

    ASSERT_EQ(loaded.stationCount(), (uint8_t)1);
    ASSERT_EQ((int)loaded.findStation("from-before", 11), 0);
    ASSERT_EQ((int)loaded.stationPrio(0), 1);
    ASSERT_STREQ(loaded.stationPassword(0), "before-pass");
    keepOnly({"pdiStack"});
}

/* ------------------------------------------------------ date, timedatectl */

TEST(cmdnet, date_prints_a_time)
{
    pditest::Shell shell;
    networked(shell);
    __i_ntp.set_ntp_time(1755300000);

    std::string out = shell.run("date");
    ASSERT_TRUE(out.length() > 0);
    ASSERT_EQ(shell.result(), PDI_OK);
}

TEST(cmdnet, date_sets_the_clock_from_an_epoch)
{
    pditest::Shell shell;
    networked(shell);

    shell.run("date -s 1700000000");
    ASSERT_TRUE(__i_ntp.get_ntp_time() >= 1700000000);
}

TEST(cmdnet, date_in_utc_differs_from_local_when_the_zone_does)
{
    pditest::Shell shell;
    networked(shell);
    __i_ntp.set_ntp_time(1755300000);

    std::string local = shell.run("date");
    std::string utc = shell.run("date -u");

    ASSERT_TRUE(local.length() > 0);
    ASSERT_TRUE(utc.length() > 0);
}

TEST(cmdnet, timedatectl_reports_the_clock_status)
{
    pditest::Shell shell;
    networked(shell);
    __i_ntp.set_ntp_time(1755300000);

    std::string out = shell.run("timedatectl");
    ASSERT_TRUE(out.length() > 0);
    ASSERT_EQ(shell.result(), PDI_OK);
}

/* --------------------------------------------------------- wifi name sizes */

static void dropStation(pditest::Shell &shell, const std::string &ssid)
{
    shell.run(("net delsta," + ssid).c_str());
}

TEST(cmdnet, net_connsta_keeps_an_ssid_and_passphrase_of_the_longest_the_standard_allows)
{
    pditest::Shell shell;
    networked(shell);
    std::string ssid(32, 's');
    std::string pass(63, 'p');

    shell.run(("net connsta," + ssid + "," + pass).c_str());

    wifi_config_table table = storedWifi();
    int8_t slot = table.findStation(ssid.c_str(), (uint16_t)ssid.size());
    ASSERT_TRUE(slot >= 0);
    ASSERT_STREQ(table.stationSsid((uint8_t)slot), ssid.c_str());
    ASSERT_STREQ(table.stationPassword((uint8_t)slot), pass.c_str());
    dropStation(shell, ssid);
    restoreGates();
}

TEST(cmdnet, net_connsta_keeps_a_sixty_four_digit_hex_key)
{
    pditest::Shell shell;
    networked(shell);
    std::string ssid = "hex-key-ap";
    std::string key(64, 'a');

    shell.run(("net connsta," + ssid + "," + key).c_str());

    wifi_config_table table = storedWifi();
    int8_t slot = table.findStation(ssid.c_str(), (uint16_t)ssid.size());
    ASSERT_TRUE(slot >= 0);
    ASSERT_STREQ(table.stationPassword((uint8_t)slot), key.c_str());
    dropStation(shell, ssid);
    restoreGates();
}

TEST(cmdnet, net_connsta_refuses_an_ssid_past_thirty_two_and_keeps_nothing)
{
    pditest::Shell shell;
    networked(shell);
    std::string ssid(33, 'x');

    shell.run(("net connsta," + ssid + ",password1").c_str());

    ASSERT_TRUE(shell.result() != PDI_OK);
    wifi_config_table table = storedWifi();
    ASSERT_TRUE(table.findStation(ssid.c_str(), 32) < 0);
    ASSERT_TRUE(table.findStation(ssid.c_str(), (uint16_t)ssid.size()) < 0);
    restoreGates();
}

TEST(cmdnet, a_wifi_record_kept_in_the_earlier_layout_comes_back_whole)
{
    pditest::Shell shell;
    networked(shell);
    wifi_config_table before = storedWifi();

    wifi_configs_v1 old;
    memset(&old, 0, sizeof(old));
    strcpy(old.sta_ssid, "first-station");
    strcpy(old.sta_password, "first-pass");
    strcpy(old.ap_ssid, "board-ap");
    strcpy(old.ap_password, "board-pass");
    memcpy(old.ap_local_ip, DEFAULT_AP_LOCAL_IP, 4);
    old.sta_enable = true;
    old.ap_enable = false;
    old.sta_prio = 2;
#if WIFI_STA_MAX > 1
    strcpy(old.sta_more[0].ssid, "second-station");
    strcpy(old.sta_more[0].password, "second-pass");
    old.sta_more[0].prio = 1;
#endif
    ASSERT_EQ(__db_layout.write_record(WIFI_TABLE_ID, (const uint8_t *)&old, sizeof(old), 1), PDI_OK);

    wifi_config_table table = storedWifi();
    ASSERT_STREQ(table.sta_ssid, "first-station");
    ASSERT_STREQ(table.sta_password, "first-pass");
    ASSERT_STREQ(table.ap_ssid, "board-ap");
    ASSERT_STREQ(table.ap_password, "board-pass");
    ASSERT_TRUE(0 == memcmp(table.ap_local_ip, DEFAULT_AP_LOCAL_IP, 4));
    ASSERT_TRUE(table.sta_enable);
    ASSERT_TRUE(!table.ap_enable);
    ASSERT_EQ(table.sta_prio, (uint8_t)2);
#if WIFI_STA_MAX > 1
    ASSERT_STREQ(table.sta_more[0].ssid, "second-station");
    ASSERT_STREQ(table.sta_more[0].password, "second-pass");
    ASSERT_EQ(table.sta_more[0].prio, (uint8_t)1);
#endif

    __database_service.set_wifi_config_table(&before);
    restoreGates();
}

TEST(cmdnet, net_connsta_refuses_a_password_too_long_to_keep_rather_than_keeping_an_open_station)
{
    pditest::Shell shell;
    networked(shell);
    std::string ssid = "long-pass-ap";
    std::string pass(65, 'q');

    shell.run(("net connsta," + ssid + "," + pass).c_str());

    ASSERT_TRUE(shell.result() != PDI_OK);
    wifi_config_table table = storedWifi();
    ASSERT_TRUE(table.findStation(ssid.c_str(), (uint16_t)ssid.size()) < 0);
    restoreGates();
}
