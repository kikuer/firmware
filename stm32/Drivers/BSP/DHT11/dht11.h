#ifndef DHT11_H
#define DHT11_H

#include <stdint.h>

typedef enum
{
    DHT11_OK = 0,
    DHT11_TIMEBASE_ERROR,
    DHT11_NO_RESPONSE,
    DHT11_TIMING_ERROR,
    DHT11_CHECKSUM_ERROR,
    DHT11_RANGE_ERROR
} dht11_status_t;

/* Start pulls the line low. Wait at least 20 ms before finish. */
dht11_status_t dht11_init(void);
void dht11_start(void);
dht11_status_t dht11_finish(uint8_t raw[5]);

#endif
