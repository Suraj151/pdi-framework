/* whoami : who a program runs as, and when
 *
 * Prints the program's own pid, the user it acts as, which is the one who
 * started it, and the time from the device's clock in seconds since 1970.
 *   exec /apps/whoami.app.elf
 */

#include <string.h>

#include "pdi_program.h"

static void print(const char *text)
{
    pdi_write(1, text, strlen(text));
}

static void number(int64_t v)
{
    char text[24];
    int i = sizeof(text) - 1;
    text[i] = '\0';
    if (v < 0) {
        v = 0;
    }
    do {
        text[--i] = (char)('0' + v % 10);
        v /= 10;
    } while (v && i > 0);
    print(&text[i]);
}

int main(int argc, char *argv[])
{
    (void)pdi_abi_major_1;
    print("whoami: pid ");
    number(pdi_getpid());
    print(", uid ");
    number(pdi_getuid());
    print(", time ");
    number(pdi_time(NULL));
    print("\n");
    return 0;
}
