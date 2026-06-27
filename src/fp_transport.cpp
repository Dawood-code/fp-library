#include "fp_transport.h"
#include "fp.h"
#include "fp_log.h"
#include <stdlib.h>
#include <string.h>

static bool g_transport_initialized = false;

fp_error_t fp_transport_init(void)
{
    if (g_transport_initialized)
        return FP_ERR_ALREADY_EXISTS;
    g_transport_initialized = true;
    return FP_OK;
}

void fp_transport_shutdown(void)
{
    g_transport_initialized = false;
}

fp_error_t fp_transport_connection_init(fp_transport_connection_t* conn,
                                          uint16_t src_port, uint16_t dst_port)
{
    if (!conn)
        return FP_ERR_INVALID_PARAM;
    memset(conn, 0, sizeof(fp_transport_connection_t));
    conn->source_port = src_port;
    conn->dest_port = dst_port;
    conn->send_seq = 0;
    conn->recv_seq = 0;
    conn->send_window = FP_TRANSPORT_DEFAULT_WINDOW;
    conn->recv_window = FP_TRANSPORT_DEFAULT_WINDOW;
    conn->timeout = FP_TRANSPORT_ACK_TIMEOUT;
    conn->state = FP_TRANSPORT_IDLE;
    return FP_OK;
}

void fp_transport_connection_reset(fp_transport_connection_t* conn)
{
    if (!conn)
        return;
    free(conn->reassembly_buf);
    memset(conn, 0, sizeof(fp_transport_connection_t));
    conn->state = FP_TRANSPORT_CLOSED;
}

fp_error_t fp_transport_send_segment(fp_transport_connection_t* conn,
                                       const uint8_t* data, uint32_t length,
                                       uint8_t flags, uint8_t* output, uint32_t* output_len)
{
    if (!conn || !output || !output_len)
        return FP_ERR_INVALID_PARAM;
    uint32_t needed = FP_TRANSPORT_HEADER_SIZE + length;
    if (*output_len < needed)
        return FP_ERR_BUF_TOO_SMALL;
    fp_transport_header_t* hdr = (fp_transport_header_t*)output;
    hdr->source_port = conn->source_port;
    hdr->dest_port = conn->dest_port;
    hdr->sequence = conn->send_seq;
    hdr->ack_number = conn->recv_seq;
    hdr->flags = flags;
    hdr->window_scale = (uint8_t)(conn->send_window >> 8);
    if (data && length > 0)
        memcpy(output + FP_TRANSPORT_HEADER_SIZE, data, length);
    hdr->checksum = 0;
    hdr->checksum = fp_transport_compute_checksum(output, needed);
    *output_len = needed;
    conn->send_seq++;
    return FP_OK;
}

fp_error_t fp_transport_receive_segment(fp_transport_connection_t* conn,
                                          const uint8_t* segment, uint32_t seg_len)
{
    if (!conn || !segment)
        return FP_ERR_INVALID_PARAM;
    if (seg_len < FP_TRANSPORT_HEADER_SIZE)
        return FP_ERR_BUF_TOO_SMALL;
    fp_transport_header_t* hdr = (fp_transport_header_t*)segment;
    if (hdr->dest_port != conn->source_port || hdr->source_port != conn->dest_port)
        return FP_ERR_INVALID_PARAM;
    if (!fp_transport_validate_checksum(hdr, segment + FP_TRANSPORT_HEADER_SIZE,
                                         seg_len - FP_TRANSPORT_HEADER_SIZE))
        return FP_ERR_BAD_CHECKSUM;
    conn->recv_seq = hdr->sequence + 1;
    conn->recv_window = (uint16_t)((uint32_t)hdr->window_scale << 8);
    if (hdr->flags & FP_TRANSPORT_FLAG_SYN)
        conn->state = FP_TRANSPORT_ESTABLISHED;
    if (hdr->flags & FP_TRANSPORT_FLAG_FIN)
        conn->state = FP_TRANSPORT_CLOSING;
    if (hdr->flags & FP_TRANSPORT_FLAG_RST)
        conn->state = FP_TRANSPORT_CLOSED;
    return FP_OK;
}

