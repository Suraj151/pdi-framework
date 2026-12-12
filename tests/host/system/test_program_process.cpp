/************************** Program process tests ******************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Covers a loaded program as a process, through a loader whose programs are
functions of this file: its arguments reach its entry, its status comes from
its return or from exit at any depth, the one who started it waits for that
status and is told to ask again while it runs, one nobody waits for frees
itself, it prints to the terminal it was given, and exec starts it with the
words after the path. With the POSIX layer the same through spawn, waitpid and
exit, and a program is refused a socket.

Author          : Suraj I.
created Date    : 12th Dec 2026
******************************************************************************/

#include <interface/pdi.h>
#include <MountedStack.h>
#include <ShellHarness.h>
#include <StringTerminal.h>
#include <pditest.h>

#include <service_provider/session/SessionManager.h>

#if defined(ENABLE_PROGRAM_EXEC) && defined(ENABLE_CONTEXTUAL_EXECUTION)

#include <interface/pdi/impl/modules/exec/ProgramProcess.h>

#ifdef ENABLE_POSIX_API
#include <posix/pdi_posix.h>
#endif

#include <atomic>
#include <chrono>
#include <mutex>
#include <string>
#include <thread>

using pditest::mountedVfs;
using pditest::saw;

namespace
{
    typedef int (*fake_entry_t)(int, char **);

    std::mutex s_lock;
    std::string s_args;
    std::atomic<bool> s_release(false);
    std::atomic<int> s_ran(0);
    std::atomic<bool> s_after_exit(false);

    /**
     * @brief Writes the words it was given, space separated, and returns how many.
     */
    int argsProgram(int argc, char **argv)
    {
        std::string all;
        for (int i = 0; i < argc; i++)
        {
            if (i) all += " ";
            all += argv[i];
        }
        {
            std::lock_guard<std::mutex> held(s_lock);
            s_args = all;
        }
        s_ran++;
        return argc;
    }

    /**
     * @brief Calls down two levels and exits from the bottom one.
     */
    void exitDeep(int depth)
    {
        if (0 == depth)
        {
            programExit(7);
        }
        exitDeep(depth - 1);
    }

    int exitProgram(int, char **)
    {
        s_ran++;
        exitDeep(2);
        s_after_exit = true;
        return 1;
    }

    /**
     * @brief Runs until the test lets it go.
     */
    int heldProgram(int, char **)
    {
        s_ran++;
        while (!s_release)
        {
            __i_dvc_ctrl.wait(1);
        }
        return 3;
    }

    /**
     * @brief Prints to the terminal of the task it runs on.
     */
    int printProgram(int, char **)
    {
        bool ontask = false;
        iTerminalInterface *term = SessionManager::taskTerminal(ontask);
        if (nullptr != term)
        {
            term->write("from the program");
        }
        s_ran++;
        return 0;
    }

#ifdef ENABLE_POSIX_API
    /**
     * @brief Asks for a socket and returns the errno it was refused with.
     */
    int socketProgram(int, char **)
    {
        int fd = pdi_socket(PDI_AF_INET, PDI_SOCK_STREAM, 0);
        int err = (fd < 0) ? pdi_errno : 0;
        if (fd >= 0) pdi_close(fd);
        s_ran++;
        return err;
    }

    int posixExitProgram(int, char **)
    {
        s_ran++;
        pdi_exit(9);
        return 1;
    }
#endif

    const fake_entry_t s_entries[] = {
        argsProgram, exitProgram, heldProgram, printProgram,
#ifdef ENABLE_POSIX_API
        socketProgram, posixExitProgram,
#endif
    };

    /**
     * @brief A loader whose image is "FAKE" and one digit naming a function above.
     */
    struct FakeLoader : public iProgramLoaderInterface
    {
        std::atomic<int> m_loaded{0};

