/* files : a file written, read back and measured through the POSIX layer
 *
 * Writes a line to /tmp/program.txt, reads it back, removes the file and
 * prints whether the line came back whole; returns 0 when it did.
 *   exec /apps/files.app.elf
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
    const char line[] = "written by a loaded program\n";
    int fd = pdi_open("/tmp/program.txt", O_CREAT | O_WRONLY | O_TRUNC, 0644);
    if (fd < 0) {
        print("files: open for writing failed\n");
        return 1;
    }
    int wrote = pdi_write(fd, line, sizeof(line) - 1);
    pdi_close(fd);

    char back[64] = {0};
    fd = pdi_open("/tmp/program.txt", O_RDONLY, 0);
    int got = (fd >= 0) ? pdi_read(fd, back, sizeof(back) - 1) : -1;
    pdi_close(fd);
    pdi_unlink("/tmp/program.txt");

    int same = (wrote == (int)sizeof(line) - 1) && (got == wrote);
    for (int i = 0; same && i < wrote; i++) {
        same = (back[i] == line[i]);
    }
    print(same ? "files: wrote and read back the same line\n" : "files: what came back differs\n");
    return same ? 0 : 2;
}
