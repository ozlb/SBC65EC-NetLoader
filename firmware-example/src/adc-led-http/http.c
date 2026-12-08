#include "uip.h"
#include "adc-http.h"
#include "eeprom-read.h"
#include "adc-convert.h"
#include <string.h>
#ifdef ADC_FRAM_TEST
#include "fram-read.h"
#endif
#ifndef ADC_HTTP_HOST
#include "compiler-port.h"
#else
extern unsigned char PORTA, PORTB, PORTC, PORTF, PORTG;
extern unsigned char CCPR1L, CCPR2L, CCPR3L, CCPR4L;
extern unsigned char CCP1CON, CCP2CON, CCP3CON, CCP4CON;
#endif

#ifdef ADC_HTTP_HOST
#define RAM
#else
#if defined(__XC8)
#define RAM
#else
#define RAM __data
#endif
#endif

enum { REQUEST_LIMIT = 48, TX_LIMIT = 128 };
typedef struct {
    char request[REQUEST_LIMIT];
    unsigned int analog[12], pwm[4];
    unsigned char ports[5];
    unsigned int offset, body_length, header_bytes;
    unsigned char request_length, line_done, tail, state, sent, ticks, kind;
} http_state;
typedef RAM http_state *state_ptr;
/* One active transfer. Two TCP slots allow the preceding connection to close. */
static http_state state;
static struct uip_conn *active;
static unsigned int analog_values[12], index_address, index_length;
static unsigned int analog_ready;
static unsigned char index_valid;
/* Three bytes of persistent rejection evidence; no extra response buffer. */
static unsigned char last_drop;
static unsigned int last_drop_bytes;

static const char html_header[] = "HTTP/1.0 200 OK\r\nContent-Type: text/html\r\nContent-Encoding: gzip\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n";
static const char json_header[] = "HTTP/1.0 200 OK\r\nContent-Type: application/json\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n";
static const char missing_header[] = "HTTP/1.0 404 Not Found\r\nContent-Type: text/plain\r\nConnection: close\r\n\r\n";
static const char unavailable_header[] = "HTTP/1.0 503 Service Unavailable\r\nContent-Type: text/plain\r\nConnection: close\r\n\r\n";
static const char missing_body[] = "Read-only ADC monitor: use / or /live.cgi.\n";
static const char unavailable_body[] = "Monitor not ready. Check EEPROM image and ADC startup.\n";
static void drop_request(unsigned char reason)
{
    last_drop = reason;
    last_drop_bytes = state.header_bytes;
    if (active == uip_conn) active = 0;
    uip_abort();
}