        void *allocImage(uint32_t size) override { return pdiutil::safe_alloc_bytes(size); }
        void freeImage(void *image) override { pdiutil::safe_free_bytes(image); }
        bool isImageValid(const void *image, uint32_t size) override
        {
            return size == 5 && 0 == memcmp(image, "FAKE", 4);
        }
        program_t load(const void *image, uint32_t size, int32_t &err) override
        {
            uint32_t which = ((const uint8_t *)image)[4] - '0';
            if (which >= sizeof(s_entries) / sizeof(s_entries[0]))
            {
                err = PDI_ERR_RANGE;
                return nullptr;
            }
            m_loaded++;
            return (program_t)&s_entries[which];
        }
        int32_t run(program_t program) override { return run(program, 0, nullptr); }
        int32_t run(program_t program, int argc, char **argv) override
        {
            return (*(const fake_entry_t *)program)(argc, argv);
        }
        void unload(program_t) override { m_loaded--; }
        uint32_t stackSize() const override { return 16384; }
    };

    FakeLoader s_loader;

    /**
     * @brief Registers the fake loader for one test and leaves none after it.
     */
    struct Scope
    {
        Scope()
        {
            mountedVfs();
            __task_scheduler.setUtilityInterface(&__i_dvc_ctrl);
            registerProgramLoader(&s_loader);
            s_release = false;
            s_ran = 0;
            s_after_exit = false;
            std::lock_guard<std::mutex> held(s_lock);
            s_args.clear();
        }
        ~Scope()
        {
            s_release = true;
            registerProgramLoader(nullptr);
            SessionManager::setCurrent(nullptr);
        }
    };

    /**
     * @brief Writes a fake image naming entry which at path.
     */
    void image(const char *path, char which)
    {
        char bytes[5] = {'F', 'A', 'K', 'E', which};
        __i_fs.writeFile(path, bytes, 5);
    }

    /**
     * @brief Passes the loop until done is true; false at the timeout.
     */
    template <typename Done>
    bool serveUntil(Done done)
    {
        uint32_t start = (uint32_t)__i_dvc_ctrl.millis_now();
        while ((uint32_t)__i_dvc_ctrl.millis_now() - start < 10000)
        {
            if (done())
            {
                return true;
            }
            __task_scheduler.run();
            __i_dvc_ctrl.wait(1);
        }
        return false;
    }

    /**
     * @brief Waits from the loop until the program ended; its status, or -999.
     */
    int32_t waitFor(pdiutil::task_id_t pid)
    {
        int32_t status = -999;
        int32_t ret = PDI_ERR_AGAIN;
        serveUntil([&]() { ret = programWait(pid, status); return PDI_ERR_AGAIN != ret; });
        return (PDI_OK == ret) ? status : -999;
    }
}

TEST(program_process, the_words_given_reach_the_program_and_its_return_is_its_status)
{
    Scope scope;
    image("/pp-args.bin", '0');
    const char *argv[] = {"pp-args", "one", "two words"};
    pdiutil::task_id_t pid = -1;
    ASSERT_EQ(programSpawn("/pp-args.bin", 3, argv, nullptr, true, pid), PDI_OK);
    ASSERT_TRUE(pid >= 0);
    ASSERT_EQ(waitFor(pid), 3);
    std::lock_guard<std::mutex> held(s_lock);
    ASSERT_EQ(s_args, std::string("pp-args one two words"));
}

TEST(program_process, a_program_given_no_words_sees_its_path_as_the_first)
{
    Scope scope;
    image("/pp-path.bin", '0');
    pdiutil::task_id_t pid = -1;
    ASSERT_EQ(programSpawn("/pp-path.bin", 0, nullptr, nullptr, true, pid), PDI_OK);
    ASSERT_EQ(waitFor(pid), 1);
    std::lock_guard<std::mutex> held(s_lock);
    ASSERT_EQ(s_args, std::string("/pp-path.bin"));
}

TEST(program_process, exit_from_any_depth_ends_the_program_with_that_status)
{
    Scope scope;
    image("/pp-exit.bin", '1');
    pdiutil::task_id_t pid = -1;
    ASSERT_EQ(programSpawn("/pp-exit.bin", 0, nullptr, nullptr, true, pid), PDI_OK);
    ASSERT_EQ(waitFor(pid), 7);
    ASSERT_FALSE(s_after_exit.load());
    ASSERT_EQ(s_loader.m_loaded.load(), 0);
}

