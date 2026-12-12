/* threadsafe: the stock PdiStack sketch plus the host "threads" stress tests run on the
 * board. Preemptive tasks and the loop use one resource at once (files on /tmp and on
 * flash, event listeners, the task table, a database layout, the shared network client)
 * and every result is checked; a task ended while it waits for a lock must not keep
 * it, and one ended while it holds a lock, preemptive or cooperative, must finish that
 * work and let it go first; a lock keeps a cooperative and a preemptive task apart;
 * cooperative tasks waiting on a condition wake one at a time in order, then all;
 * the station is dropped and rejoined while tasks churn the task table and the
 * event listeners; then tasks are ended while they run. Built with
 * ENABLE_CONTEXTUAL_EXECUTION. Runs twice, so the heap after each run can be compared.
 * Lines start "TSF"; tests/board/run_board.py builds, uploads and reads it. */

#include <PdiStack.h>
#include <database/core/DbLayout.h>
#include <interface/pdi/modules/database/iDbStoreInterface.h>
#include <interface/pdi/threading/iCondvar.h>
#include <utility/TaskRecord.h>

#ifndef ENABLE_CONTEXTUAL_EXECUTION
#error "threadsafe needs ENABLE_CONTEXTUAL_EXECUTION"
#endif

#ifndef TSF_STACK
#define TSF_STACK 4096
#endif
#define TSF_TASKS 3
#define TSF_ROUNDS 60
#define TSF_LIMIT_MS 120000

static uint8_t s_step = 0, s_runs = 0;
static uint32_t s_since = 0, s_boot = 0, s_heap = 0;
static uint16_t s_pass = 0, s_fail = 0;
static volatile int s_done = 0, s_bad = 0, s_made = 0, s_next = 0, s_loopwork = 0;
static pdiutil::task_id_t s_pids[TSF_TASKS];

static void bump(volatile int &v)
{
  CRITICAL_SECTION_ENTER
  v = v + 1;
  CRITICAL_SECTION_EXIT
}

static int take()
{
  CRITICAL_SECTION_ENTER
  int n = s_next;
  s_next = n + 1;
  CRITICAL_SECTION_EXIT
  return n;
}

static void check(bool ok, const char *name)
{
  if (ok) s_pass++; else s_fail++;
  Serial.printf("TSF %s %s\n", ok ? "PASS" : "FAIL", name);
}

static bool start(CallBackVoidArgFn fn)
{
  s_done = 0; s_bad = 0; s_made = 0; s_next = 0; s_loopwork = 0;
  for (int i = 0; i < TSF_TASKS; i++) {
    s_pids[i] = __task_scheduler.register_task(fn);
  }
  for (int i = 0; i < TSF_TASKS; i++) {
    pdiutil::task_id_t pid = s_pids[i];
    if (pid < 0 || 0 != __task_scheduler.scheduleUnderExecSched(&__i_preemptive_scheduler, pid, TASK_MODE_PREEMPTIVE, TSF_STACK)) {
      Serial.printf("TSF start failed at task %d pid %d tasks %u of %u\n", i, (int)pid, (unsigned)__task_scheduler.getTaskCount(), (unsigned)MAX_SCHEDULABLE_TASKS);
      for (uint16_t k = 0; k < __task_scheduler.getTaskSlots(); k++) {
        task_t t;
        if (__task_scheduler.copyTaskByIndex(k, t)) Serial.printf("TSF slot %u id %d state %d mode %d attempts %d\n", k, (int)t.m_task_id, (int)t.m_state, (int)t.m_task_mode, (int)t.m_max_attempts);
      }
      return false;
    }
  }
  s_since = millis();
  return true;
}

static bool finished()
{
  if (s_done < TSF_TASKS && millis() - s_since <= TSF_LIMIT_MS) return false;
  uint32_t waited = millis();
  for (int i = 0; i < TSF_TASKS; i++) {
    task_state_t state;
    while (__task_scheduler.getTaskState(s_pids[i], state) && millis() - waited < 10000) PdiStack.serve();
  }
  return true;
}

