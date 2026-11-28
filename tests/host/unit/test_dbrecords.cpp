/**************************** Database Record Tests ****************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

A record is stored, sealed and checksummed as its raw bytes, padding included,
so every byte of one must be defined: two records built the same way hold the
same bytes whatever the memory under them held, and a cleared record keeps
nothing it carried before.

Author          : Suraj I.
created Date    : 28th Nov 2026
******************************************************************************/

#include <pditest.h>
#include <config/Config.h>
#include <config/WifiConfig.h>
#include <config/EmailConfig.h>
#include <config/OtaConfig.h>
#include <config/ServerConfig.h>
#include <config/DeviceIotConfig.h>
#include <config/MqttConfig.h>
#include <config/GpioConfig.h>
#include <utility/SafeAlloc.h>

namespace {

/**
 * Builds a T in storage filled with fill and copies its bytes out.
 */
template <typename T>
static void builtOver(uint8_t fill, uint8_t *bytes)
{
    alignas(T) uint8_t storage[sizeof(T)];
    memset(storage, fill, sizeof(storage));
    T *record = pdiutil::safe_construct<T>(storage);
    memcpy(bytes, record, sizeof(T));
    record->~T();
}

/**
 * Whether a T is the same bytes whatever the memory it was built in held.
 */
template <typename T>
static bool builtTheSameOverAnyBytes()
{
    uint8_t one[sizeof(T)];
    uint8_t two[sizeof(T)];
    builtOver<T>(0xA5, one);
    builtOver<T>(0x5A, two);
    return 0 == memcmp(one, two, sizeof(T));
}

/**
 * Whether a T filled with fill and then cleared is the bytes of a new one.
 */
template <typename T>
static bool clearedLikeNew()
{
    uint8_t fresh[sizeof(T)];
    builtOver<T>(0x00, fresh);
    alignas(T) uint8_t storage[sizeof(T)];
    T *record = pdiutil::safe_construct<T>(storage);
    memset((void *)record, 0xC3, sizeof(T));
    record->clear();
    bool same = 0 == memcmp(fresh, record, sizeof(T));
    record->~T();
    return same;
}

} // namespace

TEST(dbrecords, every_record_holds_the_same_bytes_whatever_memory_it_was_built_in)
{
    ASSERT_TRUE(builtTheSameOverAnyBytes<wifi_config_table>());
    ASSERT_TRUE(builtTheSameOverAnyBytes<email_config_table>());
    ASSERT_TRUE(builtTheSameOverAnyBytes<ota_config_table>());
    ASSERT_TRUE(builtTheSameOverAnyBytes<login_credential_table>());
    ASSERT_TRUE(builtTheSameOverAnyBytes<device_iot_config_table>());
    ASSERT_TRUE(builtTheSameOverAnyBytes<mqtt_general_config_table>());
    ASSERT_TRUE(builtTheSameOverAnyBytes<mqtt_lwt_config_table>());
    ASSERT_TRUE(builtTheSameOverAnyBytes<mqtt_pubsub_config_table>());
    ASSERT_TRUE(builtTheSameOverAnyBytes<gpio_config_table>());
}

TEST(dbrecords, a_cleared_record_keeps_nothing_it_held_before)
{
    ASSERT_TRUE(clearedLikeNew<wifi_config_table>());
    ASSERT_TRUE(clearedLikeNew<email_config_table>());
    ASSERT_TRUE(clearedLikeNew<ota_config_table>());
    ASSERT_TRUE(clearedLikeNew<login_credential_table>());
    ASSERT_TRUE(clearedLikeNew<device_iot_config_table>());
    ASSERT_TRUE(clearedLikeNew<mqtt_general_config_table>());
    ASSERT_TRUE(clearedLikeNew<mqtt_lwt_config_table>());
    ASSERT_TRUE(clearedLikeNew<mqtt_pubsub_config_table>());
    ASSERT_TRUE(clearedLikeNew<gpio_config_table>());
}
