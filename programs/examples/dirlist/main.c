/* dirlist : the names in a directory, read through the POSIX layer
 *
 * Lists the directory given as the first argument, or / when none is, with
 * pdi_opendir and pdi_readdir, one name per line marked d for a directory;
 * returns how many entries it found.
 *   exec /apps/dirlist.app.elf /apps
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
    const char *path = (argc > 1) ? argv[1] : "/";
    PDI_DIR *dir = pdi_opendir(path);
    if (NULL == dir) {
        print("dirlist: cannot open the directory\n");
        return 0;
    }
    int count = 0;
    struct pdi_dirent *entry = NULL;
    while (NULL != (entry = pdi_readdir(dir))) {
        print((PDI_DT_DIR == entry->d_type) ? "d " : "- ");
        print(entry->d_name);
        print("\n");
        count++;
    }
    pdi_closedir(dir);
    print("dirlist: done\n");
    return count;
}
