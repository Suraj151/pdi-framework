/* posixnettest: the stock PdiStack sketch plus the POSIX layer's phase 2 calls on
 * the board's own network, with the PC as the peer.
 * Steps run one per loop pass so the loop keeps serving. Lines start "PXN".
 * PXN_PC_IP is the PC's address, given by the build; tests/board/run_board.py builds, uploads, reads it and plays the peer. */

#include <PdiStack.h>
#include <posix/pdi_posix.h>
#include <stdio.h>

#ifndef PXN_PC_IP
#define PXN_PC_IP "10.226.172.217"
#endif

static uint32_t s_boot = 0;
static uint32_t s_since = 0;
static uint8_t s_step = 0;
static uint16_t s_pass = 0;
static uint16_t s_fail = 0;
static int s_listener = -1;
static int s_conn = -1;
static int s_udp = -1;
static int s_client = -1;
static uint32_t s_heap = 0;
static char s_buf[64];
static uint16_t s_len = 0;

static void check(bool ok, const char *name)
{
  if (ok) s_pass++; else s_fail++;
  Serial.printf("PXN %s %s errno=%d\n", ok ? "PASS" : "FAIL", name, pdi_errno);
}

static struct pdi_sockaddr_in addrOf(const char *ip, uint16_t port)
{
  struct pdi_sockaddr_in in;
  memset(&in, 0, sizeof(in));
  in.sin_family = PDI_AF_INET;
  in.sin_port = pdi_htons(port);
  pdi_inet_pton(PDI_AF_INET, ip, &in.sin_addr.s_addr);
  return in;
}

static void next(uint8_t step)
{
  s_step = step;
  s_since = millis();
  s_len = 0;
}

static void basics()
{
  uint8_t ip[4];
  char text[PDI_INET_ADDRSTRLEN];
  check(1 == pdi_inet_pton(PDI_AF_INET, "192.168.4.1", ip) && 0 == strcmp(pdi_inet_ntop(PDI_AF_INET, ip, text, sizeof(text)), "192.168.4.1"), "inet.text");
  check(0 == pdi_inet_pton(PDI_AF_INET, "256.1.1.1", ip), "inet.bad");
  struct pdi_addrinfo *res = nullptr;
  check(0 == pdi_getaddrinfo(PXN_PC_IP, "7778", nullptr, &res) && nullptr != res && 7778 == pdi_ntohs(((struct pdi_sockaddr_in *)res->ai_addr)->sin_port), "netdb.numeric");
  pdi_freeaddrinfo(res);
  check(PDI_EAI_SERVICE == pdi_getaddrinfo(PXN_PC_IP, "http", nullptr, &res), "netdb.service");
  check(-1 == pdi_socket(PDI_AF_INET, 9, 0) && EPROTOTYPE == pdi_errno, "socket.type");
}

void setup() {
  PdiStack.initialize();
  s_boot = millis();
}