static void fileRound(int who, int round, const char *dir)
{
  char path[40], want[120], got[128];
  snprintf(path, sizeof(path), "%s/tsf_%d_%d.txt", dir, who, round % 3);
  int len = snprintf(want, sizeof(want), "writer %d round %d ", who, round);
  while (len < 100) { want[len] = (char)('a' + (who + len) % 26); len++; }
  want[len] = '\0';
  if (len != __i_fs.writeFile(path, want, (uint32_t)len)) { bump(s_bad); return; }
  pdi_fhandle_t h = __i_fs.openFile(path, FILE_OPEN_READ);
  if (h < 0) { bump(s_bad); return; }
  int n = __i_fs.readFileHandle(h, got, sizeof(got));
  __i_fs.closeFile(h);
  if (n != len || 0 != memcmp(got, want, len)) bump(s_bad);
  if (PDI_OK != __i_fs.deleteFile(path)) bump(s_bad);
}

static void filesTask()
{
  int who = take();
  const char *dir = (0 == who % 2) ? "" : "/tmp";
  for (int r = 0; r < TSF_ROUNDS; r++) {
    fileRound(who, r, dir);
    if (0 == r % 4) __i_preemptive_scheduler.yield();
  }
  bump(s_done);
}

static volatile int s_heard = 0;

static void eventsTask()
{
  for (int r = 0; r < TSF_ROUNDS * 3; r++) {
    int16_t id = __utl_event.add_event_listener(EVENT_WIFI_STA_GOT_IP, [](void *) { bump(s_heard); });
    if (EVENT_LISTENER_ID_INVALID != id) {
      bump(s_made);
      __utl_event.remove_event_listener(id);
    }
    if (0 == r % 8) __i_preemptive_scheduler.yield();
  }
  bump(s_done);
}

static void tableTask()
{
  for (int r = 0; r < TSF_ROUNDS * 2; r++) {
    pdiutil::task_id_t id = __task_scheduler.register_task([]() {}, 50);
    if (id < 0) { __i_preemptive_scheduler.yield(); continue; }
    bump(s_made);
    __task_scheduler.setTaskName(id, "tsfchurn");
    __task_scheduler.setTaskPriority(id, (pdiutil::task_priority_t)(r % 50));
    task_t record;
    if (!__task_scheduler.copyTask(id, record) || record.m_task_id != id) bump(s_bad);
    __task_scheduler.remove_task(id);
    if (0 == r % 8) __i_preemptive_scheduler.yield();
  }
  bump(s_done);
}

static iTcpClientInterface *volatile s_client = nullptr;

static void clientTask()
{
  for (int r = 0; r < TSF_ROUNDS; r++) {
    iTcpClientInterface *got = __i_instance.getSharedTcpClientInstance();
    if (nullptr == got || got != s_client) bump(s_bad);
    bump(s_made);
    if (0 == r % 8) __i_preemptive_scheduler.yield();
  }
  bump(s_done);
}

static iMutex *s_mtx = nullptr;
static volatile int s_held = 0, s_release = 0, s_waiterGot = 0;
static pdiutil::task_id_t s_holder = -1, s_waiter = -1;

static void holderTask()
{
  s_mtx->lock();
  s_held = 1;
  while (!s_release) __i_preemptive_scheduler.yield();
  s_mtx->unlock();
  bump(s_done);
}

static void waiterTask()
{
  while (!s_held) __i_preemptive_scheduler.yield();
  s_mtx->lock();
  s_waiterGot = 1;
  s_mtx->unlock();
}

static bool startWaiter()
{
  s_done = 0; s_held = 0; s_release = 0; s_waiterGot = 0;
  s_mtx = __i_instance.getNewPreemptiveMutexInstance();
  if (nullptr == s_mtx) return false;
  s_holder = __task_scheduler.register_task(holderTask);
  s_waiter = __task_scheduler.register_task(waiterTask);
  if (s_holder < 0 || s_waiter < 0) return false;
  if (0 != __task_scheduler.scheduleUnderExecSched(&__i_preemptive_scheduler, s_holder, TASK_MODE_PREEMPTIVE, TSF_STACK)) return false;
  if (0 != __task_scheduler.scheduleUnderExecSched(&__i_preemptive_scheduler, s_waiter, TASK_MODE_PREEMPTIVE, TSF_STACK)) return false;
  s_since = millis();
  return true;
}

static volatile int s_inside = 0, s_insideRounds = 0;
static volatile bool s_lockerCoop = false;
static pdiutil::task_id_t s_locker = -1;

static void lockerYield()
{
  if (s_lockerCoop) __i_cooperative_scheduler.yield(); else __i_preemptive_scheduler.yield();
}

