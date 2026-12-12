/* tlstest: the TLS client and server of the port, alone on the board (no services), against peers the PC plays.
 * The PC sends the station name and password and the test certificates over serial when asked, then serves and
 * connects as each step announces. Lines start "TLT". tests/board/run_board.py builds, uploads, reads it and plays
 * every peer. TLT_PC_IP is the PC's address, given by the build. */

#include <PdiStack.h>
#if defined(ESP8266)
#include <ESP8266WiFi.h>
#else
#include <WiFi.h>
#endif

#ifndef TLT_PC_IP
#define TLT_PC_IP "10.75.175.217"
#endif

#define TLT_ECHO_PORT 7781
#define TLT_SILENT_PORT 7782
#define TLT_BYE_PORT 7783
#define TLT_EARLY_PORT 7784
#define TLT_CLOSED_PORT 7789
#define TLT_SERVE_PORT 8443
#define TLT_PEER_NAME "pdi-tlt-peer"
#define TLT_CA "/etc/tlt/ca.crt"
#define TLT_CERT "/etc/tlt/server.crt"
#define TLT_KEY "/etc/tlt/server.key"

static uint16_t s_pass = 0;
static uint16_t s_fail = 0;
static uint32_t s_heap0 = 0;

static void check(bool ok, const char *name, int32_t detail)
{
  if (ok) s_pass++; else s_fail++;
  Serial.printf("TLT %s %s rc=%d heap=%u\n", ok ? "PASS" : "FAIL", name, (int)detail, (unsigned)__i_dvc_ctrl.get_free_heap());
}

static void serve()
{
  __task_scheduler.run();
  __i_dvc_ctrl.yield();
  __i_cooperative_scheduler.tick_from_loop();
}

static void pause(uint32_t ms)
{
  uint32_t at = millis();
  while (millis() - at < ms) {
    serve();
    __i_dvc_ctrl.wait(1);
  }
}

static bool readLine(char *buf, uint16_t size, uint32_t wait_ms)
{
  uint16_t n = 0;
  uint32_t at = millis();
  while (millis() - at < wait_ms) {
    while (Serial.available() > 0) {
      char c = (char)Serial.read();
      if ('\r' == c) continue;
      if ('\n' == c) {
        buf[n] = '\0';
        return true;
      }
      if (n + 1 < size) buf[n++] = c;
    }
    delay(1);
  }
  buf[n] = '\0';
  return false;
}

static bool receiveFile(const char *path)
{
  char line[160];
  while (Serial.available() > 0) Serial.read();
  Serial.printf("TLT FILE? %s\n", path);
  bool first = true;
  while (readLine(line, sizeof(line), 20000)) {
    if (0 == strcmp(line, ".")) return true;
    uint32_t len = strlen(line);
    line[len++] = '\n';
    line[len] = '\0';
    if (__i_fs.writeFile(path, line, len, !first) <= 0) return false;
    first = false;
    Serial.printf("TLT OK\n");
  }
  return false;
}

static bool writeAll(iClientInterface *c, const uint8_t *data, uint32_t size)
{
  uint32_t sent = 0;
  uint32_t at = millis();
  while (sent < size && millis() - at < 10000) {
    int32_t n = c->write(data + sent, size - sent);
    if (n > 0) sent += (uint32_t)n; else pause(2);
  }
  return sent == size;
}

static uint32_t readExact(iClientInterface *c, uint8_t *buf, uint32_t size, uint32_t wait_ms)
{
  uint32_t got = 0;
  uint32_t at = millis();
  while (got < size && millis() - at < wait_ms) {
    if (c->available() > 0) {
      int32_t n = c->read(buf + got, size - got);
      if (n > 0) got += (uint32_t)n;
    } else {
      pause(1);
    }
  }
  return got;
}

static bool echoRound(iClientInterface *c, uint32_t size)
{
  uint8_t *out = pdiutil::safe_new_array<uint8_t>(size);
  uint8_t *in = pdiutil::safe_new_array<uint8_t>(size);
  bool ok = (nullptr != out && nullptr != in);
  if (ok) {
    for (uint32_t i = 0; i < size; i++) out[i] = (uint8_t)(i * 31 + size);
    ok = writeAll(c, out, size) && readExact(c, in, size, 15000) == size && 0 == memcmp(out, in, size);
  }
  pdiutil::safe_delete_array(out);
  pdiutil::safe_delete_array(in);
  return ok;
}