TEST(program_process, waiting_while_it_runs_says_ask_again_and_the_status_comes_once)
{
    Scope scope;
    image("/pp-held.bin", '2');
    pdiutil::task_id_t pid = -1;
    ASSERT_EQ(programSpawn("/pp-held.bin", 0, nullptr, nullptr, true, pid), PDI_OK);
    ASSERT_TRUE(serveUntil([]() { return s_ran.load() > 0; }));
    int32_t status = -1;
    ASSERT_EQ(programWait(pid, status), PDI_ERR_AGAIN);
    ASSERT_EQ(programWait(pid, status), PDI_ERR_AGAIN);
    s_release = true;
    ASSERT_EQ(waitFor(pid), 3);
    ASSERT_EQ(programWait(pid, status), PDI_ERR_NOT_FOUND);
}

TEST(program_process, a_program_nobody_waits_for_frees_itself_and_cannot_be_waited_for)
{
    Scope scope;
    image("/pp-free.bin", '0');
    pdiutil::task_id_t pid = -1;
    ASSERT_EQ(programSpawn("/pp-free.bin", 0, nullptr, nullptr, false, pid), PDI_OK);
    ASSERT_TRUE(serveUntil([]() { return s_ran.load() > 0 && 0 == s_loader.m_loaded.load(); }));
    int32_t status = -1;
    ASSERT_EQ(programWait(pid, status), PDI_ERR_NOT_FOUND);
}

TEST(program_process, a_program_prints_to_the_terminal_it_was_given)
{
    Scope scope;
    image("/pp-print.bin", '3');
    pditest::StringTerminal term;
    pdiutil::task_id_t pid = -1;
    ASSERT_EQ(programSpawn("/pp-print.bin", 0, nullptr, &term, true, pid), PDI_OK);
    ASSERT_EQ(waitFor(pid), 0);
    ASSERT_TRUE(saw(term.captured(), "from the program"));
}

TEST(program_process, the_program_waits_until_the_one_who_started_it_has_its_id)
{
    Scope scope;
    image("/pp-gate.bin", '0');
    pdiutil::task_id_t pid = -1;
    pdiutil::task_id_t seen = -1;
    int ran = -1;
    ASSERT_EQ(programSpawn("/pp-gate.bin", 0, nullptr, nullptr, true, pid,
                           [&](pdiutil::task_id_t id) {
                               std::this_thread::sleep_for(std::chrono::milliseconds(100));
                               seen = id;
                               ran = s_ran.load();
                           }),
              PDI_OK);
    ASSERT_EQ(seen, pid);
    ASSERT_EQ(ran, 0);
    ASSERT_EQ(waitFor(pid), 1);
}

TEST(program_process, only_the_one_who_started_it_may_wait_for_it)
{
    Scope scope;
    image("/pp-owner.bin", '2');
    pditest::StringTerminal term;
    session_t *s = SessionManager::attach(&term);
    s->m_loginAt = 5101;
    SessionManager::setCurrent(s);
    pdiutil::task_id_t pid = -1;
    ASSERT_EQ(programSpawn("/pp-owner.bin", 0, nullptr, nullptr, true, pid), PDI_OK);
    SessionManager::setCurrent(nullptr);
    int32_t status = -1;
    ASSERT_EQ(programWait(pid, status), PDI_ERR_NOT_FOUND);
    SessionManager::setCurrent(s);
    s_release = true;
    ASSERT_EQ(waitFor(pid), 3);
    SessionManager::detach(&term);
}

TEST(program_process, a_missing_file_a_wrong_image_and_no_loader_are_each_refused)
{
    Scope scope;
    pdiutil::task_id_t pid = 5;
    ASSERT_EQ(programSpawn("/pp-none.bin", 0, nullptr, nullptr, true, pid), PDI_ERR_NOT_FOUND);
    ASSERT_EQ(pid, -1);
    __i_fs.writeFile("/pp-text.bin", "hello", 5);
    ASSERT_EQ(programSpawn("/pp-text.bin", 0, nullptr, nullptr, true, pid), PDI_ERR_INVALID_ARG);
    image("/pp-range.bin", '9');
    ASSERT_EQ(programSpawn("/pp-range.bin", 0, nullptr, nullptr, true, pid), PDI_ERR_RANGE);
    registerProgramLoader(nullptr);
    image("/pp-args.bin", '0');
    ASSERT_EQ(programSpawn("/pp-args.bin", 0, nullptr, nullptr, true, pid), PDI_ERR_NOT_SUPPORTED);
    ASSERT_FALSE(programIsCaller());
    programExit(4);
}

