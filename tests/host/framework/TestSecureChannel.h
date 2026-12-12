/**************************** Test Secure Channel ******************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

A secure channel for host tests only: records of [type][length][payload] with
the payload masked by a fixed byte, a handshake of a set number of hello round
trips, and a peer that can be told to refuse it. No secrecy is intended.

Author          : Suraj I.
created Date    : 12th Dec 2026
******************************************************************************/

#ifndef _PDITEST_TEST_SECURE_CHANNEL_H_
#define _PDITEST_TEST_SECURE_CHANNEL_H_

#include <interface/pdi/middlewares/iSecureChannel.h>
#include <vector>

namespace pditest
{

/**
 * @brief The test channel: whole records only, the handshake moved on by each call.
 */
class TestSecureChannel : public iSecureChannel
{

public:

    static const uint8_t RECORD_HELLO = 'H';
    static const uint8_t RECORD_DATA = 'D';
    static const uint8_t RECORD_CLOSE = 'C';
    static const uint8_t RECORD_ALERT = 'A';
    static const uint32_t RECORD_HEAD = 3;
    static const uint32_t RECORD_MAX = 64;
    static const uint8_t MASK = 0x5A;

    uint32_t m_rounds = 2;
    bool m_refuse = false;
    bool m_refuseConfigure = false;
    uint32_t m_configures = 0;

    const secure_config_t &config() const { return m_config; }

    pdi_err_t configure(const secure_config_t &config) override
    {
        if (m_refuseConfigure) return NET_ERROR_TLS_HANDSHAKE_FAILED;
        if (SECURE_ROLE_SERVER == config.m_role && (config.m_cert_path.empty() || config.m_key_path.empty()))
        {
            return PDI_ERR_INVALID_ARG;
        }
        m_config = config;
        m_configured = true;
        m_configures++;
        return PDI_OK;
    }

    pdi_err_t attach(iClientInterface *stream) override
    {
        m_stream = stream;
        return PDI_OK;
    }

    pdi_err_t handshake() override
    {
        if (PDI_OK != m_failed) return m_failed;
        if (m_done) return PDI_OK;
        if (!m_configured || nullptr == m_stream) return PDI_ERR_STATE;

        bool client = (SECURE_ROLE_CLIENT == m_config.m_role);
        if (client && m_sent == m_got && m_sent < m_rounds)
        {
            if (sendRecord(RECORD_HELLO, nullptr, 0)) m_sent++;
        }
        pull();
        uint8_t type = 0;
        while (m_got < m_rounds && takeRecord(type, &m_plain))
        {
            if (RECORD_ALERT == type)
            {
                m_failed = NET_ERROR_TLS_HANDSHAKE_FAILED;
                return m_failed;
            }
            if (RECORD_HELLO != type) continue;
            m_got++;
            if (!client)
            {
                if (m_refuse)
                {
                    sendRecord(RECORD_ALERT, nullptr, 0);
                    m_failed = NET_ERROR_TLS_HANDSHAKE_FAILED;
                    return m_failed;
                }
                if (sendRecord(RECORD_HELLO, nullptr, 0)) m_sent++;
            }
            else if (m_got < m_rounds && sendRecord(RECORD_HELLO, nullptr, 0))
            {
                m_sent++;
            }
        }
        m_done = (m_got == m_rounds && m_sent == m_rounds);
        return m_done ? PDI_OK : PDI_ERR_AGAIN;
    }

    int32_t write(const uint8_t *data, uint32_t len) override
    {
        if (!m_done) return PDI_ERR_STATE;
        if (0 == len) return 0;
        uint32_t taken = 0;
        while (taken < len)
        {
            uint32_t chunk = (len - taken) < RECORD_MAX ? (len - taken) : RECORD_MAX;
            if (!sendRecord(RECORD_DATA, data + taken, chunk)) break;
            taken += chunk;
        }
        return taken > 0 ? (int32_t)taken : PDI_ERR_AGAIN;
    }

    int32_t read(uint8_t *data, uint32_t len) override
    {
        if (!m_done) return PDI_ERR_STATE;
        fill();
        if (m_plain.empty())
        {
            if (m_peerClosed) return 0;
            if (nullptr == m_stream || !m_stream->connected()) return NET_ERROR_NOT_CONNECTED;
            return PDI_ERR_AGAIN;
        }
        uint32_t n = len < m_plain.size() ? len : (uint32_t)m_plain.size();
        for (uint32_t i = 0; i < n; i++) data[i] = m_plain[i];
        m_plain.erase(m_plain.begin(), m_plain.begin() + n);
        return (int32_t)n;
    }

    uint32_t pending() override
    {
        if (m_done) fill();
        return (uint32_t)m_plain.size();
    }

    bool writable(uint32_t len) override
    {
        if (!m_done || nullptr == m_stream) return false;
        uint32_t records = (0 == len) ? 0 : (len + RECORD_MAX - 1) / RECORD_MAX;
        return m_stream->availableforwrite(len + records * RECORD_HEAD);
    }

    pdi_err_t closeNotify() override
    {
        if (!m_done) return PDI_ERR_STATE;
        return sendRecord(RECORD_CLOSE, nullptr, 0) ? PDI_OK : PDI_ERR_AGAIN;
    }

    void reset() override
    {
        m_configured = false;
        m_sent = 0;
        m_got = 0;
        m_done = false;
        m_failed = PDI_OK;
        m_peerClosed = false;
        m_in.clear();
        m_plain.clear();
    }

private:

    secure_config_t m_config;
    bool m_configured = false;
    iClientInterface *m_stream = nullptr;
    uint32_t m_sent = 0;
    uint32_t m_got = 0;
    bool m_done = false;
    pdi_err_t m_failed = PDI_OK;
    bool m_peerClosed = false;
    std::vector<uint8_t> m_in;
    std::vector<uint8_t> m_plain;

    bool sendRecord(uint8_t type, const uint8_t *payload, uint32_t len)
    {
        if (nullptr == m_stream || !m_stream->availableforwrite(len + RECORD_HEAD)) return false;
        std::vector<uint8_t> rec;
        rec.push_back(type);
        rec.push_back((uint8_t)(len >> 8));
        rec.push_back((uint8_t)len);
        for (uint32_t i = 0; i < len; i++) rec.push_back(payload[i] ^ MASK);
        return (int32_t)rec.size() == m_stream->write(rec.data(), (uint32_t)rec.size());
    }

    void fill()
    {
        pull();
        uint8_t type = 0;
        while (m_plain.empty() && !m_peerClosed && takeRecord(type, &m_plain))
        {
            if (RECORD_CLOSE == type) m_peerClosed = true;
        }
    }

    void pull()
    {
        if (nullptr == m_stream) return;
        uint8_t buf[128];
        int32_t n = 0;
        while (m_stream->available() > 0 && (n = m_stream->read(buf, sizeof(buf))) > 0)
        {
            m_in.insert(m_in.end(), buf, buf + n);
        }
    }

    bool takeRecord(uint8_t &type, std::vector<uint8_t> *plain)
    {
        if (m_in.size() < RECORD_HEAD) return false;
        uint32_t len = ((uint32_t)m_in[1] << 8) | m_in[2];
        if (m_in.size() < RECORD_HEAD + len) return false;
        type = m_in[0];
        if (nullptr != plain && RECORD_DATA == type)
        {
            for (uint32_t i = 0; i < len; i++) plain->push_back(m_in[RECORD_HEAD + i] ^ MASK);
        }
        m_in.erase(m_in.begin(), m_in.begin() + RECORD_HEAD + len);
        return true;
    }
};

}

#endif
