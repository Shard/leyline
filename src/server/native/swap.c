// Becomes another build of the server, in place: the same process, with its connections still open. And who is at the
// other end of one, which Blood's own library doesn't say.
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <string.h>
#include <sys/socket.h>
#include <stddef.h>
#include <stdlib.h>
#include <unistd.h>

extern char **environ;

// Blood keeps objects of up to 64 bytes in pages of its own, and there loses those that one thread makes and another frees,
// as every packet is here, if they share a page with any that stay: some megabytes an hour (0.0.28 to 0.0.30). Without
// those pages nothing is lost. This is read when the program begins, before any of its own code; what is set outside counts.
__attribute__((constructor(101))) static void ley_early(void) { setenv("BLOOD_RT_NOCACHE", "1", 0); }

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

// The IPv4 address a socket is connected to, or 0.
unsigned int ley_peer(int fd) {
    struct sockaddr_storage a;
    socklen_t n = sizeof a;
    memset(&a, 0, sizeof a);
    if (getpeername(fd, (struct sockaddr *)&a, &n) != 0) return 0;
    if (a.ss_family == AF_INET) return ntohl(((struct sockaddr_in *)&a)->sin_addr.s_addr);
    if (a.ss_family == AF_INET6) {
        const unsigned char *b = ((struct sockaddr_in6 *)&a)->sin6_addr.s6_addr;
        if (IN6_IS_ADDR_V4MAPPED(&((struct sockaddr_in6 *)&a)->sin6_addr)) return (unsigned)b[12] << 24 | b[13] << 16 | b[14] << 8 | b[15];
    }
    return 0;
}
