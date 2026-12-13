// Same as squat2, but SOCK_SEQPACKET - the type adbd's adbconnection listener uses and the
// type JDWP clients connect with. Unix abstract name lookup is type-scoped, so only the same
// type collides: if this bind reads EADDRINUSE while adbd holds the name, a boot-time squat
// with this type is guaranteed to occupy the exact namespace the probes use.
#include <errno.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

static socklen_t addr_for(const char *name, struct sockaddr_un *addr) {
    memset(addr, 0, sizeof(*addr));
    addr->sun_family = AF_UNIX;
    addr->sun_path[0] = '\0';
    memcpy(addr->sun_path + 1, name, strlen(name));
    return (socklen_t) (offsetof(struct sockaddr_un, sun_path) + 1 + strlen(name));
}

int main(int argc, char **argv) {
    const char *mode = argc > 1 ? argv[1] : "--hold";
    const char *name = argc > 2 ? argv[2] : "jdwp-control";

    struct sockaddr_un addr;
    socklen_t len = addr_for(name, &addr);
    int type = SOCK_SEQPACKET | SOCK_CLOEXEC;

    int fd = socket(AF_UNIX, type, 0);
    if (fd < 0) {
        fprintf(stderr, "socket: errno=%d (%s)\n", errno, strerror(errno));
        return 1;
    }

    if (strcmp(mode, "--connect") == 0) {
        int rc = connect(fd, (struct sockaddr *) &addr, len);
        if (rc == 0) {
            printf("connect @%s [seqpacket] -> ok\n", name);
        } else {
            printf("connect @%s [seqpacket] -> errno=%d (%s)\n", name, errno, strerror(errno));
        }
        close(fd);
        return rc == 0 ? 0 : 3;
    }

    if (bind(fd, (struct sockaddr *) &addr, len) < 0) {
        fprintf(stderr, "bind @%s [seqpacket] failed: errno=%d (%s)\n", name, errno,
                strerror(errno));
        close(fd);
        return errno == EADDRINUSE ? 2 : 1;
    }

    printf("bound @%s [seqpacket] without listening (pid %d)\n", name, (int) getpid());
    fflush(stdout);
    if (strcmp(mode, "--try") == 0) {
        close(fd);
        return 0;
    }
    for (;;) pause();
}
