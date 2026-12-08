#include "native.h"
#include "generated_graph.h"

/* Small staged parameter transaction, separate from program compilation. The
 * 32-change limit applies to one atomic edit, not graph/timer capacity.
 * Notes: ../../../docs/firmware-example.md. */
static uint16_t staged_ids[32];
static int32_t staged_values[32];
static uint8_t staged_count, staging;
static uint32_t transaction, committed;

static uint32_t read32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static void write32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24);
}
static void write16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }

/* The app thread processes a packet between scans. Commit validates all values
 * before any assignment, and retries of BEGIN/COMMIT do not repeat the edit. */
uint8_t ng_packet(uint8_t *p, uint8_t length)
{
    uint8_t command, count = 0, i, ok = 0, size = 13;
    uint16_t index;
    int32_t value;
    uint32_t image, tx;
    if (length < 12 || p[0] != 'N' || p[1] != 'G' || p[2] != 1) return 0;
    command = p[3]; image = read32(p + 6); index = p[10] | ((uint16_t)p[11] << 8);
    if (command == 1 && length == 12 && (image == 0 || image == NG_IMAGE_ID)) {
        write32(p + 13, NG_IMAGE_ID); p[17] = ng_running;
        write16(p + 18, NG_NODE_COUNT); write16(p + 20, NG_SYMBOL_COUNT);
        write16(p + 22, NG_PARAMETER_COUNT); write32(p + 24, ng_scans);
        write32(p + 28, ng_parameter_version); write32(p + 32, ng_overruns);
        write32(p + 36, ng_clock_faults); write16(p + 40, ng_last_scan_ticks);
        write16(p + 42, ng_max_scan_ticks); size = 44; ok = 1;
    } else if (image == NG_IMAGE_ID) {
        if ((command == 2 || command == 3 || command == 8) && length == 13) {
            count = p[12];
            if (count > 32) { p[12] = 1; return 13; }
            ok = 1;
            for (i = 0; i < count; ++i) {
                if (command == 8) {
                    if (index + i >= NG_NODE_COUNT) { ok = 0; break; }
                    p[13 + i] = ng_node_state(index + i);
                } else {
                    if (!(command == 2 ? ng_read(index + i, &value) : ng_parameter_read(index + i, &value))) { ok = 0; break; }
                    write32(p + 13 + i * 4, (uint32_t)value);
                }
            }
            size = ok ? 13 + count * (command == 8 ? 1 : 4) : 13;
        } else if (command == 4 && length == 12 && index <= 1) { ng_run((uint8_t)index); ok = 1; }
        else if (command == 5 && length == 16) {
            tx = read32(p + 12);
            if (tx && tx != committed) {
                if (!staging || transaction != tx) { transaction = tx; staged_count = 0; staging = 1; }
                ok = 1;
            }
        } else if (command == 6 && length == 20 && staging && read32(p + 12) == transaction) {
            value = (int32_t)read32(p + 16);
            if (ng_parameter_valid(index, value)) {
                for (i = 0; i < staged_count && staged_ids[i] != index; ++i) {}
                if (i < 32) {
                    staged_ids[i] = index; staged_values[i] = value;
                    if (i == staged_count) ++staged_count;
                    ok = 1;
                } else staging = 0;
            } else staging = 0;
        } else if (command == 7 && length == 16) {
            tx = read32(p + 12);
            if (tx && tx == committed) ok = 1;
            else if (staging && tx == transaction) {
                for (i = 0; i < staged_count; ++i) ng_parameter_write(staged_ids[i], staged_values[i]);
                ++ng_parameter_version; committed = transaction; staging = 0; ok = 1;
            }
        }
    }
    p[12] = ok ? 0 : 1;
    return size;
}