TEST(program_process, exec_starts_the_program_with_the_words_after_its_path)
{
    Scope scope;
    image("/pp-exec.bin", '0');
    pditest::Shell shell;
    ASSERT_TRUE(saw(shell.run("exec /pp-exec.bin -v two"), "Started : pid"));
    ASSERT_TRUE(serveUntil([]() { return s_ran.load() > 0 && 0 == s_loader.m_loaded.load(); }));
    std::lock_guard<std::mutex> held(s_lock);
    ASSERT_EQ(s_args, std::string("/pp-exec.bin -v two"));
}

TEST(program_process, exec_says_the_id_before_the_program_prints)
{
    Scope scope;
    image("/pp-order.bin", '3');
    pditest::Shell shell;
    for (int i = 0; i < 5; i++)
    {
        s_ran = 0;
        std::string out = shell.run("exec /pp-order.bin");
        ASSERT_TRUE(serveUntil([]() { return s_ran.load() > 0 && 0 == s_loader.m_loaded.load(); }));
        out += shell.run("");
        size_t started = out.find("Started : pid");
        size_t printed = out.find("from the program");
        ASSERT_TRUE(std::string::npos != started);
        ASSERT_TRUE(std::string::npos == printed || started < printed);
    }
}

#ifdef ENABLE_POSIX_API
TEST(program_process, a_program_finds_the_posix_calls_and_the_version_by_name_and_nothing_else)
{
    ASSERT_TRUE(programExportedSymbol("pdi_open") == (void *)&pdi_open);
    ASSERT_TRUE(programExportedSymbol("pdi_waitpid") == (void *)&pdi_waitpid);
    ASSERT_TRUE(programExportedSymbol("pdi_write") == (void *)&pdi_write);
    ASSERT_TRUE(programExportedSymbol("pdi_abi_version") == (void *)&pdi_abi_version);
    ASSERT_EQ(pdi_abi_version, ((uint32_t)PDI_ABI_MAJOR << 16) | PDI_ABI_MINOR);
    ASSERT_TRUE(nullptr != programExportedSymbol("pdi_abi_major_1"));
    ASSERT_TRUE(nullptr == programExportedSymbol("pdi_abi_major_2"));
    ASSERT_TRUE(nullptr == programExportedSymbol("pdi_no_such_call"));
    ASSERT_TRUE(nullptr == programExportedSymbol("printf"));
    ASSERT_TRUE(nullptr == programExportedSymbol(""));
    ASSERT_TRUE(nullptr == programExportedSymbol(nullptr));
}

TEST(program_process, spawn_and_waitpid_give_the_exit_status_and_a_program_is_refused_a_socket)
{
    Scope scope;
    image("/pp-sock.bin", '4');
    image("/pp-pexit.bin", '5');
    char *const argv[] = {(char *)"pp-sock", nullptr};
    pdi_pid_t pid = -1;
    ASSERT_EQ(pdi_spawn(&pid, "/pp-sock.bin", argv), 0);
    int status = 0;
    pdi_pid_t got = 0;
    ASSERT_TRUE(serveUntil([&]() { got = pdi_waitpid(pid, &status, PDI_WNOHANG); return 0 != got; }));
    ASSERT_EQ(got, pid);
    ASSERT_TRUE(PDI_WIFEXITED(status));
    ASSERT_EQ(PDI_WEXITSTATUS(status), ENOTSUP);

    ASSERT_EQ(pdi_spawn(&pid, "/pp-pexit.bin", nullptr), 0);
    ASSERT_TRUE(serveUntil([&]() { got = pdi_waitpid(pid, &status, PDI_WNOHANG); return 0 != got; }));
    ASSERT_EQ(PDI_WEXITSTATUS(status), 9);

    ASSERT_EQ(pdi_waitpid(pid, &status, PDI_WNOHANG), -1);
    ASSERT_EQ(pdi_errno, ECHILD);
    ASSERT_EQ(pdi_waitpid(pid, &status, 0), -1);
    ASSERT_EQ(pdi_spawn(&pid, "/pp-none.bin", nullptr), ENOENT);
    registerProgramLoader(nullptr);
    ASSERT_EQ(pdi_spawn(&pid, "/pp-pexit.bin", nullptr), ENOSYS);
}
#endif

#endif