static int32_t heapBackWithin(uint32_t before, uint32_t slack, uint32_t wait_ms)
{
  uint32_t at = millis();
  while (__i_dvc_ctrl.get_free_heap() + slack < before) {
    if (millis() - at >= wait_ms) return -1;
    pause(500);
  }
  return (int32_t)(millis() - at);
}

static iTlsClientInterface *client(const char *ca, bool verify, const char *sni, uint32_t timeout)
{
  iTlsClientInterface *c = __i_instance.getNewTlsClientInstance();
  if (nullptr == c) return nullptr;
  c->setCertificateAuthorityPath(ca);
  c->setVerifyPeer(verify);
  c->setSNIHostname(sni);
  c->setTimeout(timeout);
  return c;
}

static void dumpFile(const char *path, uint32_t limit)
{
  uint32_t total = 0;
  Serial.printf("TLT DUMP %s\n", path);
  __i_fs.readFile(path, limit, [&](char *d, uint32_t n) -> bool {
    for (uint32_t i = 0; i < n; i++) Serial.write(d[i]);
    total += n;
    return true;
  });
  Serial.printf("\nTLT DUMPED %s %u\n", path, (unsigned)total);
}

static void clockSteps()
{
  char line[24];
  Serial.printf("TLT TIME?\n");
  bool given = readLine(line, sizeof(line), 20000);
  struct timeval now = {(time_t)strtoul(line, nullptr, 10), 0};
  settimeofday(&now, nullptr);
  check(given && time(nullptr) > 1700000000, "clock.set_from_the_pc", (int32_t)time(nullptr));

  iTlsClientInterface *c = client(TLT_CA, true, TLT_PEER_NAME, 8000);
  int16_t rc = c->connect((const uint8_t *)TLT_PC_IP, TLT_EARLY_PORT);
  check(rc < 0 && 0 == c->connected(), "client.a_peer_certificate_not_yet_valid_is_refused", rc);
  pdiutil::safe_delete(c);
}

static void clientSteps()
{
  iTlsClientInterface *c = client(TLT_CA, true, TLT_PEER_NAME, 8000);
  int16_t rc = (nullptr != c) ? c->connect((const uint8_t *)TLT_PC_IP, TLT_ECHO_PORT) : -1;
  check(0 == rc && c->connected() > 0, "client.verified_handshake", rc);
  if (0 == rc) {
    check(echoRound(c, 1), "client.echo_1", 1);
    check(echoRound(c, 1000), "client.echo_1000", 1000);
    check(echoRound(c, 1500), "client.echo_1500", 1500);
    check(c->getRemotePort() == TLT_ECHO_PORT, "client.remote_port", c->getRemotePort());
    check(c->isSecure(), "client.is_secure", 1);
  }
  pdiutil::safe_delete(c);

  c = client(TLT_CA, true, TLT_PEER_NAME, 8000);
  rc = c->connect((const uint8_t *)TLT_PC_IP, TLT_BYE_PORT);
  uint8_t bye[3] = {0, 0, 0};
  uint32_t got = (0 == rc) ? readExact(c, bye, 3, 8000) : 0;
  uint32_t at = millis();
  while (0 == rc && c->connected() > 0 && millis() - at < 8000) pause(5);
  check(0 == rc && 3 == got && 0 == memcmp(bye, "bye", 3) && 0 == c->connected(), "client.peer_close_notify_ends_after_data", rc);
  pdiutil::safe_delete(c);

  c = client(TLT_CA, true, "wrong-name", 8000);
  rc = c->connect((const uint8_t *)TLT_PC_IP, TLT_ECHO_PORT);
  check(rc < 0 && 0 == c->connected(), "client.name_mismatch_refused", rc);
  pdiutil::safe_delete(c);

  c = client(TLT_CERT, true, TLT_PEER_NAME, 8000);
  rc = c->connect((const uint8_t *)TLT_PC_IP, TLT_ECHO_PORT);
  check(rc < 0 && 0 == c->connected(), "client.untrusted_ca_refused", rc);
  pdiutil::safe_delete(c);

  c = client("", true, TLT_PEER_NAME, 8000);
  rc = c->connect((const uint8_t *)TLT_PC_IP, TLT_ECHO_PORT);
  check(PDI_ERR_INVALID_ARG == rc, "client.verify_without_ca_is_invalid", rc);
  pdiutil::safe_delete(c);

  c = client("", false, "", 8000);
  rc = c->connect((const uint8_t *)TLT_PC_IP, TLT_ECHO_PORT);
  check(0 == rc && echoRound(c, 64), "client.unverified_handshake_echo", rc);
  pdiutil::safe_delete(c);

  c = client(TLT_CA, true, TLT_PEER_NAME, 3000);
  at = millis();
  rc = c->connect((const uint8_t *)TLT_PC_IP, TLT_SILENT_PORT);
  uint32_t took = millis() - at;
  check(PDI_ERR_TIMEOUT == rc && took < 5000, "client.silent_server_times_out", rc);
  pdiutil::safe_delete(c);

  c = client(TLT_CA, true, TLT_PEER_NAME, 3000);
  at = millis();
  rc = c->connect((const uint8_t *)TLT_PC_IP, TLT_CLOSED_PORT);
  took = millis() - at;
  check(rc < 0 && took < 5000, "client.closed_port_fails", rc);
  pdiutil::safe_delete(c);

  pause(500);
  uint32_t before = __i_dvc_ctrl.get_free_heap();
  bool all = true;
  for (int i = 0; i < 8 && all; i++) {
    c = client(TLT_CA, true, TLT_PEER_NAME, 8000);
    rc = c->connect((const uint8_t *)TLT_PC_IP, TLT_ECHO_PORT);
    all = (0 == rc) && echoRound(c, 32);
    pdiutil::safe_delete(c);
    pause(200);
  }
  check(all, "client.eight_connections_in_a_row", rc);
  int32_t took_ms = heapBackWithin(before, 1024, 130000);
  check(took_ms >= 0, "client.repeated_connections_return_the_heap", took_ms);
}

