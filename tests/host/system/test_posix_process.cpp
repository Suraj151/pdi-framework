/***************************** POSIX process tests ****************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Covers the POSIX layer's clock, calendar and pauses, who the caller is, where it
stands, its environment, whether a descriptor is a terminal, and lines to the
system log: each read from the framework's own clock, session, environment and
log, and every refusal naming the error a POSIX caller expects.

Author          : Suraj I.
created Date    : 7th Dec 2026
******************************************************************************/

#include <interface/pdi.h>
#include <MountedStack.h>
#include <ShellHarness.h>
#include <StringTerminal.h>
#include <pditest.h>

#include <posix/pdi_posix.h>
#include <posix/PosixContext.h>
#include <service_provider/session/SessionManager.h>
#include <service_provider/time/TimeServiceProvider.h>
#include <interface/pdi/impl/log/LoggerInterfaceImpl.h>
#include <utility/TaskScheduler.h>

#include <string.h>
#include <string>

#if defined(ENABLE_POSIX_API) && defined(ENABLE_STORAGE_SERVICE) && defined(ENABLE_CMD_SERVICE)

using pditest::mountedVfs;

namespace
{
    /**
     * @brief Detach every terminal a test attached and leave no caller current.
     */
    struct SessionScope
    {
        SessionScope() { reset(); }
        ~SessionScope() { reset(); }

        static void reset()
        {
            for (uint8_t i = 0; i < SessionManager::maxSessions(); i++)
            {
                session_t *s = SessionManager::getByIndex(i);
                if (nullptr != s && SESSION_STATE_FREE != s->m_state)
                {
                    SessionManager::detach(s->m_terminal);
                }
            }
            SessionManager::setCurrent(nullptr);
        }
    };

    /**
     * @brief A session made current, with its own id and login time.
     */
    session_t *enter(pditest::StringTerminal &term, uint16_t uid, uint32_t login)
    {
        session_t *s = SessionManager::attach(&term);
        s->m_uid = uid;
        s->m_gid = uid;
        s->m_loginAt = login;
        SessionManager::setCurrent(s);
        return s;
    }

    /**
     * @brief Runs the loop until the time service shows the clock as set or not.
     */
    bool clockSettles(bool valid)
    {
        uint32_t start = __i_dvc_ctrl.millis_now();
        while (__time_service.isTimeValid() != valid && (__i_dvc_ctrl.millis_now() - start) < 3000)
        {
            __task_scheduler.run();
        }
        return __time_service.isTimeValid() == valid;
    }

    std::string s_line;
    logger_type_t s_type = INFO_LOG;

    void keepLine(logger_type_t type, const char *line, uint16_t len)
    {
        s_type = type;
        s_line.assign(line, len);
    }
}

TEST(posix_process, the_calendar_fields_of_a_time_and_the_time_of_calendar_fields_agree)
{
    struct pdi_tm tm;
    pdi_time_t t = 0;
    ASSERT_TRUE(nullptr != pdi_gmtime_r(&t, &tm));
    ASSERT_EQ(tm.tm_year, 70);
    ASSERT_EQ(tm.tm_mon, 0);
    ASSERT_EQ(tm.tm_mday, 1);
    ASSERT_EQ(tm.tm_wday, 4);
    ASSERT_EQ(tm.tm_yday, 0);
    ASSERT_EQ(pdi_timegm(&tm), (pdi_time_t)0);

    t = 951782400;
    ASSERT_TRUE(nullptr != pdi_gmtime_r(&t, &tm));
    ASSERT_EQ(tm.tm_year, 100);
    ASSERT_EQ(tm.tm_mon, 1);
    ASSERT_EQ(tm.tm_mday, 29);
    ASSERT_EQ(tm.tm_yday, 59);
    ASSERT_EQ(tm.tm_wday, 2);
    ASSERT_EQ(pdi_timegm(&tm), (pdi_time_t)951782400);

    t = 4102444799LL;
    ASSERT_TRUE(nullptr != pdi_gmtime_r(&t, &tm));
    ASSERT_EQ(tm.tm_year, 199);
    ASSERT_EQ(tm.tm_mon, 11);
    ASSERT_EQ(tm.tm_mday, 31);
    ASSERT_EQ(tm.tm_hour, 23);
    ASSERT_EQ(tm.tm_yday, 364);
    ASSERT_EQ(pdi_timegm(&tm), (pdi_time_t)4102444799LL);

    t = -1;
    ASSERT_TRUE(nullptr == pdi_gmtime_r(&t, &tm));
    ASSERT_EQ(pdi_errno, EOVERFLOW);
    t = (pdi_time_t)UINT32_MAX + 1;
    ASSERT_TRUE(nullptr == pdi_gmtime_r(&t, &tm));
    ASSERT_EQ(pdi_errno, EOVERFLOW);
    ASSERT_TRUE(nullptr == pdi_gmtime_r(nullptr, &tm));
    ASSERT_EQ(pdi_errno, EINVAL);
}

