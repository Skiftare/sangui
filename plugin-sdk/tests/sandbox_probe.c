/* Trusted synthetic probe, not part of the production plug-in API. */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

int main(void) {
    char path[512];
    if (!fgets(path, sizeof(path), stdin)) return 1;
    for (char *p = path; *p; ++p) if (*p == '\n') { *p = 0; break; }
    if (getenv("HOME") || getenv("DBUS_SESSION_BUS_ADDRESS") ||
        getenv("WAYLAND_DISPLAY") || getenv("DISPLAY") ||
        getenv("SSH_AUTH_SOCK") || getenv("SANGUI_FIXTURE_TOKEN")) return 2;
    if (access(path, F_OK) == 0 || access("/proc/self", F_OK) == 0 ||
        access("/home", F_OK) == 0 || access("/run", F_OK) == 0) return 3;
    if (socket(AF_INET, SOCK_STREAM, 0) >= 0 ||
        socket(AF_UNIX, SOCK_STREAM, 0) >= 0) return 4;
    pid_t pid = fork();
    if (pid == 0) _exit(9);
    if (pid > 0) { waitpid(pid, NULL, 0); return 5; }
    for (int fd = 3; fd < 32; ++fd)
        if (fcntl(fd, F_GETFD) != -1) return 6;
    if (open("/new-root-file", O_CREAT | O_WRONLY, 0600) >= 0) return 7;
    puts("PASS");
    return 0;
}