static iClientInterface *acceptWithin(iTlsServerInterface *srv, uint32_t wait_ms)
{
  uint32_t at = millis();
  while (millis() - at < wait_ms) {
    if (srv->hasClient()) {
      iClientInterface *c = srv->accept();
      if (nullptr != c) return c;
    }
    pause(2);
  }
  return nullptr;
}

static uint32_t echoUntilClosed(iClientInterface *c, uint32_t wait_ms)
{
  uint8_t buf[256];
  uint32_t echoed = 0;
  uint32_t at = millis();
  while (millis() - at < wait_ms) {
    int32_t avail = c->available();
    if (avail > 0) {
      int32_t n = c->read(buf, sizeof(buf));
      if (n > 0 && writeAll(c, buf, (uint32_t)n)) echoed += (uint32_t)n;
      continue;
    }
    if (c->connected() <= 0) break;
    pause(1);
  }
  return echoed;
}

static void serverSteps()
{
  iTlsServerInterface *srv = __i_instance.getNewTlsServerInstance();
  check(nullptr != srv, "server.made", 0);
  if (nullptr == srv) return;
  check(PDI_ERR_INVALID_ARG == srv->begin(TLT_SERVE_PORT), "server.refuses_to_listen_without_a_certificate", 0);
  srv->setServerCertificatePath(TLT_CERT);
  srv->setServerPrivateKeyPath(TLT_KEY);
  int32_t rc = srv->begin(TLT_SERVE_PORT);
  check(PDI_OK == rc, "server.listens", rc);

  Serial.printf("TLT SERVE echo\n");
  iClientInterface *c = acceptWithin(srv, 20000);
  uint32_t echoed = (nullptr != c) ? echoUntilClosed(c, 20000) : 0;
  check(nullptr != c && 4000 == echoed, "server.echoes_a_client", (int32_t)echoed);
  pdiutil::safe_delete(c);

  Serial.printf("TLT SERVE garbage\n");
  c = acceptWithin(srv, 20000);
  uint32_t at = millis();
  while (nullptr != c && c->connected() > 0 && millis() - at < 10000) {
    uint8_t b;
    c->read(&b, 1);
    pause(5);
  }
  check(nullptr != c && 0 == c->connected(), "server.a_client_that_speaks_no_tls_is_dropped", 0);
  pdiutil::safe_delete(c);

  for (int i = 0; i < 2; i++) {
    Serial.printf("TLT SERVE again%d\n", i);
    c = acceptWithin(srv, 20000);
    echoed = (nullptr != c) ? echoUntilClosed(c, 20000) : 0;
    check(nullptr != c && 64 == echoed, i ? "server.second_client_after_the_first" : "server.first_client_again", (int32_t)echoed);
    pdiutil::safe_delete(c);
  }
  srv->close();
  pdiutil::safe_delete(srv);
}