void adc_http_init(void)
{
    unsigned char header[5], entry[18], signature[2], i;
    unsigned int table_end, position, address, length;
    index_valid = 0u;
    analog_ready = 0u;
    active = 0;
    memset(&state, 0, sizeof state);
    web_eeprom_init();
    if (!web_eeprom_read(64u, header, 5u) || header[0] != 4u ||
        header[1] != 2u || header[2] != 1u || header[4] || header[3] < 2u) return;
    table_end = 69u + (unsigned int)header[3] * 18u;
    position = 69u;
    for (i = 0u; i < header[3]; ++i) {
        if (!web_eeprom_read(position, entry, 18u) || (entry[0] & 0x80u)) return;
        if (memcmp(entry + 1u, "INDEX.ZHT", 9u) == 0 && entry[10] == 0u) {
            address = entry[13] | ((unsigned int)entry[14] << 8);
            length = entry[16] | ((unsigned int)entry[17] << 8);
            if (entry[15] || address < table_end || length < 2u ||
                length > 65535u - address || length > 65000u) return;
            if (!web_eeprom_read(address, signature, 2u) || signature[0] != 0x1fu || signature[1] != 0x8bu) return;
            index_address = address;
            index_length = length;
            index_valid = 1u;
            return;
        }
        position += 18u;
    }
}
void adc_http_sample(unsigned char channel, unsigned int sample)
{
    if (channel < 12u) {
        analog_values[channel] = sample;
        analog_ready |= 1u << channel;
    }
}
static RAM char *append_number(RAM char *out, unsigned int value)
{
    unsigned int divisor = 10000u;
    unsigned char started = 0u, digit;
    while (divisor) {
        digit = value / divisor;
        value %= divisor;
        if (digit || started || divisor == 1u) {
            *out++ = '0' + digit;
            started = 1u;
        }
        divisor /= 10u;
    }
    *out = 0;
    return out;
}
static RAM char *append_text(RAM char *out, const char *text)
{
    while (*text) *out++ = *text++;
    *out = 0;
    return out;
}
static unsigned int pwm_value(unsigned char high, unsigned char control)
{
    return (control & 0x0cu) == 0x0cu ? ((unsigned int)high << 2) | ((control >> 4) & 3u) : 0u;
}
static void capture_snapshot(state_ptr s)
{
    unsigned char i;
    for (i = 0u; i < 12u; ++i) s->analog[i] = analog_values[i];
    s->ports[0] = PORTA; s->ports[1] = PORTB; s->ports[2] = PORTC;
    s->ports[3] = PORTF; s->ports[4] = PORTG;
    s->pwm[0] = pwm_value(CCPR2L, CCP2CON);
    s->pwm[1] = pwm_value(CCPR1L, CCP1CON);
    s->pwm[2] = pwm_value(CCPR3L, CCP3CON);
    s->pwm[3] = pwm_value(CCPR4L, CCP4CON);
}
static void live_snapshot(state_ptr s)
{
    RAM char *out = (RAM char *)uip_appdata;
    RAM char *start = out;
    unsigned char i, port, bit;
    unsigned int voltage;
#ifdef ADC_FRAM_TEST
    if (s->kind == 5u || s->kind == 6u) {
        out = append_text(out, "{\"spi_ok\":");
        out = append_number(out, s->analog[0]);
        if (s->kind == 5u) {
            out = append_text(out, ",\"status\":");
            out = append_number(out, s->analog[1]);
        } else {
            out = append_text(out, ",\"offset\":");
            out = append_number(out, s->analog[1]);
            out = append_text(out, ",\"hex\":\"");
            for (i = 0u; i < 32u; ++i) {
                static const char hex[] = "0123456789abcdef";
                *out++ = hex[((unsigned char)s->request[i]) >> 4];
                *out++ = hex[((unsigned char)s->request[i]) & 15u];
            }
            *out++ = '"';
        }
        out = append_text(out, "}");
        s->body_length = out - start;
        return;
    }
#endif
    if (s->kind == 4u) {
        out = append_text(out, "[");
        out = append_number(out, s->analog[0]);
        *out++ = ',';
        out = append_number(out, s->analog[1]);
        out = append_text(out, "]");
        s->body_length = out - start;
        return;
    }
    out = append_text(out, "[[");
    for (i = 0u; i < 12u; ++i) {
        /* Existing monitor uses a 0..5 V scale; reference is nominal VDD=5 V. */
        voltage = adc_hundredths(s->analog[i]);
        if (i) *out++ = ',';
        *out++ = '0' + voltage / 100u;
        *out++ = '.';
        *out++ = '0' + (voltage / 10u) % 10u;
        *out++ = '0' + voltage % 10u;
    }
    out = append_text(out, "],[");
    for (i = 0u; i < 30u; ++i) {
        if (i < 6u) { port = s->ports[0]; bit = i; }
        else if (i < 14u) { port = s->ports[1]; bit = i - 6u; }
        else if (i < 17u) { port = s->ports[2]; bit = i - 14u; }
        else if (i == 17u) { port = s->ports[2]; bit = 5u; }
        else if (i < 26u) { port = s->ports[3]; bit = i - 18u; }
        else { port = s->ports[4]; bit = i - 26u; }
        if (i) *out++ = ',';
        *out++ = port & (1u << bit) ? '1' : '0';
    }
    out = append_text(out, "],[");
    out = append_number(out, s->pwm[0]);
    *out++ = ',';
    out = append_number(out, s->pwm[1]);
    *out++ = ',';
    out = append_number(out, s->pwm[2]);
    *out++ = ',';
    out = append_number(out, s->pwm[3]);
    out = append_text(out, "]]");
    s->body_length = out - start;
}
static unsigned char path_is(const char *request, const char *path)
{
    unsigned char length = 0u;
    while (path[length]) ++length;
    return memcmp(request, path, length) == 0 && request[length] == ' ';
}
static unsigned int text_length(const char *text)
{
    unsigned int length = 0u;
    while (text[length]) ++length;
    return length;
}
#ifdef ADC_FRAM_TEST
static unsigned char fram_address(const char *text, unsigned int *address)
{
    unsigned int value = 0u;
    unsigned char digit, count = 0u;
    while (*text >= '0' && *text <= '9') {
        digit = *text++ - '0';
        if (++count > 5u || value > 6550u || (value == 6550u && digit > 4u)) return 0u;
        value = value * 10u + digit;
    }
    if (!count || *text != ' ') return 0u;
    *address = value;
    return 1u;
}
#endif
static void response(state_ptr s)
{
    s->kind = 2u;
    s->body_length = sizeof missing_body - 1u;
    if (memcmp(s->request, "GET ", 4u) == 0) {
#ifdef ADC_FRAM_TEST
        if (path_is(s->request + 4u, "/fram-status.cgi")) {
            s->request[0] = 0;
            s->analog[0] = fram_read_status((unsigned char *)s->request);
            s->analog[1] = (unsigned char)s->request[0];
            s->kind = 5u;
        } else if (memcmp(s->request + 4u, "/fram.cgi?addr=", 15u) == 0) {
            if (fram_address(s->request + 19u, &s->analog[1])) {
                memset(s->request, 0, 32u);
                s->analog[0] = fram_read_block(s->analog[1], (unsigned char *)s->request, 32u);
                s->kind = 6u;
            }
        } else
#endif
        if (path_is(s->request + 4u, "/debug.cgi")) {
            s->kind = 4u;
            s->analog[0] = last_drop;
            s->analog[1] = last_drop_bytes;
        } else if (path_is(s->request + 4u, "/live.cgi")) {
            if (analog_ready == 0x0fffu) {
                s->kind = 1u;
                capture_snapshot(s);
            } else {
                s->kind = 3u;
                s->body_length = sizeof unavailable_body - 1u;
            }
        } else if (path_is(s->request + 4u, "/") || path_is(s->request + 4u, "/index.htm") || path_is(s->request + 4u, "/index.html")) {
            s->kind = index_valid ? 0u : 3u;
            s->body_length = index_valid ? index_length : sizeof unavailable_body - 1u;
        }
    }
    s->state = 1u;
    s->offset = s->sent = 0u;
}
static void read_request(state_ptr s)
{
    const RAM unsigned char *data = (const RAM unsigned char *)uip_appdata;
    unsigned int length = uip_datalen();
    unsigned char byte;
    while (length-- && !s->state) {
        byte = *data++;
        if (++s->header_bytes > 2048u) { drop_request(1u); return; }
        if (!s->line_done) {
            if (byte == '\n') {
                s->request[s->request_length] = 0;
                s->line_done = 1u;
            } else if (byte != '\r') {
                if (s->request_length >= REQUEST_LIMIT - 1u) { drop_request(2u); return; }
                s->request[s->request_length++] = byte;
            }
        }
        if (byte == ((s->tail & 1u) ? '\n' : '\r')) ++s->tail;
        else s->tail = byte == '\r' ? 1u : 0u;
        if (s->tail == 4u) response(s);
    }
}
void http_appcall(void)
{
    state_ptr s;
    const char *header, *body;
    unsigned int header_length, total, position;
    unsigned char count, i, prefix, source;
    RAM unsigned char *tx = (RAM unsigned char *)uip_appdata;
    s = &state;
    if (uip_closed() || uip_aborted() || uip_timedout()) {
        if (active == uip_conn) active = 0;
        return;
    }
    if (uip_connected()) {
        if (active && active != uip_conn) { drop_request(3u); return; }
        active = uip_conn;
        memset(&state, 0, sizeof state);
    }
    if (active != uip_conn) { drop_request(4u); return; }
    if (uip_poll() && ++s->ticks > 24u) { drop_request(5u); return; }
    if (uip_newdata() && !s->state) read_request(s);
    if (!s->state || uip_flags == UIP_ABORT) return;
    if (uip_acked()) { s->offset += s->sent; s->sent = 0u; s->ticks = 0u; }
    if (s->sent && !uip_rexmit()) return;
    if (s->kind == 1u || s->kind >= 4u) live_snapshot(s);
    header = s->kind == 0u ? html_header : (s->kind == 1u || s->kind >= 4u) ? json_header :
             s->kind == 3u ? unavailable_header : missing_header;
    body = s->kind == 3u ? unavailable_body : missing_body;
    header_length = text_length(header);
    total = header_length + s->body_length;
    if (s->offset == total) { active = 0; uip_close(); return; }
    count = total - s->offset > TX_LIMIT ? TX_LIMIT : total - s->offset;
    if (count > uip_mss()) count = uip_mss();
    if (s->kind == 1u || s->kind >= 4u) {
        prefix = s->offset < header_length ? header_length - s->offset : 0u;
        if (prefix > count) prefix = count;
        source = s->offset + prefix - header_length;
        if (count > prefix) {
            if (prefix > source) {
                i = count - prefix;
                while (i) { --i; tx[prefix + i] = tx[source + i]; }
            } else {
                for (i = 0u; i < count - prefix; ++i) tx[prefix + i] = tx[source + i];
            }
        }
        for (i = 0u; i < prefix; ++i) tx[i] = header[s->offset + i];
        s->sent = count;
        uip_send(tx, count);
        return;
    }
    for (i = 0u; i < count; ++i) {
        position = s->offset + i;
        if (position < header_length) tx[i] = header[position];
        else if (s->kind != 0u) tx[i] = body[position - header_length];
        else break;
    }
    if (i < count && !web_eeprom_read(index_address + s->offset + i - header_length, tx + i, count - i)) {
        drop_request(6u); return;
    }
    s->sent = count;
    uip_send(tx, count);
}
