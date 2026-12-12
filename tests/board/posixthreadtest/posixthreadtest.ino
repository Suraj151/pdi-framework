/* posixthreadtest: the stock PdiStack sketch plus the POSIX layer's phase 3 calls
 * with real cooperative threads, and two tasks on their own preemptive contexts
 * calling the layer at once, twice, so the heap after each run can be compared. The loop keeps serving between steps, which is when threads run.
 * Lines start "PXH"; tests/board/run_board.py builds, uploads and reads it. */

#include <PdiStack.h>
#include <posix/pdi_posix.h>
#include <stdio.h>

static uint32_t s_boot = 0;
static uint8_t s_step = 0;
static uint8_t s_runs = 0;
static uint32_t s_since = 0;
static uint16_t s_pass = 0;
static uint16_t s_fail = 0;
static uint32_t s_loops = 0;
static uint32_t s_heap = 0;

static pdi_pthread_t s_t;
static pdi_pthread_mutex_t s_m = PDI_PTHREAD_MUTEX_INITIALIZER;
static pdi_pthread_cond_t s_c = PDI_PTHREAD_COND_INITIALIZER;
static volatile int s_shared = 0;
static pdi_sem_t s_sem;
static pdi_pthread_key_t s_key;
static volatile int s_dtor = 0;
static int s_fd = -1;
static pdi_mqd_t s_q = PDI_MQD_FAILED;
static pdi_mqd_t s_r = PDI_MQD_FAILED;
static volatile int s_pre_flag[2];
static volatile int s_pre_bad[2];
static int s_loop_errno_bad = 0;

static void check(bool ok, const char *name)
{
  if (ok) s_pass++; else s_fail++;
  Serial.printf("PXH %s %s\n", ok ? "PASS" : "FAIL", name);
}

static void *sum(void *arg)
{
  intptr_t n = (intptr_t)arg, total = 0;
  for (intptr_t i = 1; i <= n; i++) { total += i; if (0 == i % 10) pdi_sched_yield(); }
  return (void *)total;
}

static void *ownErrno(void *)
{
  pdi_open("/no/such/pxh", O_RDONLY);
  pdi_sched_yield();
  return (void *)(intptr_t)pdi_errno;
}

static void *sleeper(void *)
{
  struct pdi_timespec a, b, req = { 0, 200000000 };
  pdi_clock_gettime(PDI_CLOCK_MONOTONIC, &a);
  int rc = pdi_nanosleep(&req, nullptr);
  pdi_clock_gettime(PDI_CLOCK_MONOTONIC, &b);
  int64_t ms = (b.tv_sec - a.tv_sec) * 1000 + (b.tv_nsec - a.tv_nsec) / 1000000;
  Serial.printf("PXH sleeper rc=%d errno=%d ms=%d a=%d.%09d b=%d.%09d\n", rc, pdi_errno, (int)ms, (int)a.tv_sec, (int)a.tv_nsec, (int)b.tv_sec, (int)b.tv_nsec);
  int64_t us = (b.tv_sec - a.tv_sec) * 1000000 + (b.tv_nsec - a.tv_nsec) / 1000;
  return (void *)(intptr_t)((0 == rc && us >= 200000) ? ms : -1);
}

static void *waiter(void *)
{
  pdi_pthread_mutex_lock(&s_m);
  while (0 == s_shared) pdi_pthread_cond_wait(&s_c, &s_m);
  int seen = s_shared;
  pdi_pthread_mutex_unlock(&s_m);
  return (void *)(intptr_t)seen;
}

static void *semWaiter(void *)
{
  return (void *)(intptr_t)pdi_sem_wait(&s_sem);
}

static void *mqEcho(void *)
{
  char buf[PDI_POSIX_MQ_MSGSIZE];
  unsigned prio = 0;
  int32_t got = pdi_mq_receive(s_q, buf, sizeof(buf), &prio);
  if (got > 0) pdi_mq_send(s_r, buf, got, prio);
  return (void *)(intptr_t)got;
}

static void deep(int level)
{
  if (0 == level) pdi_pthread_exit((void *)77);
  deep(level - 1);
}

static void *exiter(void *)
{
  deep(5);
  return (void *)1;
}

static void keyDtor(void *v)
{
  s_dtor += (int)(intptr_t)v;
}

static void *keyed(void *)
{
  pdi_pthread_setspecific(s_key, (void *)5);
  return (void *)(intptr_t)(pdi_pthread_getspecific(s_key) == (void *)5);
}

