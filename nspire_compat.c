/* Compatibility shims for the TI-Nspire (Ndless) build. */

#include <errno.h>
#include <sys/types.h>

/*
 * libretro-common's vfs_implementation.c calls ftruncate() from
 * retro_vfs_file_truncate_impl(), but Ndless libc does not provide it,
 * which failed the link with "undefined reference to `ftruncate'".
 * There is no fd-based truncate on the Nspire filesystem, so report
 * ENOSYS; callers (filestream_truncate) already handle failure.
 */
int ftruncate(int fd, off_t length)
{
   (void)fd;
   (void)length;
   errno = ENOSYS;
   return -1;
}