TEST(posix_process, calendar_fields_out_of_their_ranges_are_refused)
{
    struct pdi_tm tm;
    memset(&tm, 0, sizeof(tm));
    tm.tm_year = 120;
    tm.tm_mday = 1;

    tm.tm_mon = 12;
    ASSERT_EQ(pdi_timegm(&tm), (pdi_time_t)-1);
    ASSERT_EQ(pdi_errno, EINVAL);
    tm.tm_mon = 1;
    tm.tm_mday = 30;
    ASSERT_EQ(pdi_timegm(&tm), (pdi_time_t)-1);
    ASSERT_EQ(pdi_errno, EINVAL);
    tm.tm_mday = 1;
    tm.tm_year = 69;
    ASSERT_EQ(pdi_timegm(&tm), (pdi_time_t)-1);
    ASSERT_EQ(pdi_errno, EINVAL);
    tm.tm_year = 300;
    ASSERT_EQ(pdi_timegm(&tm), (pdi_time_t)-1);
    ASSERT_EQ(pdi_errno, EOVERFLOW);
    ASSERT_EQ(pdi_timegm(nullptr), (pdi_time_t)-1);
    ASSERT_EQ(pdi_errno, EINVAL);
}

TEST(posix_process, the_wall_clock_answers_only_once_set_and_the_time_since_boot_always)
{
    pditest::Shell shell;
    struct pdi_timespec ts;
    __time_service.initService();

    __i_ntp.set_ntp_time(0);
    ASSERT_TRUE(clockSettles(false));
    ASSERT_EQ(pdi_time(nullptr), (pdi_time_t)-1);
    ASSERT_EQ(pdi_errno, EAGAIN);
    ASSERT_EQ(pdi_clock_gettime(PDI_CLOCK_REALTIME, &ts), -1);
    ASSERT_EQ(pdi_errno, EAGAIN);

    __i_ntp.set_ntp_time(1755300000);
    ASSERT_TRUE(clockSettles(true));
    pdi_time_t kept = 0;
    pdi_time_t now = pdi_time(&kept);
    ASSERT_TRUE(now >= 1755300000 && now < 1755300000 + 10);
    ASSERT_EQ(kept, now);
    ASSERT_EQ(pdi_clock_gettime(PDI_CLOCK_REALTIME, &ts), 0);
    ASSERT_TRUE(ts.tv_sec >= now);

    struct pdi_timespec a;
    struct pdi_timespec b;
    ASSERT_EQ(pdi_clock_gettime(PDI_CLOCK_MONOTONIC, &a), 0);
    ASSERT_EQ(pdi_clock_gettime(PDI_CLOCK_MONOTONIC, &b), 0);
    ASSERT_TRUE(a.tv_nsec >= 0 && a.tv_nsec < 1000000000);
    ASSERT_TRUE(b.tv_sec > a.tv_sec || (b.tv_sec == a.tv_sec && b.tv_nsec >= a.tv_nsec));
    ASSERT_EQ(pdi_clock_gettime(7, &a), -1);
    ASSERT_EQ(pdi_errno, EINVAL);
    ASSERT_EQ(pdi_clock_gettime(PDI_CLOCK_MONOTONIC, nullptr), -1);
    ASSERT_EQ(pdi_errno, EINVAL);
    __i_ntp.set_ntp_time(0);
    __time_service.stopService();
}