void loop() {
  PdiStack.serve();
  uint32_t now = millis();
  switch (s_step) {
  case 0:
    if (now - s_boot > 20000) {
      s_heap = __i_dvc_ctrl.get_free_heap();
      basics();
      s_listener = pdi_socket(PDI_AF_INET, PDI_SOCK_STREAM, 0);
      struct pdi_sockaddr_in any = addrOf("0.0.0.0", 7777);
      check(s_listener >= 3 && 0 == pdi_bind(s_listener, (struct pdi_sockaddr *)&any, sizeof(any)) && 0 == pdi_listen(s_listener, 2), "tcp.listen");
      Serial.printf("PXN LISTEN 7777\n");
      next(1);
    }
    break;
  case 1: {
    struct pdi_pollfd w = { s_listener, PDI_POLLIN, 0 };
    if (1 == pdi_poll(&w, 1, 0) && (w.revents & PDI_POLLIN)) {
      struct pdi_sockaddr_in peer;
      pdi_socklen_t plen = sizeof(peer);
      s_conn = pdi_accept(s_listener, (struct pdi_sockaddr *)&peer, &plen);
      check(s_conn >= 3 && sizeof(peer) == plen, "tcp.accept");
      next(2);
    } else if (now - s_since > 30000) {
      check(false, "tcp.accept");
      next(3);
    }
    break;
  }
  case 2: {
    pdi_ssize_t got = pdi_recv(s_conn, s_buf + s_len, sizeof(s_buf) - 1 - s_len, 0);
    if (got > 0) s_len += got;
    if (s_len >= 5 && 0 == memcmp(s_buf, "hello", 5)) {
      check(5 == pdi_send(s_conn, s_buf, 5, 0), "tcp.echo");
      next(21);
    } else if (now - s_since > 10000) {
      check(false, "tcp.echo");
      next(21);
    }
    break;
  }
  case 21:
    if (now - s_since > 1000) {
      char b[4];
      check(0 == pdi_recv(s_conn, b, sizeof(b), 0) || EAGAIN == pdi_errno, "tcp.peerclose");
      check(0 == pdi_close(s_conn) && 0 == pdi_close(s_listener), "tcp.close");
      next(3);
    }
    break;
  case 3: {
    s_udp = pdi_socket(PDI_AF_INET, PDI_SOCK_DGRAM, 0);
    struct pdi_sockaddr_in any = addrOf("0.0.0.0", 7779);
    check(s_udp >= 3 && 0 == pdi_bind(s_udp, (struct pdi_sockaddr *)&any, sizeof(any)), "udp.bind");
    Serial.printf("PXN UDP 7779\n");
    next(4);
    break;
  }
  case 4: {
    struct pdi_sockaddr_in from;
    pdi_socklen_t flen = sizeof(from);
    pdi_ssize_t got = pdi_recvfrom(s_udp, s_buf, sizeof(s_buf) - 1, 0, (struct pdi_sockaddr *)&from, &flen);
    if (got > 0) {
      s_buf[got] = '\0';
      check(0 == strcmp(s_buf, "udp-ping"), "udp.recvfrom");
      check(8 == pdi_sendto(s_udp, "udp-pong", 8, 0, (struct pdi_sockaddr *)&from, flen), "udp.sendto");
      check(0 == pdi_close(s_udp), "udp.close");
      next(5);
    } else if (now - s_since > 30000) {
      check(false, "udp.recvfrom");
      pdi_close(s_udp);
      next(5);
    }
    break;
  }
  case 5: {
    s_client = pdi_socket(PDI_AF_INET, PDI_SOCK_STREAM, 0);
    struct pdi_sockaddr_in pc = addrOf(PXN_PC_IP, 7778);
    check(0 == pdi_connect(s_client, (struct pdi_sockaddr *)&pc, sizeof(pc)), "tcp.connect");
    check(10 == pdi_send(s_client, "from-board", 10, 0), "tcp.send");
    next(6);
    break;
  }
  case 6: {
    pdi_ssize_t got = pdi_recv(s_client, s_buf + s_len, sizeof(s_buf) - 1 - s_len, 0);
    if (got > 0) s_len += got;
    if (s_len >= 3) {
      check(0 == memcmp(s_buf, "ack", 3), "tcp.reply");
      check(0 == pdi_close(s_client), "tcp.clientclose");
      next(7);
    } else if (now - s_since > 10000) {
      check(false, "tcp.reply");
      pdi_close(s_client);
      next(7);
    }
    break;
  }
  case 7: {
    s_client = pdi_socket(PDI_AF_INET, PDI_SOCK_STREAM, 0);
    pdi_fcntl(s_client, F_SETFL, O_NONBLOCK);
    struct pdi_sockaddr_in closed = addrOf(PXN_PC_IP, 7781);
    int rc = pdi_connect(s_client, (struct pdi_sockaddr *)&closed, sizeof(closed));
    check(-1 == rc && EINPROGRESS == pdi_errno, "tcp.nbconnect");
    next(8);
    break;
  }
  case 8: {
    struct pdi_pollfd w = { s_client, PDI_POLLOUT, 0 };
    pdi_poll(&w, 1, 0);
    if (w.revents & PDI_POLLERR) {
      int err = 0;
      pdi_socklen_t len = sizeof(err);
      pdi_getsockopt(s_client, PDI_SOL_SOCKET, PDI_SO_ERROR, &err, &len);
      check(ETIMEDOUT == err && (now - s_since) >= 2900, "tcp.nbfail");
      pdi_close(s_client);
      next(9);
    } else if (now - s_since > 8000) {
      check(false, "tcp.nbfail");
      pdi_close(s_client);
      next(9);
    }
    break;
  }
  case 9:
    if (now - s_since > 2000) {
      uint32_t after = __i_dvc_ctrl.get_free_heap();
      Serial.printf("PXN HEAP before=%u after=%u\n", s_heap, after);
      Serial.printf("PXN END pass=%u fail=%u\n", s_pass, s_fail);
      next(10);
    }
    break;
  default:
    break;
  }
}