void setup()
{
  Serial.begin(115200);
  delay(500);
#ifdef ENABLE_CONTEXTUAL_EXECUTION
  __task_scheduler.initLock();
  __utl_event.initLock();
  __i_fs.initLock();
  __log_manager.initLock();
#endif
  __utl_event.begin(&__i_dvc_ctrl);
  __task_scheduler.setUtilityInterface(&__i_dvc_ctrl);
  __task_scheduler.setMaxTasksLimit(MAX_SCHEDULABLE_TASKS);
  __log_manager.init(__i_dvc_ctrl.getTerminal());
  __i_fs.mount(FILE_SEPARATOR, &__i_rootfs, "rootfs", VFS_TYPE_LITTLEFS);
  if (PDI_OK != __i_fs.init()) {
    Serial.printf("TLT END pass=0 fail=1 start-failed fs\n");
    return;
  }

  char ssid[64];
  char pass[80];
  Serial.printf("TLT WIFI?\n");
  bool given = readLine(ssid, sizeof(ssid), 60000) && readLine(pass, sizeof(pass), 20000);
  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, pass);
  memset(pass, 0, sizeof(pass));
  uint32_t at = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - at < 30000) delay(100);
  if (!given || WiFi.status() != WL_CONNECTED) {
    Serial.printf("TLT END pass=0 fail=1 start-failed wifi\n");
    return;
  }
  Serial.printf("TLT IP %s\n", WiFi.localIP().toString().c_str());

  __i_fs.createDirectory("/etc");
  __i_fs.createDirectory("/etc/tlt");
  __i_fs.deleteFile(SYSLOG_FILE_ERROR);
  if (!receiveFile(TLT_CA) || !receiveFile(TLT_CERT) || !receiveFile(TLT_KEY)) {
    Serial.printf("TLT END pass=0 fail=1 start-failed files\n");
    return;
  }
  pause(1000);
  s_heap0 = __i_dvc_ctrl.get_free_heap();
  Serial.printf("TLT START heap=%u\n", (unsigned)s_heap0);

  clockSteps();
  dumpFile(TLT_CA, 2048);
#if defined(ESP8266)
  {
    br_x509_trust_anchor *ta = nullptr;
    size_t n = 0;
    bool ok = TlsCryptoLoader::loadTrustAnchors(TLT_CA, ta, n);
    Serial.printf("TLT DIAG anchors ok=%d n=%u flags=%d type=%d dn=%u time=%u\n", ok, (unsigned)n, n ? (int)ta[0].flags : -1,
                  n ? (int)ta[0].pkey.key_type : -1, n ? (unsigned)ta[0].dn.len : 0, (unsigned)time(nullptr));
    if (ok) TlsCryptoLoader::freeTrustAnchors(ta, n);
  }
#endif
  clientSteps();
  dumpFile(SYSLOG_FILE_ERROR, 3000);
  __i_fs.deleteFile(SYSLOG_FILE_ERROR);
#if defined(ESP8266)
  {
    br_x509_certificate *chain = nullptr;
    size_t count = 0;
    uint8_t *backing = nullptr;
    bool cert = TlsCryptoLoader::loadCertChain(TLT_CERT, chain, count, backing);
    if (cert) TlsCryptoLoader::freeCertChain(chain, count, backing);
    br_skey_decoder_context *skey = pdiutil::safe_new<br_skey_decoder_context>();
    bool key = (nullptr != skey) && TlsCryptoLoader::loadPrivateKey(TLT_KEY, *skey);
    Serial.printf("TLT DIAG server cert=%d key=%d keytype=%d heap=%u\n", cert, key, key ? br_skey_decoder_key_type(skey) : -1,
                  (unsigned)__i_dvc_ctrl.get_free_heap());
    pdiutil::safe_delete(skey);
  }
  dumpFile(TLT_KEY, 1024);
#endif
  serverSteps();
  dumpFile(SYSLOG_FILE_ERROR, 3000);

  int32_t back_ms = heapBackWithin(s_heap0, 2048, 130000);
  check(back_ms >= 0, "heap.returns_after_every_step", back_ms);
  Serial.printf("TLT END pass=%u fail=%u\n", s_pass, s_fail);
}

void loop()
{
  serve();
}