TEST(posix_process, a_pause_asked_of_the_loop_answers_at_once_with_nothing_slept)
{
    struct pdi_timespec req;
    struct pdi_timespec rem;
    req.tv_sec = 0;
    req.tv_nsec = 0;
    ASSERT_EQ(pdi_nanosleep(&req, &rem), 0);

    req.tv_sec = 2;
    req.tv_nsec = 500;
    rem.tv_sec = 0;
    rem.tv_nsec = 0;
    uint32_t start = __i_dvc_ctrl.millis_now();
    ASSERT_EQ(pdi_nanosleep(&req, &rem), -1);
    ASSERT_EQ(pdi_errno, EAGAIN);
    ASSERT_TRUE((__i_dvc_ctrl.millis_now() - start) < 100);
    ASSERT_EQ(rem.tv_sec, (int64_t)2);
    ASSERT_EQ(rem.tv_nsec, 500);

    req.tv_nsec = 1000000000;
    ASSERT_EQ(pdi_nanosleep(&req, &rem), -1);
    ASSERT_EQ(pdi_errno, EINVAL);
    ASSERT_EQ(pdi_sleep(3), 3u);
    ASSERT_EQ(pdi_sleep(0), 0u);
    ASSERT_EQ(pdi_usleep(0), 0);
    ASSERT_EQ(pdi_usleep(10), -1);
    ASSERT_EQ(pdi_errno, EAGAIN);
}

static pdi_pid_t s_pid_in_task = -2;

static void recordPid()
{
    s_pid_in_task = pdi_getpid();
}

TEST(posix_process, the_caller_is_the_task_running_it_acting_as_its_session_user)
{
    mountedVfs();
    SessionScope scope;

    ASSERT_EQ(pdi_getpid(), (pdi_pid_t)0);
    pdiutil::task_id_t id = __task_scheduler.setTimeout(recordPid, 1, __i_dvc_ctrl.millis_now());
    uint32_t start = __i_dvc_ctrl.millis_now();
    while (-2 == s_pid_in_task && (__i_dvc_ctrl.millis_now() - start) < 2000)
    {
        __task_scheduler.run();
    }
    ASSERT_EQ(s_pid_in_task, (pdi_pid_t)id);

    ASSERT_EQ(pdi_getuid(), (pdi_uid_t)0);
    ASSERT_EQ(pdi_getgid(), (pdi_gid_t)0);
    pditest::StringTerminal term;
    enter(term, 7, 1001);
    ASSERT_EQ(pdi_getuid(), (pdi_uid_t)7);
    ASSERT_EQ(pdi_getgid(), (pdi_gid_t)7);
}

TEST(posix_process, only_a_session_standard_stream_is_a_terminal)
{
    mountedVfs();
    SessionScope scope;

    ASSERT_EQ(pdi_isatty(1), 0);
    ASSERT_EQ(pdi_errno, EBADF);

    pditest::StringTerminal term;
    enter(term, 0, 1002);
    ASSERT_EQ(pdi_isatty(0), 1);
    ASSERT_EQ(pdi_isatty(1), 1);
    ASSERT_EQ(pdi_isatty(2), 1);
    int d = pdi_dup(1);
    ASSERT_EQ(pdi_isatty(d), 1);
    pdi_close(d);

    int fd = pdi_open("/px_tty.txt", O_CREAT | O_RDWR);
    ASSERT_EQ(pdi_isatty(fd), 0);
    ASSERT_EQ(pdi_errno, ENOTTY);
    pdi_close(fd);
    pdi_unlink("/px_tty.txt");
    ASSERT_EQ(pdi_isatty(42), 0);
    ASSERT_EQ(pdi_errno, EBADF);
}

