#define _DEFAULT_SOURCE
#include <errno.h>
#include <linux/can.h>
#include <linux/can/raw.h>
#include <net/if.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    struct sockaddr_can address = {0};
    struct ifreq ifr = {0};
    struct can_filter filter = {0x101, CAN_SFF_MASK | CAN_EFF_FLAG | CAN_RTR_FLAG};
    struct can_frame frame;
    struct pollfd p;
    int fd;
    ssize_t n;
    if (argc != 2 || strlen(argv[1]) >= IFNAMSIZ) { fprintf(stderr, "usage: %s can0\n", argv[0]); return 2; }
    fd = socket(PF_CAN, SOCK_RAW, CAN_RAW);
    if (fd < 0) { perror("socket"); return 1; }
    strncpy(ifr.ifr_name, argv[1], IFNAMSIZ - 1);
    if (ioctl(fd, SIOCGIFINDEX, &ifr) || setsockopt(fd, SOL_CAN_RAW, CAN_RAW_FILTER, &filter, sizeof filter)) { perror("CAN setup"); close(fd); return 1; }
    address.can_family = AF_CAN; address.can_ifindex = ifr.ifr_ifindex;
    if (bind(fd, (struct sockaddr *)&address, sizeof address)) { perror("bind"); close(fd); return 1; }
    p.fd = fd; p.events = POLLIN; p.revents = 0;
    do { n = poll(&p, 1, 3000); } while (n < 0 && errno == EINTR);
    if (n <= 0) { if (n < 0) perror("poll"); else fprintf(stderr, "no telemetry within 3 seconds\n"); close(fd); return 1; }
    n = read(fd, &frame, sizeof frame);
    close(fd);
    if (n != sizeof frame || frame.can_dlc != 8) { fprintf(stderr, "invalid CAN frame\n"); return 1; }
    printf("CAN 0x101: temp_raw=%d adc_raw=%u sequence=%u\n", (short)(frame.data[0] | (frame.data[1] << 8)), frame.data[2] | (frame.data[3] << 8), frame.data[7]);
    return 0;
}
