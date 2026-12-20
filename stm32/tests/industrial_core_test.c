#include "health_logic.h"
#include "parameter_store.h"
#include "telemetry_schedule.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static uint32_t words[PARAMETER_FLASH_SIZE / 4u];
static int writes_before_failure = -1;
static int read_word(uint32_t address, uint32_t *value) {
    if (address < PARAMETER_FLASH_BASE || address >= PARAMETER_FLASH_BASE + PARAMETER_FLASH_SIZE || (address & 3u)) return 0;
    *value = words[(address - PARAMETER_FLASH_BASE) / 4u]; return 1;
}
static int write_word(uint32_t address, uint32_t value) {
    uint32_t previous;
    if (!read_word(address, &previous) || (previous & value) != value || writes_before_failure == 0) return 0;
    if (writes_before_failure > 0) --writes_before_failure;
    words[(address - PARAMETER_FLASH_BASE) / 4u] = value; return 1;
}

int main(void) {
    telemetry_schedule_t tx;
    telemetry_schedule_init(&tx, 0xfffffff0u);
    assert(telemetry_schedule_due(&tx, 0xfffffff0u) && tx.sequence == 0);
    /* A rejected send does not advance the sequence or the deadline. */
    assert(telemetry_schedule_due(&tx, 0xfffffff1u) && tx.sequence == 0);
    telemetry_schedule_sent(&tx, 0xfffffff1u);
    assert(!telemetry_schedule_due(&tx, 0x00000020u) && tx.sequence == 1);
    assert(telemetry_schedule_due(&tx, 0x00000055u));
    assert(!can_transmission_expired(0x000003d7u, 0xfffffff0u));
    assert(can_transmission_expired(0x000003d8u, 0xfffffff0u));
    health_state_t h;
    health_init(&h, 0xfffffff0u);
    assert(health_update(&h, 0x00000020u, 5000u, 1, 250, 350, 0) == 0);
    assert(health_update(&h, 0x00001400u, 5000u, 1, 250, 350, 0) == HEALTH_PEER_TIMEOUT);
    health_heartbeat(&h, 0x00001401u);
    assert(health_update(&h, 0x00001402u, 5000u, 1, 351, 350, 0) == HEALTH_HIGH_TEMPERATURE);
    assert(health_update(&h, 0x00001403u, 5000u, 1, 345, 350, 0) == HEALTH_HIGH_TEMPERATURE);
    assert(health_update(&h, 0x00001404u, 5000u, 1, 340, 350, 0) == 0);
    assert(health_update(&h, 10000u, 5000u, 0, 0, 350, 1) == HEALTH_TASK_ERROR);
    health_heartbeat(&h, 17000u);
    assert(health_update(&h, 17000u, 5000u, 0, 0, 350, 0) == HEALTH_SENSOR_ERROR);
    assert(health_update(&h, 17001u, 5000u, 1, 250, 350, 0) == 0);

    memset(words, 0xff, sizeof words);
    const parameter_storage_t storage = {read_word, write_word};
    parameters_t p;
    assert(parameters_load(&storage, &p) == 0 && p.temperature_tenths == 350 && p.timeout_seconds == 5);
    assert(!parameters_save(&storage, (parameters_t){10, 5}));
    assert(parameters_save(&storage, (parameters_t){380, 6}));
    for (int cut = 0; cut < 4; ++cut) {
        writes_before_failure = cut;
        assert(!parameters_save(&storage, (parameters_t){420, 7}));
        writes_before_failure = -1;
        assert(parameters_load(&storage, &p) == 1 && p.temperature_tenths == 380 && p.timeout_seconds == 6);
    }
    assert(parameters_save(&storage, (parameters_t){410, 8}));
    assert(parameters_load(&storage, &p) == 1 && p.temperature_tenths == 410 && p.timeout_seconds == 8);
    words[4u * 4u + 2u] ^= 1u; /* Corrupt latest record checksum, fall back. */
    assert(parameters_load(&storage, &p) == 1 && p.temperature_tenths == 380);
    memset(words, 0, sizeof words);
    assert(!parameters_save(&storage, (parameters_t){350, 5}));
    puts("industrial health and parameter tests passed");
}