TEST(posix_process, the_working_directory_moves_only_into_a_directory_the_caller_may_enter)
{
    mountedVfs();
    SessionScope scope;
    char buf[64];

    __i_fs.beginPrivileged();
    __i_fs.createDirectory("/px_locked");
    __i_fs.setFilePermissions("/px_locked", 0700);
    __i_fs.createFile("/px_cwd.txt", "f");
    __i_fs.endPrivileged();

    pditest::StringTerminal term;
    enter(term, 0, 1003);
    ASSERT_EQ(pdi_chdir("/tmp"), 0);
    ASSERT_STREQ(pdi_getcwd(buf, sizeof(buf)), "/tmp");
    ASSERT_EQ(pdi_chdir(".."), 0);
    ASSERT_STREQ(pdi_getcwd(buf, sizeof(buf)), "/");
    ASSERT_EQ(pdi_chdir("tmp"), 0);
    ASSERT_STREQ(pdi_getcwd(buf, sizeof(buf)), "/tmp");

    ASSERT_EQ(pdi_chdir("/px_cwd.txt"), -1);
    ASSERT_EQ(pdi_errno, ENOTDIR);
    ASSERT_EQ(pdi_chdir("/px_nowhere"), -1);
    ASSERT_EQ(pdi_errno, ENOENT);
    ASSERT_EQ(pdi_chdir(""), -1);
    ASSERT_EQ(pdi_errno, ENOENT);
    ASSERT_STREQ(pdi_getcwd(buf, sizeof(buf)), "/tmp");
    ASSERT_TRUE(nullptr == pdi_getcwd(buf, 4));
    ASSERT_EQ(pdi_errno, ERANGE);
    ASSERT_TRUE(nullptr == pdi_getcwd(nullptr, 10));
    ASSERT_EQ(pdi_errno, EINVAL);

    pditest::StringTerminal other;
    enter(other, 7, 1004);
    ASSERT_EQ(pdi_chdir("/px_locked"), -1);
    ASSERT_EQ(pdi_errno, EACCES);
    SessionManager::setCurrent(nullptr);

    __i_fs.deleteDirectory("/px_locked");
    __i_fs.deleteFile("/px_cwd.txt");
}

TEST(posix_process, a_relative_path_is_taken_from_the_working_directory_in_every_call)
{
    mountedVfs();
    SessionScope scope;
    pditest::StringTerminal term;
    enter(term, 0, 1008);
    __i_fs.deleteFile("/tmp/px_rel.txt");
    __i_fs.deleteDirectory("/tmp/px_reldir");

    ASSERT_EQ(pdi_chdir("/tmp"), 0);
    int fd = pdi_open("px_rel.txt", O_CREAT | O_RDWR);
    ASSERT_TRUE(fd >= 0);
    ASSERT_EQ(pdi_write(fd, "rel", 3), 3);
    ASSERT_TRUE(__i_fs.isFileExist("/tmp/px_rel.txt"));
    struct pdi_stat st;
    ASSERT_EQ(pdi_stat("px_rel.txt", &st), 0);
    ASSERT_EQ(pdi_mkdir("px_reldir", 0755), 0);
    ASSERT_TRUE(__i_fs.isDirExist("/tmp/px_reldir"));
    ASSERT_EQ(pdi_access("px_reldir", F_OK), 0);

    ASSERT_EQ(pdi_chdir("/"), 0);
    ASSERT_EQ(pdi_fstat(fd, &st), 0);
    ASSERT_EQ(st.st_size, (pdi_off_t)3);
    pdi_close(fd);
    PDI_DIR *dir = pdi_opendir("tmp");
    ASSERT_TRUE(nullptr != dir);
    bool seen = false;
    struct pdi_dirent *e = nullptr;
    while (nullptr != (e = pdi_readdir(dir)))
    {
        seen = seen || (0 == strcmp(e->d_name, "px_rel.txt"));
    }
    pdi_closedir(dir);
    ASSERT_TRUE(seen);

    ASSERT_EQ(pdi_rename("tmp/px_rel.txt", "tmp/px_rel2.txt"), 0);
    ASSERT_EQ(pdi_unlink("tmp/px_rel2.txt"), 0);
    ASSERT_EQ(pdi_rmdir("tmp/px_reldir"), 0);
    ASSERT_FALSE(__i_fs.isDirExist("/tmp/px_reldir"));
}

TEST(posix_process, a_new_file_leaves_out_what_the_umask_set_leaves_out)
{
    mountedVfs();
    SessionScope scope;
    pditest::StringTerminal term;
    enter(term, 0, 1005);

    pdi_mode_t before = pdi_umask(077);
    ASSERT_EQ(pdi_umask(077), (pdi_mode_t)077);
    int fd = pdi_open("/px_umask.txt", O_CREAT | O_WRONLY, 0666);
    pdi_close(fd);
    struct pdi_stat st;
    ASSERT_EQ(pdi_stat("/px_umask.txt", &st), 0);
    pdi_unlink("/px_umask.txt");
    pdi_umask(before);

    ASSERT_EQ(st.st_mode & 0777, (uint32_t)0600);
}

