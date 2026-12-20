#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    const unsigned char tx[] = {0x00, 0x55, 0xaa, 0xff, 0x31, 0x68};
    unsigned char rx[sizeof tx];
    size_t got = 0;
    int fd;
    ssize_t n;
    if (argc != 2) { fprintf(stderr, "usage: %s /dev/atk_spi_loop\n", argv[0]); return 2; }
    fd = open(argv[1], O_RDWR);
    if (fd < 0) { perror("open"); return 1; }
    do { n = write(fd, tx, sizeof tx); } while (n < 0 && errno == EINTR);
    if (n != (ssize_t)sizeof tx) { if (n < 0) perror("SPI write"); else fprintf(stderr, "short SPI write\n"); close(fd); return 1; }
    while (got < sizeof rx) {
        n = read(fd, rx + got, sizeof rx - got);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) { if (n < 0) perror("SPI read"); else fprintf(stderr, "short SPI read\n"); close(fd); return 1; }
        got += (size_t)n;
    }
    close(fd);
    if (memcmp(tx, rx, sizeof tx)) { fprintf(stderr, "SPI loopback mismatch\n"); return 1; }
    printf("SPI loopback passed: %zu bytes\n", got);
    return 0;
}
