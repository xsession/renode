/* Weak system-call stubs for building the nRF5 SDK 12 examples with a current newlib. The SDK's retarget.c
 * defines _write/_read; newer libnosys defines them strongly, which clashes (or wins). These weak versions give
 * way to the SDK's and cover the rest of what newlib-nano references. */
#include <errno.h>
#include <sys/stat.h>
#include <stddef.h>

extern char end;
static char *heap = &end;

__attribute__((weak)) void *_sbrk(ptrdiff_t incr) { char *p = heap; heap += incr; return p; }
__attribute__((weak)) int _write(int fd, const char *b, int n) { (void)fd; (void)b; (void)n; errno = ENOSYS; return -1; }
__attribute__((weak)) int _read(int fd, char *b, int n) { (void)fd; (void)b; (void)n; errno = ENOSYS; return -1; }
__attribute__((weak)) int _close(int fd) { (void)fd; return -1; }
__attribute__((weak)) int _fstat(int fd, struct stat *st) { (void)fd; st->st_mode = S_IFCHR; return 0; }
__attribute__((weak)) int _isatty(int fd) { (void)fd; return 1; }
__attribute__((weak)) int _lseek(int fd, int o, int w) { (void)fd; (void)o; (void)w; return 0; }
__attribute__((weak)) void _exit(int c) { (void)c; for(;;) { } }
__attribute__((weak)) int _kill(int p, int s) { (void)p; (void)s; errno = EINVAL; return -1; }
__attribute__((weak)) int _getpid(void) { return 1; }
