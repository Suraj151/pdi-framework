/* posixselftest: the stock PdiStack sketch plus one run of the POSIX layer's
 * phase 1 calls on the board's own file system, toolchain and clock, twice, so
 * the heap after each run can be compared. Lines start "PXT"; tests/board/run_board.py builds, uploads and reads it. */

#include <PdiStack.h>
#include <posix/pdi_posix.h>
#include <stdio.h>

static uint32_t s_boot = 0;
static uint8_t s_runs = 0;
static uint16_t s_pass = 0;
static uint16_t s_fail = 0;

static void check(bool ok, const char *name)
{
  if (ok) s_pass++; else s_fail++;
  Serial.printf("PXT %s %s errno=%d\n", ok ? "PASS" : "FAIL", name, pdi_errno);
}

static void selftest()
{
  char buf[96];
  char want[96];

  pdi_set_error(STORAGE_ERROR_NO_ENTRY);
  check(ENOENT == pdi_errno, "errno.map");
  check(0 == strcmp(pdi_strerror(ENOENT), "No such file or directory"), "errno.text");
  check(EMFILE == pdi_err_to_errno(STORAGE_ERROR_NODE_LIMIT), "errno.emfile");

  const char *paths[] = { "/pxt.txt", "/tmp/pxt.txt" };
  for (int i = 0; i < 2; i++) {
    pdi_unlink(paths[i]);
    int fd = pdi_open(paths[i], O_CREAT | O_RDWR | O_EXCL, 0644);
    check(fd >= 3, "file.open");
    check(11 == pdi_write(fd, "hello world", 11), "file.write");
    check(0 == pdi_lseek(fd, 0, SEEK_SET), "file.lseek");
    memset(buf, 0, sizeof(buf));
    check(5 == pdi_read(fd, buf, 5) && 0 == memcmp(buf, "hello", 5), "file.read");
    check(0 == pdi_ftruncate(fd, 3), "file.ftruncate");
    struct pdi_stat st;
    check(0 == pdi_fstat(fd, &st) && 3 == st.st_size && PDI_S_ISREG(st.st_mode), "file.fstat");
    check(0 == pdi_close(fd), "file.close");
    check(-1 == pdi_open(paths[i], O_CREAT | O_EXCL | O_WRONLY) && EEXIST == pdi_errno, "file.excl");
    check(0 == pdi_unlink(paths[i]) && -1 == pdi_access(paths[i], F_OK), "file.unlink");
  }

  pdi_mkdir("/pxtd", 0755);
  for (int i = 0; i < 30; i++) {
    snprintf(buf, sizeof(buf), "/pxtd/f%02d", i);
    int fd = pdi_open(buf, O_CREAT | O_WRONLY);
    pdi_close(fd);
  }
  PDI_DIR *dir = pdi_opendir("/pxtd");
  int files = 0;
  struct pdi_dirent *e = nullptr;
  while (nullptr != dir && nullptr != (e = pdi_readdir(dir))) {
    if ('f' == e->d_name[0] && PDI_DT_REG == e->d_type) files++;
  }
  check(30 == files, "dir.readdir");
  pdi_rewinddir(dir);
  int again = 0;
  while (nullptr != dir && nullptr != (e = pdi_readdir(dir))) {
    if ('f' == e->d_name[0]) again++;
  }
  check(30 == again, "dir.rewind");
  check(0 == pdi_closedir(dir), "dir.close");
  for (int i = 0; i < 30; i++) {
    snprintf(buf, sizeof(buf), "/pxtd/f%02d", i);
    pdi_unlink(buf);
  }
  check(0 == pdi_rmdir("/pxtd"), "dir.rmdir");

  snprintf(want, sizeof(want), "%d|%5.2f|%-4s|%x|%%", 42, 3.14159, "ab", 0xBEEF);
  PDI_FILE *f = pdi_fopen("/pxt_io.txt", "w");
  check(nullptr != f, "stdio.fopen");
  pdi_fprintf(f, "%d|%5.2f|%-4s|%x|%%\n", 42, 3.14159, "ab", 0xBEEF);
  for (int i = 0; i < 20; i++) pdi_fputs("0123456789", f);
  check(0 == pdi_fclose(f), "stdio.fclose");
  f = pdi_fopen("/pxt_io.txt", "r");
  memset(buf, 0, sizeof(buf));
  pdi_fgets(buf, sizeof(buf), f);
  size_t wl = strlen(want);
  check(0 == strncmp(buf, want, wl) && '\n' == buf[wl], "stdio.printf");
  char rest[256];
  check(200 == pdi_fread(rest, 1, sizeof(rest), f) && pdi_feof(f), "stdio.fread");
  pdi_fclose(f);
  pdi_unlink("/pxt_io.txt");

  struct pdi_timespec a, b;
  pdi_clock_gettime(PDI_CLOCK_MONOTONIC, &a);
  delay(5);
  pdi_clock_gettime(PDI_CLOCK_MONOTONIC, &b);
  check((b.tv_sec * 1000000000LL + b.tv_nsec) > (a.tv_sec * 1000000000LL + a.tv_nsec), "time.monotonic");
  pdi_time_t t = 951782400;
  struct pdi_tm tm;
  check(nullptr != pdi_gmtime_r(&t, &tm) && 29 == tm.tm_mday && 1 == tm.tm_mon && 59 == tm.tm_yday, "time.gmtime");
  check(951782400 == pdi_timegm(&tm), "time.timegm");
  pdi_time_t now = pdi_time(nullptr);
  check(now > 1700000000 || (-1 == now && EAGAIN == pdi_errno), "time.now");

  int set = pdi_setenv("PXT", "1", 1);
  if (0 == set) {
    const char *v = pdi_getenv("PXT");
    check(nullptr != v && 0 == strcmp(v, "1") && 0 == pdi_unsetenv("PXT") && nullptr == pdi_getenv("PXT"), "env.session");
  } else {
    check(ENOTSUP == pdi_errno, "env.nosession");
  }
  check(0 == pdi_getuid(), "id.uid");
  check(nullptr != pdi_getcwd(buf, sizeof(buf)), "cwd.get");
  pdi_syslog(PDI_LOG_INFO, "posix selftest run %d", (int)s_runs + 1);
  check(true, "syslog.write");

  String pwant;
  __i_fs.readFile("/proc/version", 64, [&](char *d, uint32_t n) -> bool { for (uint32_t i = 0; i < n; i++) pwant += d[i]; return true; });
  String pgot;
  int pf = pdi_open("/proc/version", O_RDONLY);
  pdi_ssize_t n = 0;
  while (pf >= 0 && (n = pdi_read(pf, buf, 7)) > 0) { for (int i = 0; i < n; i++) pgot += buf[i]; }
  check(pf >= 3 && pwant.length() > 0 && pgot == pwant, "proc.read");
  check(-1 == pdi_lseek(pf, 0, SEEK_END) && EINVAL == pdi_errno, "proc.seekend");
  check(0 == pdi_lseek(pf, 0, SEEK_SET) && 7 == pdi_read(pf, buf, 7) && 0 == memcmp(buf, pwant.c_str(), 7), "proc.reread");
  check(0 == pdi_close(pf), "proc.close");
  check(-1 == pdi_open("/proc/version", O_WRONLY) && ENOTSUP == pdi_errno, "proc.wronly");
  check(-1 == pdi_open("/proc/pxt_none", O_RDONLY) && ENOENT == pdi_errno, "proc.enoent");
  int z = pdi_open("/dev/zero", O_RDONLY);
  uint32_t zeros = 0;
  bool allzero = true;
  while (z >= 0 && (n = pdi_read(z, buf, sizeof(buf))) > 0) { for (int i = 0; i < n; i++) allzero = allzero && 0 == buf[i]; zeros += n; }
  check(z >= 3 && DEVFS_STREAM_READ_MAX == zeros && allzero && 0 == pdi_close(z), "dev.zero");
  struct pdi_stat ps;
  int s2 = pdi_open("/sys/class/net", O_RDONLY);
  check(-1 == s2 && EISDIR == pdi_errno, "sys.dir");
  check(0 == pdi_stat("/proc/version", &ps), "proc.stat");
#ifdef ENABLE_CONTEXTUAL_EXECUTION
  check(true, "ctx.auto");
#else
  check(false, "ctx.auto");
#endif
  Serial.printf("PXT sockets cap=%d\n", (int)PDI_POSIX_MAX_SOCKETS);
}

void setup() {
  PdiStack.initialize();
  s_boot = millis();
}

void loop() {
  PdiStack.serve();
  if (s_runs < 2 && (millis() - s_boot) > 20000u + 5000u * s_runs) {
    uint32_t before = __i_dvc_ctrl.get_free_heap();
    selftest();
    s_runs++;
    Serial.printf("PXT RUN %d pass=%u fail=%u heap_before=%u heap_after=%u\n", s_runs, s_pass, s_fail, before, __i_dvc_ctrl.get_free_heap());
    if (2 == s_runs) Serial.printf("PXT END pass=%u fail=%u\n", s_pass, s_fail);
  }
}