static void *writer(void *)
{
  return (void *)(intptr_t)pdi_write(s_fd, "thread wrote", 12);
}

static void *poller(void *)
{
  int u = pdi_socket(PDI_AF_INET, PDI_SOCK_DGRAM, 0);
  struct pdi_pollfd w = { u, PDI_POLLIN, 0 };
  uint32_t start = millis();
  int rc = pdi_poll(&w, 1, 300);
  uint32_t took = millis() - start;
  pdi_close(u);
  return (void *)(intptr_t)((0 == rc && took >= 300) ? (int)took : -1);
}

static void *detachedOne(void *)
{
  pdi_sched_yield();
  return nullptr;
}

static void preemptiveBody(int i)
{
  int bad = 0;
  pdiutil::task_id_t self = __task_scheduler.runningContextTaskId();
  char path[24];
  snprintf(path, sizeof(path), "/pxh-pre%d.txt", i);
  for (int n = 0; n < 30; n++) {
    pdi_errno = 0;
    pdi_open("/no/such/pxh-pre", O_RDONLY);
    if (ENOENT != pdi_errno) bad++;
    if (pdi_getpid() != (pdi_pid_t)self) bad++;
    int fd = pdi_open(path, O_CREAT | O_WRONLY | O_TRUNC, 0644);
    if (fd < 3 || 4 != pdi_write(fd, "pre!", 4) || 0 != pdi_close(fd)) bad++;
  }
  s_pre_bad[i] = bad;
  s_pre_flag[i] = 1;
}

static bool startPreemptive(int i)
{
  pdiutil::task_id_t id = __task_scheduler.register_task([i]() { preemptiveBody(i); });
  return id >= 0 && 0 == __task_scheduler.scheduleUnderExecSched(&__i_preemptive_scheduler, id, TASK_MODE_PREEMPTIVE, 4096);
}

static bool joined(void **ret)
{
  int rc = pdi_pthread_join(s_t, ret);
  if (EAGAIN == rc) return false;
  if (0 != rc) { Serial.printf("PXH join rc=%d\n", rc); *ret = (void *)(intptr_t)-999; }
  return true;
}

static void next(uint8_t step) { s_step = step; s_since = millis(); s_loops = 0; }

void setup() {
  PdiStack.initialize();
  s_boot = millis();
}