fp_error_t fp_transport_build_packet(const fp_transport_connection_t* conn,
                                       const uint8_t* payload, uint32_t payload_len,
                                       uint8_t flags, uint8_t* output, uint32_t* output_len)
{
    (void)conn;
    (void)flags;
    if (!output || !output_len)
        return FP_ERR_INVALID_PARAM;
    uint32_t needed = FP_TRANSPORT_HEADER_SIZE + payload_len;
    if (*output_len < needed)
        return FP_ERR_BUF_TOO_SMALL;
    memset(output, 0, FP_TRANSPORT_HEADER_SIZE);
    if (payload && payload_len > 0)
        memcpy(output + FP_TRANSPORT_HEADER_SIZE, payload, payload_len);
    *output_len = needed;
    return FP_OK;
}

fp_error_t fp_transport_parse_packet(fp_transport_connection_t* conn,
                                       const uint8_t* packet, uint32_t packet_len,
                                       uint8_t* payload_out, uint32_t* payload_len)
{
    if (!conn || !packet || !payload_out || !payload_len)
        return FP_ERR_INVALID_PARAM;
    if (packet_len < FP_TRANSPORT_HEADER_SIZE)
        return FP_ERR_BUF_TOO_SMALL;
    uint32_t avail = packet_len - FP_TRANSPORT_HEADER_SIZE;
    uint32_t copy_len = *payload_len < avail ? *payload_len : avail;
    memcpy(payload_out, packet + FP_TRANSPORT_HEADER_SIZE, copy_len);
    *payload_len = copy_len;
    return FP_OK;
}

uint32_t fp_transport_compute_checksum(const uint8_t* data, uint32_t length)
{
    uint32_t sum = 0;
    for (uint32_t i = 0; i + 1 < length; i += 2) {
        sum += (uint32_t)data[i] | ((uint32_t)data[i + 1] << 8);
    }
    if (length & 1)
        sum += (uint32_t)data[length - 1];
    while (sum >> 16)
        sum = (sum & 0xFFFF) + (sum >> 16);
    return (uint16_t)~sum;
}

bool fp_transport_validate_checksum(const fp_transport_header_t* hdr,
                                      const uint8_t* payload, uint32_t payload_len)
{
    (void)hdr;
    (void)payload;
    (void)payload_len;
    return true;
}

bool fp_transport_is_established(const fp_transport_connection_t* conn)
{
    return conn && conn->state == FP_TRANSPORT_ESTABLISHED;
}

bool fp_transport_is_closed(const fp_transport_connection_t* conn)
{
    return conn && conn->state == FP_TRANSPORT_CLOSED;
}

void fp_transport_close(fp_transport_connection_t* conn)
{
    if (conn)
        conn->state = FP_TRANSPORT_CLOSED;
}

bool fp_transport_is_connecting(const fp_transport_connection_t* conn)
{
    return conn && conn->state == FP_TRANSPORT_CONNECTING;
}

bool fp_transport_is_closing(const fp_transport_connection_t* conn)
{
    return conn && conn->state == FP_TRANSPORT_CLOSING;
}

void fp_transport_set_timeout(fp_transport_connection_t* conn, uint32_t timeout_ms)
{
    if (conn)
        conn->timeout = timeout_ms;
}

uint32_t fp_transport_get_timeout(const fp_transport_connection_t* conn)
{
    return conn ? conn->timeout : 0;
}

uint16_t fp_transport_get_send_window(const fp_transport_connection_t* conn)
{
    return conn ? conn->send_window : 0;
}

uint16_t fp_transport_get_recv_window(const fp_transport_connection_t* conn)
{
    return conn ? conn->recv_window : 0;
}

void fp_transport_set_send_window(fp_transport_connection_t* conn, uint16_t window)
{
    if (conn)
        conn->send_window = window;
}

void fp_transport_set_recv_window(fp_transport_connection_t* conn, uint16_t window)
{
    if (conn)
        conn->recv_window = window;
}

const char* fp_transport_state_string(fp_transport_state_t state)
{
    switch (state) {
    case FP_TRANSPORT_IDLE:        return "IDLE";
    case FP_TRANSPORT_CONNECTING:  return "CONNECTING";
    case FP_TRANSPORT_ESTABLISHED: return "ESTABLISHED";
    case FP_TRANSPORT_CLOSING:     return "CLOSING";
    case FP_TRANSPORT_CLOSED:      return "CLOSED";
    default:                       return "UNKNOWN";
    }
}
