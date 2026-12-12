/* hello_args : the words a program is given, and the status it returns
 *
 * Prints each argument on the terminal it was started from and returns how
 * many there were, which the starter reads as its status:
 *   exec /apps/hello_args.app.elf one two      prints three lines
 */

#include <string.h>

#include "pdi_program.h"

static void print(const char *text)
{
    pdi_write(1, text, strlen(text));
}

int main(int argc, char *argv[])
{
    (void)pdi_abi_major_1;
    for (int i = 0; i < argc; i++) {
        char index[4] = {'[', (char)('0' + i % 10), ']', ' '};
        pdi_write(1, index, sizeof(index));
        print(argv[i]);
        print("\n");
    }
    return argc;
}