TEST(posix_process, a_session_sets_reads_and_drops_its_own_environment)
{
    mountedVfs();
    SessionScope scope;

    ASSERT_EQ(pdi_setenv("PX_VAR", "x", 1), -1);
    ASSERT_EQ(pdi_errno, ENOTSUP);

    pditest::StringTerminal term;
    enter(term, 0, 1006);
    ASSERT_TRUE(nullptr == pdi_getenv("PX_VAR"));
    ASSERT_EQ(pdi_setenv("PX_VAR", "bar", 1), 0);
    ASSERT_STREQ(pdi_getenv("PX_VAR"), "bar");
    ASSERT_EQ(pdi_setenv("PX_VAR", "kept", 0), 0);
    ASSERT_STREQ(pdi_getenv("PX_VAR"), "bar");
    ASSERT_EQ(pdi_setenv("PX_VAR", "new", 1), 0);
    ASSERT_STREQ(pdi_getenv("PX_VAR"), "new");
    ASSERT_EQ(pdi_unsetenv("PX_VAR"), 0);
    ASSERT_TRUE(nullptr == pdi_getenv("PX_VAR"));

    ASSERT_EQ(pdi_setenv("1BAD", "x", 1), -1);
    ASSERT_EQ(pdi_errno, EINVAL);
    ASSERT_EQ(pdi_setenv("A=B", "x", 1), -1);
    ASSERT_EQ(pdi_errno, EINVAL);
    ASSERT_EQ(pdi_setenv(nullptr, "x", 1), -1);
    ASSERT_EQ(pdi_errno, EINVAL);
    ASSERT_EQ(pdi_unsetenv(""), -1);
    ASSERT_EQ(pdi_errno, EINVAL);
    ASSERT_TRUE(nullptr == pdi_getenv(nullptr));

    pditest::StringTerminal other;
    enter(other, 0, 1007);
    SessionManager::setCurrent(SessionManager::findByTerminal(&term));
    pdi_setenv("PX_ONLY", "one", 1);
    SessionManager::setCurrent(SessionManager::findByTerminal(&other));
    ASSERT_TRUE(nullptr == pdi_getenv("PX_ONLY"));
}

#ifdef ENABLE_SYSLOG_SERVICE

TEST(posix_process, a_log_line_carries_its_name_at_the_priority_asked_and_is_cut_to_a_line)
{
    mountedVfs();
    SessionScope scope;
    __log_manager.setSyslogSink(&keepLine);

    pdi_openlog("myapp", 0, 0);
    pdi_syslog(PDI_LOG_ERR, "n=%d %s", 5, "x");
    std::string err = s_line;
    logger_type_t errtype = s_type;
    pdi_syslog(PDI_LOG_WARNING | (3 << 3), "warned");
    logger_type_t warntype = s_type;
    pdi_syslog(PDI_LOG_NOTICE, "noted");
    logger_type_t notetype = s_type;
    pdi_syslog(PDI_LOG_DEBUG, "debugged");
    logger_type_t debugtype = s_type;
    pdi_closelog();
    pdi_syslog(PDI_LOG_INFO, "plain");
    std::string plain = s_line;

    std::string longtext(SYSLOG_LINE_MAX * 2, 'z');
    pdi_syslog(PDI_LOG_INFO, "%s", longtext.c_str());
    std::string cut = s_line;
    __log_manager.setSyslogSink(nullptr);

    ASSERT_TRUE(err.find("myapp: n=5 x") != std::string::npos);
    ASSERT_EQ(errtype, ERROR_LOG);
    ASSERT_EQ(warntype, WARNING_LOG);
    ASSERT_EQ(notetype, SUCCESS_LOG);
    ASSERT_EQ(debugtype, INFO_LOG);
    ASSERT_TRUE(plain.find(POSIX_SYSLOG_IDENT ": plain") != std::string::npos);
    ASSERT_TRUE(cut.size() <= (size_t)SYSLOG_LINE_MAX + 40);
    ASSERT_TRUE(cut.find("zzzz") != std::string::npos);
}

#endif

#endif
