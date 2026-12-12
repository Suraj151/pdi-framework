/***************************** Mounted Stack **********************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

One mount for the whole binary. The unit tier reaches the root filesystem
directly and the system tier reaches it through the dispatcher, but there is
only ever one LittleFS on the emulated flash — mounting it twice leaks the
first mount's buffers and leaves two views of the same blocks.

Author          : Suraj I.
created Date    : 16th Aug 2026
******************************************************************************/

#ifndef _PDITEST_MOUNTED_STACK_H_
#define _PDITEST_MOUNTED_STACK_H_

#include <interface/pdi.h>
#include <service_provider/database/DatabaseServiceProvider.h>
#ifdef ENABLE_PROCFS
#include <interface/pdi/impl/modules/storage/ProcFsFileSystemInterfaceImpl.h>
#endif
#ifdef ENABLE_SYSFS
#include <interface/pdi/impl/modules/storage/SysFsFileSystemInterfaceImpl.h>
#endif
#ifdef ENABLE_DEVFS
#include <interface/pdi/impl/modules/storage/DevFsFileSystemInterfaceImpl.h>
#endif
#ifdef ENABLE_TMPFS
#include <interface/pdi/impl/modules/storage/TmpFsFileSystemInterfaceImpl.h>
#endif

namespace pditest
{

/**
 * @brief The root filesystem, formatted and mounted on first use.
 * @return The mounted filesystem, or nullptr if it would not mount.
 */
inline FileSystemInterface *rootFs()
{
    static bool ready = false;
    static bool mounted = false;

    if (!ready)
    {
        ready = true;
        __i_storage.eraseAll();
        mounted = (PDI_OK == __i_rootfs.init());
    }

    return mounted ? &__i_rootfs : nullptr;
}

/**
 * @brief The dispatcher with the same mount table PdiStack brings up.
 *
 * The root filesystem is mounted through rootFs, and the synthetic backends
 * hold no storage, so nothing here mounts anything a second time.
 */
inline VfsFileSystemInterfaceImpl *mountedVfs()
{
    static bool ready = false;

    if (!ready)
    {
        ready = true;
        rootFs();
        __i_fs.mount(FILE_SEPARATOR, &__i_rootfs, "rootfs", VFS_TYPE_LITTLEFS);
#ifdef ENABLE_PROCFS
        __i_fs.mount("/proc", &__i_procfs, "procfs", VFS_TYPE_PROCFS);
#endif
#ifdef ENABLE_SYSFS
        __i_fs.mount("/sys", &__i_sysfs, "sysfs", VFS_TYPE_SYSFS);
#endif
#ifdef ENABLE_DEVFS
        __i_fs.mount("/dev", &__i_devfs, "devfs", VFS_TYPE_DEVFS);
#endif
#ifdef ENABLE_TMPFS
        __i_fs.mount("/tmp", &__i_tmpfs, "tmpfs", VFS_TYPE_TMPFS);
#endif
    }

    return &__i_fs;
}

/**
 * @brief The record store, registered and mounted on the same filesystem.
 *
 * Without this the layout is never mounted, so every set on a config table is
 * refused and a test that reads one back sees only the struct defaults.
 */
inline DatabaseServiceProvider *mountedDb()
{
    static bool ready = false;

    if (!ready)
    {
        ready = true;
        mountedVfs();
        __database_service.initService();
    }

    return &__database_service;
}

} // namespace pditest

#endif // _PDITEST_MOUNTED_STACK_H_
