#ifndef INDUSTRIAL_BOARD_SERIAL_H
#define INDUSTRIAL_BOARD_SERIAL_H
#include <stddef.h>
#include <stdint.h>

/* RS-232 and RS-485 are opt-in until the board jumpers and peers are tested. */
#ifndef BOARD_RS232_ENABLE
#define BOARD_RS232_ENABLE 0
#endif
#ifndef BOARD_RS485_ENABLE
#define BOARD_RS485_ENABLE 0
#endif
typedef enum { BOARD_UART = 0, BOARD_RS232, BOARD_RS485, BOARD_SERIAL_COUNT } board_serial_port_t;
typedef struct {
    volatile uint32_t ready, received, errors, dropped, transmitted;
} board_serial_status_t;
extern board_serial_status_t board_serial_status[BOARD_SERIAL_COUNT];
void board_serial_init(void);
/* Single consumer per port; returns 1 if a byte was read, otherwise 0. */
int board_serial_read(board_serial_port_t port, uint8_t *byte);
/* Explicit requests only, at most 32 bytes; never call from interrupt context. */
int board_serial_write(board_serial_port_t port, const uint8_t *data, size_t size);
#endif
