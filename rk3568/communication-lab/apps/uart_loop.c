#define _DEFAULT_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>

static long long now_ms(void)
{
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC, &t)) return -1;
    return (long long)t.tv_sec * 1000 + t.tv_nsec / 1000000;
}
int main(int argc, char **argv)
{
    static const unsigned char pattern[] = "RK3568-UART-TEST";
    unsigned char received[sizeof(pattern) - 1];
    size_t sent = 0, got = 0;
    int fd, rc = 1, saved = 0;
    struct termios old, cfg;
    long long deadline;
    if (argc != 2) { fprintf(stderr, "usage: %s /dev/ttySx\n", argv[0]); return 2; }
    fd = open(argv[1], O_RDWR | O_NOCTTY | O_NONBLOCK);
    if (fd < 0) { perror("open"); return 1; }
    if (tcgetattr(fd, &old)) { perror("tcgetattr"); goto out; }
    saved = 1; cfg = old;
    cfmakeraw(&cfg);
    cfg.c_cflag &= ~(CSIZE | PARENB | CSTOPB | CRTSCTS);
    cfg.c_cflag |= CS8 | CLOCAL | CREAD;
    if (cfsetispeed(&cfg, B115200) || cfsetospeed(&cfg, B115200) || tcsetattr(fd, TCSANOW, &cfg) || tcflush(fd, TCIFLUSH)) {
        perror("configure"); goto out;
    }
    deadline = now_ms();
    if (deadline < 0) { perror("clock_gettime"); goto out; }
    deadline += 3000;
    while (got < sizeof received) {
        struct pollfd p = {fd, (short)(POLLIN | (sent < sizeof received ? POLLOUT : 0)), 0};
        long long left = deadline - now_ms();
        int n;
        if (left <= 0) { fprintf(stderr, "timeout: sent=%zu received=%zu\n", sent, got); goto out; }
        n = poll(&p, 1, (int)left);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) { if (n < 0) perror("poll"); else fprintf(stderr, "timeout\n"); goto out; }
        if (p.revents & (POLLERR | POLLHUP | POLLNVAL)) { fprintf(stderr, "serial device disconnected\n"); goto out; }
        if ((p.revents & POLLOUT) && sent < sizeof received) {
            ssize_t w = write(fd, pattern + sent, sizeof received - sent);
            if (w > 0) sent += (size_t)w;
            else if (w < 0 && errno != EAGAIN && errno != EINTR) { perror("write"); goto out; }
        }
        if (p.revents & POLLIN) {
            ssize_t r = read(fd, received + got, sizeof received - got);
            if (r > 0) got += (size_t)r;
            else if (r < 0 && errno != EAGAIN && errno != EINTR) { perror("read"); goto out; }
        }
    }
    if (memcmp(pattern, received, sizeof received)) { fprintf(stderr, "received bytes differ\n"); goto out; }
    printf("UART loopback passed: %zu bytes, 115200 8N1\n", got);
    rc = 0;
out:
    if (saved && tcsetattr(fd, TCSANOW, &old)) { perror("restore termios"); rc = 1; }
    close(fd);
    return rc;
}
