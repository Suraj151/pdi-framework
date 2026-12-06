/***************************** LittleFS Wrapper *******************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 6th Apr 2025
******************************************************************************/

// #pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#define LFS_NAME_MAX 24
#define LFS_NO_DEBUG
#define LFS_NO_WARN
#define LFS_NO_ERROR

#include "littlefs/lfs_util.c"
#include "littlefs/lfs.c"

/**
 * @brief Reads a custom attribute of the entry lfs_dir_read last returned, from
 *        the metadata the directory walk already holds, so a listing reads each
 *        entry's attributes without finding the entry again by its path.
 * @param lfs The filesystem.
 * @param dir The directory being walked.
 * @param type The attribute's type.
 * @param buffer Where the attribute is read to.
 * @param size How many bytes the buffer holds.
 * @return The attribute's size, LFS_ERR_NOATTR when the entry has none,
 *         LFS_ERR_INVAL when the walk is not on an entry, or an error.
 */
lfs_ssize_t lfsw_dir_getattr(lfs_t *lfs, lfs_dir_t *dir, uint8_t type, void *buffer, lfs_size_t size) {
    if (dir->pos < 3 || 0 == dir->id) {
        return LFS_ERR_INVAL;
    }
    lfs_stag_t tag = lfs_dir_get(lfs, &dir->m, LFS_MKTAG(0x7ff, 0x3ff, 0),
            LFS_MKTAG(LFS_TYPE_USERATTR + type, dir->id - 1, lfs_min(size, lfs->attr_max)), buffer);
    if (tag < 0) {
        return (tag == LFS_ERR_NOENT) ? LFS_ERR_NOATTR : tag;
    }
    return lfs_tag_size(tag);
}

/**
 * @brief Opens a file with the configuration given, as lfs_file_opencfg does,
 *        for a file object the caller has just made and so cannot be open.
 * @param lfs The filesystem.
 * @param file The file object.
 * @param path The path of the file.
 * @param flags The LFS_O_* flags.
 * @param cfg The configuration, held by the caller until the file is closed.
 * @return 0, or an error.
 */
int lfsw_file_opencfg(lfs_t *lfs, lfs_file_t *file, const char *path, int flags, const struct lfs_file_config *cfg) {
    return lfs_file_opencfg_(lfs, file, path, flags, cfg);
}
