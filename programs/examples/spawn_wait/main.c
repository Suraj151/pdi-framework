/* spawn_wait : a program that starts a copy of itself and waits for it
 *
 * Started with no arguments, it starts itself again with "child", waits for
 * that copy with pdi_waitpid and prints the status it ended with. The copy
 * ends with pdi_exit(7) from two calls deep, without returning through them.
 *   exec /apps/spawn_wait.app.elf
 */

#include <string.h>

#include "pdi_program.h"

static void print(const char *text)
{
    pdi_write(1, text, strlen(text));
}

static void leave(int depth)
{
    if (0 == depth) {
        pdi_exit(7);
        return;
    }
    leave(depth - 1);
}

int main(int argc, char *argv[])
{
    (void)pdi_abi_major_1;
    if (argc > 1 && 0 == strcmp(argv[1], "child")) {
        leave(2);
        return 1;
    }
    char *args[] = {argv[0], "child", NULL};
    pdi_pid_t pid = -1;
    if (0 != pdi_spawn(&pid, argv[0], args)) {
        print("spawn_wait: could not start the copy\n");
        return 1;
    }
    int status = 0;
    if (pdi_waitpid(pid, &status, 0) != pid) {
        print("spawn_wait: wait failed\n");
        return 2;
    }
    char line[] = "spawn_wait: the copy ended with status 0\n";
    line[39] = (char)('0' + ((status >> 8) & 0xff) % 10);
    print(line);
    return 0;
}
