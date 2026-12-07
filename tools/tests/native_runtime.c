#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static volatile sig_atomic_t signaled;
static void handle(int signal) { signaled = signal; }
#define CHECK(expr) do { if (!(expr)) { printf("FAIL %d errno %d\n", __LINE__, errno); return 1; } } while (0)

int main(int argc, char **argv)
{
    (void)argv;
    if (argc > 1) {
        CHECK(fcntl(9, F_GETFD) == -1 && errno == EBADF);
        CHECK(fcntl(10, F_GETFD) == 0);
        return 17;
    }
    const char *data_path = "D:/stage3.dat";
    int fd = open(data_path, O_CREAT | O_EXCL | O_RDWR, 0600);
    CHECK(fd >= 0 && write(fd, "abcd", 4) == 4 && lseek(fd, 0, SEEK_SET) == 0);
    CHECK(dup2(fd, 9) == 9 && fcntl(9, F_SETFD, FD_CLOEXEC) == 0);
    CHECK(dup2(fd, 10) == 10);
    int channel[2];
    CHECK(pipe(channel) == 0);
    struct pollfd ready = {channel[0], POLLIN, 0};
    CHECK(poll(&ready, 1, 15) == 0);
    pid_t child = fork();
    CHECK(child >= 0);
    if (!child) {
        close(channel[0]);
        struct timespec pause = {0, 40000000};
        nanosleep(&pause, 0);
        char byte;
        if (read(10, &byte, 1) != 1 || byte != 'a' || write(channel[1], "z", 1) != 1)
            _exit(90);
        char *const args[] = {"/bin/stage3check", "child", 0};
        execv(args[0], args);
        _exit(91);
    }
    close(channel[1]);
    char byte;
    CHECK(read(channel[0], &byte, 1) == 1 && byte == 'z');
    CHECK(read(fd, &byte, 1) == 1 && byte == 'b');
    int status;
    CHECK(waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 17);
    CHECK(!close(channel[0]) && !close(fd) && !close(9) && !close(10) && !unlink(data_path));
    struct sigaction action = {0};
    action.sa_handler = handle;
    CHECK(sigaction(SIGUSR1, &action, 0) == 0);
    CHECK(kill(getpid(), SIGUSR1) == 0 && signaled == SIGUSR1);
    char *page = mmap(0, 4096, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    CHECK(page != MAP_FAILED);
    *page = 'x';
    CHECK(mprotect(page, 4096, PROT_READ) == 0 && *page == 'x' && munmap(page, 4096) == 0);
    struct sockaddr_un address = {.sun_family = AF_UNIX, .sun_path = "/tmp/stage3"};
    socklen_t length = offsetof(struct sockaddr_un, sun_path) + strlen(address.sun_path) + 1;
    int server = socket(AF_UNIX, SOCK_STREAM, 0), client = socket(AF_UNIX, SOCK_STREAM, 0);
    CHECK(server >= 0 && client >= 0);
    CHECK(!bind(server, (void *)&address, length) && !listen(server, 1) &&
          !connect(client, (void *)&address, length));
    int peer = accept(server, 0, 0);
    CHECK(peer >= 0 && write(peer, "s", 1) == 1 && read(client, &byte, 1) == 1 && byte == 's');
    CHECK(close(peer) == 0 && read(client, &byte, 1) == 0);
    puts("STAGE THREE SUBSYSTEMS OK");
    return 0;
}
