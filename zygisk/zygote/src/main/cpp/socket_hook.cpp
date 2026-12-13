#include <jni.h>
#include <dlfcn.h>
#include <cerrno>
#include <cstddef>
#include <cstring>

#include <sys/socket.h>
#include <sys/un.h>

#include <dobby.h>

#include "Logger.h"
#include "self_pin.h"

// The counterpart of the property mask, at the socket layer. With init.svc.adbd masked to
// "stopped", the remaining evidence a detector can see is the adbd endpoint itself: the
// /dev/socket/adbd node init leaves behind, and the abstract @jdwp-control / @adbd listeners
// adbd binds while it runs. Detectors do not list /proc/net/unix for these - they connect and
// compare errno against an absent-path control - so the lie has to be delivered from connect().
//
// ENOENT for the node (what connect returns when the file is not there at all) and
// ECONNREFUSED for the abstract names (what connect returns when nobody listens) are exactly
// the errno values a genuinely stopped adbd produces, so the answer stays consistent with a
// truthful device instead of merely failing.

namespace {

using connect_fn = int (*)(int, const struct sockaddr *, socklen_t);

connect_fn orig_connect = nullptr;
bool g_installed = false;

bool name_is(const char *p, size_t room, const char *want) {
    size_t n = strlen(want);
    if (n > room) return false;
    if (memcmp(p, want, n) != 0) return false;
    return n == room || p[n] == '\0';
}

bool path_is(const char *p, size_t room, const char *want) {
    size_t n = strlen(want);
    return n + 1 <= room && memcmp(p, want, n) == 0 && p[n] == '\0';
}

int my_connect(int fd, const struct sockaddr *addr, socklen_t len) {
    if (addr != nullptr && addr->sa_family == AF_UNIX &&
        len > offsetof(struct sockaddr_un, sun_path)) {
        auto *un = reinterpret_cast<const struct sockaddr_un *>(addr);
        size_t room = static_cast<size_t>(len) - offsetof(struct sockaddr_un, sun_path);
        const char *p = un->sun_path;
        if (p[0] == '\0') {
            size_t names = room - 1;
            if (name_is(p + 1, names, "jdwp-control") || name_is(p + 1, names, "adbd")) {
                errno = ECONNREFUSED;
                return -1;
            }
        } else if (path_is(p, room, "/dev/socket/adbd") ||
                   path_is(p, room, "/dev/socket/jdwp-control")) {
            errno = ENOENT;
            return -1;
        }
    }
    return orig_connect(fd, addr, len);
}

}  // namespace

extern "C" JNIEXPORT jint JNICALL
Java_com_strawing_duckusb_zygote_hook_Native_installSocketHooks(JNIEnv *, jobject) {
    if (g_installed) return 1;

    auto real_connect = reinterpret_cast<connect_fn>(dlsym(RTLD_DEFAULT, "connect"));
    if (real_connect == nullptr) {
        LOGE("connect not found, adb socket spoof not armed");
        return 0;
    }

    if (!pin_self()) {
        LOGE("module image could not be pinned (%s), adb socket spoof not armed", pin_self_error());
        return 0;
    }

    if (DobbyHook(reinterpret_cast<void *>(real_connect),
                  reinterpret_cast<dobby_dummy_func_t>(my_connect),
                  reinterpret_cast<dobby_dummy_func_t *>(&orig_connect)) != 0) {
        LOGE("failed to hook connect");
        return 0;
    }

    g_installed = true;
    LOGD("adb socket spoof armed");
    return 1;
}