static void lockerTask()
{
  for (;;) {
    s_mtx->lock();
    s_inside = 1;
    for (int k = 0; k < 5; k++) lockerYield();
    s_inside = 0;
    s_insideRounds++;
    s_mtx->unlock();
    lockerYield();
  }
}

static bool startLocker(bool coop)
{
  s_inside = 0; s_insideRounds = 0; s_lockerCoop = coop;
  s_mtx = __i_instance.getNewPreemptiveMutexInstance();
  if (nullptr == s_mtx) return false;
  s_locker = __task_scheduler.register_task(lockerTask);
  if (s_locker < 0) return false;
  if (coop) {
    if (0 != __task_scheduler.scheduleUnderExecSched(&__i_cooperative_scheduler, s_locker, TASK_MODE_COOPERATIVE, TSF_STACK)) return false;
  } else {
    if (0 != __task_scheduler.scheduleUnderExecSched(&__i_preemptive_scheduler, s_locker, TASK_MODE_PREEMPTIVE, TSF_STACK)) return false;
  }
  s_since = millis();
  return true;
}

static uint16_t s_baseline = 0;
static uint32_t s_flipAt = 0;
static int s_flips = 0;

static void churnTask()
{
  uint32_t until = millis() + 30000;
  while ((int32_t)(until - millis()) > 0) {
    pdiutil::task_id_t id = __task_scheduler.register_task([]() {}, 50);
    if (id >= 0) {
      bump(s_made);
      task_t record;
      if (!__task_scheduler.copyTask(id, record) || record.m_task_id != id) bump(s_bad);
      __task_scheduler.remove_task(id);
    }
    int16_t lid = __utl_event.add_event_listener(EVENT_WIFI_STA_GOT_IP, [](void *) { bump(s_heard); });
    if (EVENT_LISTENER_ID_INVALID != lid) __utl_event.remove_event_listener(lid);
    __i_preemptive_scheduler.yield();
  }
  bump(s_done);
}

static iConditionVar *s_cond = nullptr;
static volatile int s_items = 0, s_waiting = 0, s_woken = 0, s_order[2] = {-1, -1};
static pdiutil::task_id_t s_consumers[2] = {-1, -1};

static void consume(int me)
{
  s_mtx->lock();
  s_waiting++;
  while (0 == s_items) s_cond->wait(*s_mtx);
  s_items--;
  s_order[s_woken] = me;
  s_woken++;
  s_mtx->unlock();
}

static bool startConsumer(int me)
{
  s_consumers[me] = __task_scheduler.register_task([me]() { consume(me); });
  if (s_consumers[me] < 0) return false;
  return 0 == __task_scheduler.scheduleUnderExecSched(&__i_cooperative_scheduler, s_consumers[me], TASK_MODE_COOPERATIVE, TSF_STACK);
}

static volatile int s_occupied = 0;

static void exclusiveRounds(bool coop)
{
  for (int r = 0; r < TSF_ROUNDS; r++) {
    s_mtx->lock();
    if (s_occupied) bump(s_bad);
    s_occupied = 1;
    for (int k = 0; k < 3; k++) { if (coop) __i_cooperative_scheduler.yield(); else __i_preemptive_scheduler.yield(); }
    s_occupied = 0;
    bump(s_made);
    s_mtx->unlock();
    if (coop) __i_cooperative_scheduler.yield(); else __i_preemptive_scheduler.yield();
  }
  bump(s_done);
}

static bool startExclusion()
{
  s_done = 0; s_bad = 0; s_made = 0; s_occupied = 0;
  s_mtx = __i_instance.getNewPreemptiveMutexInstance();
  if (nullptr == s_mtx) return false;
  pdiutil::task_id_t p = __task_scheduler.register_task([]() { exclusiveRounds(false); });
  pdiutil::task_id_t c = __task_scheduler.register_task([]() { exclusiveRounds(true); });
  if (p < 0 || c < 0) return false;
  if (0 != __task_scheduler.scheduleUnderExecSched(&__i_preemptive_scheduler, p, TASK_MODE_PREEMPTIVE, TSF_STACK)) return false;
  if (0 != __task_scheduler.scheduleUnderExecSched(&__i_cooperative_scheduler, c, TASK_MODE_COOPERATIVE, TSF_STACK)) return false;
  s_since = millis();
  return true;
}

static bool reaped(pdiutil::task_id_t pid)
{
  task_state_t state;
  return !__task_scheduler.getTaskState(pid, state);
}

