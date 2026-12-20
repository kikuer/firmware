#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    char buf[128];
    int fd;
    ssize_t n;
    if (argc != 2) { fprintf(stderr, "usage: %s /dev/sh3001\n", argv[0]); return 2; }
    fd = open(argv[1], O_RDONLY);
    if (fd < 0) { perror("open"); return 1; }
    do { n = read(fd, buf, sizeof buf - 1); } while (n < 0 && errno == EINTR);
    close(fd);
    if (n <= 0) { if (n < 0) perror("read"); else fprintf(stderr, "empty sensor snapshot\n"); return 1; }
    buf[n] = '\0';
    printf("SH3001 raw gyro: %s", buf);
    return 0;
}
