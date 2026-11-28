/**************************** Power Utility Tests ******************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Covers the raw power calls the host port gives: what it says it can do, the
clocks it lists and takes, a light sleep that sleeps the time asked, the sleeps
and wakes it refuses, and the words it keeps.

Author          : Suraj I.
created Date    : 20th Nov 2026
******************************************************************************/

#include <MountedStack.h>
#include <pditest.h>

TEST(powerutil, the_host_port_says_what_it_can_do)
{
    uint16_t caps = __i_dvc_ctrl.power_capabilities();
    ASSERT_TRUE(0 != (caps & POWER_CAP_CPU_FREQ));
    ASSERT_TRUE(0 != (caps & POWER_CAP_STANDBY));
    ASSERT_TRUE(0 != (caps & POWER_CAP_WAKE_TIMER));
    ASSERT_TRUE(0 != (caps & POWER_CAP_RETAIN));
    ASSERT_TRUE(0 == (caps & POWER_CAP_OFF));
    ASSERT_TRUE(0 == (caps & POWER_CAP_WAKE_PIN));
}

TEST(powerutil, the_clocks_are_listed_fastest_first_and_only_as_many_as_asked)
{
    uint16_t clocks[POWER_FREQ_MAX] = {0};
    uint8_t count = __i_dvc_ctrl.cpu_frequencies(clocks, POWER_FREQ_MAX);
    ASSERT_EQ((int)count, 3);
    ASSERT_EQ((int)clocks[0], 240);
    ASSERT_EQ((int)clocks[1], 160);
    ASSERT_EQ((int)clocks[2], 80);

    uint16_t one[1] = {0};
    ASSERT_EQ((int)__i_dvc_ctrl.cpu_frequencies(one, 1), 1);
    ASSERT_EQ((int)one[0], 240);
    ASSERT_EQ((int)__i_dvc_ctrl.cpu_frequencies(nullptr, 4), 0);
    ASSERT_EQ((int)__i_dvc_ctrl.cpu_frequencies(clocks, 0), 0);
}

TEST(powerutil, a_listed_clock_is_taken_and_any_other_refused)
{
    uint16_t before = __i_dvc_ctrl.cpu_frequency();
    ASSERT_EQ((int)__i_dvc_ctrl.set_cpu_frequency(80), (int)PDI_OK);
    ASSERT_EQ((int)__i_dvc_ctrl.cpu_frequency(), 80);
    ASSERT_EQ((int)__i_dvc_ctrl.set_cpu_frequency(100), (int)PDI_ERR_INVALID_ARG);
    ASSERT_EQ((int)__i_dvc_ctrl.cpu_frequency(), 80);
    ASSERT_EQ((int)__i_dvc_ctrl.set_cpu_frequency(0), (int)PDI_ERR_INVALID_ARG);
    ASSERT_EQ((int)__i_dvc_ctrl.set_cpu_frequency(before), (int)PDI_OK);
    ASSERT_EQ((int)__i_dvc_ctrl.cpu_frequency(), (int)before);
}

TEST(powerutil, a_light_sleep_sleeps_the_time_asked)
{
    power_wake_t wake;
    wake.m_timer_ms = 120;
    uint32_t began = __i_dvc_ctrl.millis_now();
    ASSERT_EQ((int)__i_dvc_ctrl.light_sleep(wake), (int)PDI_OK);
    uint32_t took = __i_dvc_ctrl.millis_now() - began;
    ASSERT_TRUE(took >= 120);
    ASSERT_TRUE(took < 1000);
}

TEST(powerutil, a_sleep_with_no_wake_or_one_the_port_lacks_is_refused)
{
    power_wake_t none;
    ASSERT_EQ((int)__i_dvc_ctrl.light_sleep(none), (int)PDI_ERR_INVALID_ARG);

    power_wake_t pin;
    pin.m_pin = 4;
    pin.m_timer_ms = 10;
    ASSERT_EQ((int)__i_dvc_ctrl.light_sleep(pin), (int)PDI_ERR_NOT_SUPPORTED);

    power_wake_t timer;
    timer.m_timer_ms = 10;
    ASSERT_EQ((int)__i_dvc_ctrl.deep_sleep(timer), (int)PDI_ERR_NOT_SUPPORTED);
}

TEST(powerutil, the_host_port_comes_up_as_a_power_on)
{
    ASSERT_EQ((int)__i_dvc_ctrl.wake_cause(), (int)POWER_WAKE_POWER_ON);
}

TEST(powerutil, every_slot_keeps_its_own_word_and_a_slot_past_the_last_is_refused)
{
    for (uint8_t slot = 0; slot < POWER_RETAIN_SLOTS; slot++)
    {
        ASSERT_TRUE(__i_dvc_ctrl.retain_write(slot, 0xA5000000u + slot));
    }
    for (uint8_t slot = 0; slot < POWER_RETAIN_SLOTS; slot++)
    {
        uint32_t value = 0;
        ASSERT_TRUE(__i_dvc_ctrl.retain_read(slot, value));
        ASSERT_EQ(value, 0xA5000000u + slot);
    }
    uint32_t value = 7;
    ASSERT_FALSE(__i_dvc_ctrl.retain_write(POWER_RETAIN_SLOTS, 1));
    ASSERT_FALSE(__i_dvc_ctrl.retain_read(POWER_RETAIN_SLOTS, value));
    ASSERT_EQ(value, 7u);
}

TEST(powerutil, the_host_port_reads_no_supply_or_pin_voltage)
{
    ASSERT_EQ(__i_dvc_ctrl.supply_millivolts(), 0u);
    ASSERT_EQ(__i_dvc_ctrl.pin_millivolts(0), 0u);
}