struct RamDbStore : public iDbStoreInterface {
  static const uint32_t SIZE = 2048;
  uint8_t m_bytes[SIZE];
  RamDbStore() { memset(m_bytes, 0xFF, SIZE); }
  bool read(uint32_t offset, uint8_t *buf, uint32_t len) override {
    if (offset + len > SIZE) return false;
    memcpy(buf, &m_bytes[offset], len);
    return true;
  }
  bool write(uint32_t offset, const uint8_t *buf, uint32_t len) override {
    if (offset + len > SIZE) return false;
    memcpy(&m_bytes[offset], buf, len);
    return true;
  }
  bool flush() override { return true; }
  uint32_t capacity() override { return SIZE; }
};

static RamDbStore *s_store = nullptr;
static DbLayout *s_layout = nullptr;

static bool whole(const uint8_t *buf, uint16_t len)
{
  for (uint16_t i = 1; i < len; i++) if (buf[i] != buf[0]) return false;
  return true;
}

static void dbTask()
{
  uint16_t id = (uint16_t)(1 + take());
  uint8_t buf[48], back[48];
  for (int r = 0; r < TSF_ROUNDS * 2; r++) {
    memset(buf, (uint8_t)(r + id), sizeof(buf));
    if (PDI_OK != s_layout->write_record(id, buf, sizeof(buf), 1)) bump(s_bad);
    uint16_t len = 0, version = 0;
    if (PDI_OK != s_layout->read_record(id, back, sizeof(back), len, version) || len != sizeof(back) || !whole(back, len)) bump(s_bad);
    if (0 == r % 8) __i_preemptive_scheduler.yield();
  }
  bump(s_done);
}

static bool dbMount()
{
  s_store = pdiutil::safe_new<RamDbStore>();
  s_layout = pdiutil::safe_new<DbLayout>();
  if (nullptr == s_store || nullptr == s_layout) return false;
  pdiutil::vector<struct_tables> tables;
  for (uint16_t id = 1; id <= TSF_TASKS; id++) {
    struct_tables table;
    memset(&table, 0, sizeof(table));
    table.m_table_id = id;
    table.m_table_size = 48;
    table.m_table_version = 1;
    tables.push_back(table);
  }
  return PDI_OK == s_layout->mount(s_store, tables);
}

static void dbDrop()
{
  pdiutil::safe_delete(s_layout);
  pdiutil::safe_delete(s_store);
}

static void loopWork()
{
  switch (s_step) {
    case 1: fileRound(100, s_loopwork++, "/tmp"); break;
    case 3: __utl_event.execute_event(EVENT_WIFI_STA_GOT_IP, nullptr); s_loopwork++; break;
    case 7:
      for (uint16_t id = 1; id <= TSF_TASKS; id++) {
        uint8_t back[48]; uint16_t len = 0, version = 0;
        if (PDI_OK == s_layout->read_record(id, back, sizeof(back), len, version) && len > 0 && !whole(back, len)) bump(s_bad);
        s_layout->verify_record(id);
      }
      s_loopwork++;
      break;
    case 12:
      if (__i_instance.getSharedTcpClientInstance() != s_client) bump(s_bad);
      s_loopwork++;
      break;
    default: break;
  }
}

static CallBackVoidArgFn killTask()
{
  pdiutil::string payload;
  for (int i = 0; i < 200; i++) payload += (char)('a' + i % 26);
  return [payload]() {
    for (;;) {
      bool intact = 200 == payload.size();
      for (size_t i = 0; intact && i < payload.size(); i++) intact = payload[i] == (char)('a' + i % 26);
      if (!intact) bump(s_bad);
      bump(s_made);
      __i_preemptive_scheduler.yield();
    }
  };
}

static bool killAll()
{
  uint32_t began = millis();
  for (int i = 0; i < TSF_TASKS; i++) __task_scheduler.remove_task(s_pids[i]);
  for (;;) {
    int alive = 0;
    task_state_t state;
    for (int i = 0; i < TSF_TASKS; i++) if (__task_scheduler.getTaskState(s_pids[i], state)) alive++;
    if (0 == alive) return true;
    if (millis() - began > 10000) return false;
    PdiStack.serve();
  }
}