void loop() {
  PdiStack.serve();
  s_loops++;
  void *ret = nullptr;
  switch (s_step) {
  case 0:
    if (millis() - s_boot > 20000u + 5000u * s_runs) {
      s_heap = __i_dvc_ctrl.get_free_heap();
      check(0 == pdi_pthread_create(&s_t, nullptr, sum, (void *)100), "create");
      next(1);
    }
    break;
  case 1:
    if (joined(&ret)) { check(5050 == (intptr_t)ret, "join.result"); pdi_errno = 0; pdi_pthread_create(&s_t, nullptr, ownErrno, nullptr); next(2); }
    break;
  case 2:
    if (joined(&ret)) { check(ENOENT == (intptr_t)ret && 0 == pdi_errno, "errno.ownthread"); pdi_pthread_create(&s_t, nullptr, sleeper, nullptr); next(3); }
    break;
  case 3:
    if (joined(&ret)) { Serial.printf("PXH sleep ret=%d loops=%u\n", (int)(intptr_t)ret, s_loops); check((intptr_t)ret >= 200 && s_loops > 5, "sleep.loopruns"); s_shared = 0; pdi_pthread_create(&s_t, nullptr, waiter, nullptr); next(4); }
    break;
  case 4:
    if (millis() - s_since > 100 && 0 == s_shared) {
      pdi_pthread_mutex_lock(&s_m); s_shared = 42; pdi_pthread_cond_signal(&s_c); pdi_pthread_mutex_unlock(&s_m);
    }
    if (0 != s_shared && joined(&ret)) { check(42 == (intptr_t)ret, "cond.handoff"); pdi_sem_init(&s_sem, 0, 0); pdi_pthread_create(&s_t, nullptr, semWaiter, nullptr); next(5); }
    break;
  case 5:
    if (millis() - s_since > 100 && 0 == s_sem.value && 5 == s_loops % 50) pdi_sem_post(&s_sem);
    if (joined(&ret)) {
      check(0 == (intptr_t)ret, "sem.wait");
      pdi_sem_destroy(&s_sem);
      s_q = pdi_mq_open("/pxhq", O_RDWR | O_CREAT);
      s_r = pdi_mq_open("/pxhr", O_RDWR | O_CREAT | O_NONBLOCK);
      pdi_pthread_create(&s_t, nullptr, mqEcho, nullptr);
      next(6);
    }
    break;
  case 6:
    if (millis() - s_since > 100 && 0 == s_shared % 2) { pdi_mq_send(s_q, "ping", 4, 3); s_shared = 1; }
    if (joined(&ret)) {
      char buf[PDI_POSIX_MQ_MSGSIZE];
      unsigned prio = 0;
      check(4 == (intptr_t)ret && 4 == pdi_mq_receive(s_r, buf, sizeof(buf), &prio) && 0 == memcmp(buf, "ping", 4) && 3 == prio, "mq.echo");
      pdi_mq_close(s_q); pdi_mq_close(s_r); pdi_mq_unlink("/pxhq"); pdi_mq_unlink("/pxhr");
      s_shared = 0;
      pdi_pthread_create(&s_t, nullptr, exiter, nullptr);
      next(7);
    }
    break;
  case 7:
    if (joined(&ret)) {
      check(77 == (intptr_t)ret, "exit.nested");
      if (0 == s_runs) pdi_pthread_key_create(&s_key, keyDtor);
      s_dtor = 0;
      pdi_pthread_create(&s_t, nullptr, keyed, nullptr);
      next(8);
    }
    break;
  case 8:
    if (joined(&ret)) {
      check(1 == (intptr_t)ret && 5 == s_dtor && nullptr == pdi_pthread_getspecific(s_key), "key.dtor");
      s_fd = pdi_open("/pxh_shared.txt", O_CREAT | O_RDWR | O_TRUNC);
      pdi_pthread_create(&s_t, nullptr, writer, nullptr);
      next(9);
    }
    break;
  case 9:
    if (joined(&ret)) {
      char buf[16] = {0};
      pdi_lseek(s_fd, 0, SEEK_SET);
      check(12 == (intptr_t)ret && 12 == pdi_read(s_fd, buf, sizeof(buf)) && 0 == memcmp(buf, "thread wrote", 12), "fd.shared");
      pdi_close(s_fd);
      pdi_unlink("/pxh_shared.txt");
      pdi_pthread_create(&s_t, nullptr, poller, nullptr);
      next(10);
    }
    break;
  case 10:
    if (joined(&ret)) {
      check((intptr_t)ret >= 300 && s_loops > 5, "poll.waits");
      pdi_pthread_attr_t attr;
      pdi_pthread_attr_init(&attr);
      pdi_pthread_attr_setdetachstate(&attr, PDI_PTHREAD_CREATE_DETACHED);
      pdi_pthread_t d;
      check(0 == pdi_pthread_create(&d, &attr, detachedOne, nullptr) && EINVAL == pdi_pthread_join(d, nullptr), "detached");
      s_pre_flag[0] = s_pre_flag[1] = 0;
      s_loop_errno_bad = 0;
      check(startPreemptive(0) && startPreemptive(1), "preemptive.start");
      next(13);
    }
    break;
  case 13:
    pdi_errno = 0;
    pdi_sched_yield();
    if (0 != pdi_errno) s_loop_errno_bad++;
    if (s_pre_flag[0] && s_pre_flag[1]) {
      Serial.printf("PXH preemptive bad=%d,%d loop_errno_bad=%d\n", (int)s_pre_bad[0], (int)s_pre_bad[1], s_loop_errno_bad);
      check(0 == s_pre_bad[0] && 0 == s_pre_bad[1], "preemptive.own_errno_pid_files");
      check(0 == s_loop_errno_bad, "preemptive.loop_errno_kept");
      pdi_unlink("/pxh-pre0.txt");
      pdi_unlink("/pxh-pre1.txt");
      next(11);
    } else if (millis() - s_since > 20000) {
      check(false, "preemptive.finished");
      next(11);
    }
    break;
  case 11:
    if (millis() - s_since > 2000) {
      uint32_t after = __i_dvc_ctrl.get_free_heap();
      s_runs++;
      Serial.printf("PXH RUN %u pass=%u fail=%u heap_before=%u heap_after=%u\n", s_runs, s_pass, s_fail, s_heap, after);
      if (2 == s_runs) { Serial.printf("PXH END pass=%u fail=%u\n", s_pass, s_fail); next(12); }
      else next(0);
    }
    break;
  default:
    break;
  }
}
