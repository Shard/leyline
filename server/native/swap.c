// Becomes another build of the server, in place: the same process, with its connections still open.
#include <errno.h>
#include <fcntl.h>
#include <stddef.h>
#include <stdlib.h>
#include <unistd.h>

extern char **environ;

// `fds` stay open across it; everything else closes. Returns an error number, or not at all.
int ley_become(const char *path, const char *carry, const int *fds, size_t n) {
    for (size_t i = 0; i < n; i++) fcntl(fds[i], F_SETFD, 0);
    setenv("LEYLINE_CARRY", carry, 1);
    char *const argv[] = {(char *)path, (char *)"serve", NULL};
    execve(path, argv, environ);
    int why = errno;
    unsetenv("LEYLINE_CARRY");
    for (size_t i = 0; i < n; i++) fcntl(fds[i], F_SETFD, FD_CLOEXEC);
    return why;
}