static void report(const char *name, bool extra)
{
  Serial.printf("TSF %s done=%d bad=%d made=%d loop=%d ms=%lu\n", name, (int)s_done, (int)s_bad, (int)s_made, (int)s_loopwork, (unsigned long)(millis() - s_since));
  check(s_done >= TSF_TASKS, (String(name) + ".finished").c_str());
  check(0 == s_bad, (String(name) + ".whole").c_str());
  if (extra) check(s_made > 0, (String(name) + ".worked").c_str());
}

void setup()
{
  PdiStack.initialize();
  s_boot = millis();
}

void loop()
{
  PdiStack.serve();
  if (0 == s_step) {
    if (millis() - s_boot < 20000) return;
    s_heap = ESP.getFreeHeap();
    Serial.printf("TSF RUN %u start heap=%u\n", s_runs + 1, s_heap);
    s_step = start(filesTask) ? 1 : 9;
    return;
  }
  loopWork();
  switch (s_step) {
    case 1: if (finished()) { report("files", false); s_step = start(eventsTask) ? 3 : 9; } break;
    case 3: if (finished()) { report("events", true); s_step = start(tableTask) ? 5 : 9; } break;
    case 5: if (finished()) { report("table", true); s_step = (dbMount() && start(dbTask)) ? 7 : 9; } break;
    case 7:
      if (finished()) {
        report("db", false);
        s_client = __i_instance.getSharedTcpClientInstance();
        s_step = (nullptr != s_client && start(clientTask)) ? 12 : 9;
      }
      break;
    case 12: if (finished()) { report("client", true); s_step = startWaiter() ? 13 : 9; } break;
    case 13:
      if (millis() - s_since > 500) {
        __task_scheduler.remove_task(s_waiter);
        s_since = millis();
        s_step = 14;
      }
      break;
    case 14:
      if (reaped(s_waiter) || millis() - s_since > 10000) {
        check(reaped(s_waiter), "waiter.reaped");
        s_release = 1;
        s_since = millis();
        s_step = 15;
      }
      break;
    case 15:
      if (reaped(s_holder) || millis() - s_since > 10000) {
        bool open = s_mtx->try_lock();
        if (open) s_mtx->unlock();
        Serial.printf("TSF waiter held=%d got=%d free=%d\n", (int)s_held, (int)s_waiterGot, open ? 1 : 0);
        check(1 == s_done, "waiter.holder_finished");
        check(open, "waiter.lock_free");
        if (open) pdiutil::safe_delete(s_mtx);
        s_step = startLocker(false) ? 16 : 9;
      }
      break;
    case 16:
      if (s_insideRounds >= 3 && 1 == s_inside) {
        __task_scheduler.remove_task(s_locker);
        s_since = millis();
        s_step = 17;
      } else if (millis() - s_since > 10000) {
        check(false, "lockheld.started");
        s_step = start(killTask()) ? 11 : 9;
      }
      break;
    case 17:
      if (reaped(s_locker) || millis() - s_since > 10000) {
        bool gone = reaped(s_locker);
        bool open = s_mtx->try_lock();
        if (open) s_mtx->unlock();
        const char *kind = s_lockerCoop ? "lockheldcoop" : "lockheld";
        Serial.printf("TSF %s gone=%d inside=%d free=%d rounds=%d\n", kind, gone ? 1 : 0, (int)s_inside, open ? 1 : 0, (int)s_insideRounds);
        check(gone, (String(kind) + ".reaped").c_str());
        check(0 == s_inside, (String(kind) + ".work_finished").c_str());
        check(open, (String(kind) + ".lock_free").c_str());
        if (open) pdiutil::safe_delete(s_mtx);
        if (!s_lockerCoop) {
          s_step = startLocker(true) ? 16 : 9;
          break;
        }
        s_lockerCoop = false;
        s_step = startExclusion() ? 25 : 9;
      }
      break;
    case 25:
      if (s_done >= 2 || millis() - s_since > TSF_LIMIT_MS) {
        Serial.printf("TSF exclusion done=%d bad=%d made=%d\n", (int)s_done, (int)s_bad, (int)s_made);
        check(2 == s_done, "exclusion.finished");
        check(0 == s_bad, "exclusion.whole");
        pdiutil::safe_delete(s_mtx);
        s_items = 0; s_waiting = 0; s_woken = 0; s_order[0] = -1; s_order[1] = -1;
        s_mtx = __i_instance.getNewPreemptiveMutexInstance();
        s_cond = __i_instance.getNewCooperativeConditionVarInstance();
        s_step = (nullptr != s_mtx && nullptr != s_cond && startConsumer(0)) ? 18 : 9;
        s_since = millis();
      }
      break;
    case 18:
      if (1 == s_waiting) { s_step = startConsumer(1) ? 19 : 9; s_since = millis(); }
      else if (millis() - s_since > 10000) { check(false, "cond.waited"); s_step = 9; }
      break;
    case 19:
      if (2 == s_waiting && millis() - s_since > 300) {
        check(0 == s_woken, "cond.nobody_early");
        s_mtx->lock(); s_items = 1; s_cond->notify_one(); s_mtx->unlock();
        s_since = millis();
        s_step = 20;
      } else if (millis() - s_since > 10000) { check(false, "cond.waited"); s_step = 9; }
      break;
    case 20:
      if (millis() - s_since > 500) {
        check(1 == s_woken && 0 == s_order[0], "cond.one_in_order");
        s_mtx->lock(); s_items = 1; s_cond->notify_all(); s_mtx->unlock();
        s_since = millis();
        s_step = 21;
      }
      break;
    case 21:
      if ((2 == s_woken && reaped(s_consumers[0]) && reaped(s_consumers[1])) || millis() - s_since > 10000) {
        Serial.printf("TSF cond woken=%d order=%d,%d\n", (int)s_woken, (int)s_order[0], (int)s_order[1]);
        check(2 == s_woken && 1 == s_order[1], "cond.all");
        pdiutil::safe_delete(s_cond);
        pdiutil::safe_delete(s_mtx);
        s_baseline = __task_scheduler.getTaskCount();
        s_flips = 0;
        s_flipAt = millis();
        s_step = start(churnTask) ? 22 : 9;
      }
      break;
    case 22:
      if (millis() - s_flipAt > 2000 && millis() - s_since < 28000) {
        s_flipAt = millis();
        if (0 == s_flips % 2) WiFi.disconnect(); else WiFi.reconnect();
        s_flips++;
      }
      if (finished()) {
        WiFi.reconnect();
        report("wifichurn", true);
        s_since = millis();
        s_step = 23;
      }
      break;
    case 23:
      if ((WiFi.isConnected() && __task_scheduler.getTaskCount() <= s_baseline) || millis() - s_since > 60000) {
        Serial.printf("TSF wifichurn flips=%d tasks=%u baseline=%u connected=%d\n", s_flips, (unsigned)__task_scheduler.getTaskCount(), (unsigned)s_baseline, WiFi.isConnected() ? 1 : 0);
        if (__task_scheduler.getTaskCount() > s_baseline) {
          for (uint16_t k = 0; k < __task_scheduler.getTaskSlots(); k++) {
            task_t t;
            if (__task_scheduler.copyTaskByIndex(k, t)) Serial.printf("TSF slot %u id %d state %d attempts %d every %lu name %s\n", k, (int)t.m_task_id, (int)t.m_state, (int)t.m_max_attempts, (unsigned long)t.m_duration, taskDisplayName(&t).c_str());
          }
        }
        check(__task_scheduler.getTaskCount() <= s_baseline, "wifichurn.table_whole");
        check(WiFi.isConnected(), "wifichurn.rejoined");
        s_step = start(killTask()) ? 11 : 9;
      }
      break;
    case 11:
      if (millis() - s_since > 800) {
        int made = s_made;
        bool released = killAll();
        Serial.printf("TSF kill made=%d bad=%d released=%d\n", made, (int)s_bad, released ? 1 : 0);
        check(released, "kill.released");
        check(0 == s_bad, "kill.whole");
        check(made > 0, "kill.worked");
        s_step = 8; s_since = millis();
      }
      break;
    case 8:
      if (millis() - s_since > 3000) {
        dbDrop();
        s_runs++;
        Serial.printf("TSF RUN %u pass=%u fail=%u heap_before=%u heap_after=%u\n", s_runs, s_pass, s_fail, s_heap, ESP.getFreeHeap());
        if (2 == s_runs) { Serial.printf("TSF END pass=%u fail=%u\n", s_pass, s_fail); s_step = 10; }
        else { s_step = 0; s_boot = millis() - 15000; }
      }
      break;
    case 9: Serial.printf("TSF END pass=%u fail=%u start-failed\n", s_pass, s_fail); s_step = 10; break;
    default: break;
  }
}
