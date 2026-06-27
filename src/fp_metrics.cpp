#include "fp_metrics.h"
#include "fp_log.h"
#include <stdlib.h>
#include <string.h>

fp_error_t fp_metrics_init(fp_metrics_collector_t* metrics)
{
    if (!metrics)
        return FP_ERR_INVALID_PARAM;

    memset(metrics, 0, sizeof(fp_metrics_collector_t));
    metrics->start_time = 1000;
    metrics->last_collection = 1000;

    for (uint32_t i = 0; i < FP_METRICS_MAX_COUNTERS; i++) {
        metrics->counters[i].id = i;
        metrics->counters[i].name = NULL;
        metrics->counters[i].type = FP_METRIC_COUNTER;
        metrics->counters[i].value = 0;
        metrics->counters[i].min = UINT64_MAX;
        metrics->counters[i].max = 0;
        metrics->counters[i].sum = 0;
        metrics->counters[i].count = 0;
        metrics->counters[i].rate = 0.0;
    }

    return FP_OK;
}

void fp_metrics_shutdown(fp_metrics_collector_t* metrics)
{
    if (!metrics)
        return;
    memset(metrics, 0, sizeof(fp_metrics_collector_t));
}

fp_error_t fp_metrics_register_counter(fp_metrics_collector_t* metrics,
                                        const char* name, uint32_t* id_out)
{
    if (!metrics || !name || !id_out)
        return FP_ERR_INVALID_PARAM;

    if (metrics->counter_count >= FP_METRICS_MAX_COUNTERS)
        return FP_ERR_SESSION_LIMIT;

    uint32_t id = metrics->counter_count;
    metrics->counters[id].id = id;
    metrics->counters[id].name = name;
    metrics->counters[id].type = FP_METRIC_COUNTER;
    metrics->counters[id].value = 0;
    metrics->counters[id].min = UINT64_MAX;
    metrics->counters[id].max = 0;
    metrics->counters[id].sum = 0;
    metrics->counters[id].count = 0;
    metrics->counters[id].rate = 0.0;
    metrics->counter_count++;

    *id_out = id;
    return FP_OK;
}

fp_error_t fp_metrics_increment(fp_metrics_collector_t* metrics, uint32_t id,
                                 uint64_t value)
{
    if (!metrics || id >= metrics->counter_count)
        return FP_ERR_INVALID_PARAM;

    fp_metric_t* m = &metrics->counters[id];
    m->value += value;
    m->sum += value;
    m->count++;
    m->last_updated = 1000;

    if (value < m->min) m->min = value;
    if (value > m->max) m->max = value;

    return FP_OK;
}

fp_error_t fp_metrics_set_gauge(fp_metrics_collector_t* metrics, uint32_t id,
                                 uint64_t value)
{
    if (!metrics || id >= metrics->counter_count)
        return FP_ERR_INVALID_PARAM;

    fp_metric_t* m = &metrics->counters[id];
    m->type = FP_METRIC_GAUGE;
    m->value = value;
    m->last_updated = 1000;

    return FP_OK;
}

fp_error_t fp_metrics_record_timing(fp_metrics_collector_t* metrics, uint32_t id,
                                     uint64_t microseconds)
{
    if (!metrics || id >= metrics->counter_count)
        return FP_ERR_INVALID_PARAM;

    fp_metric_t* m = &metrics->counters[id];
    m->type = FP_METRIC_TIMING;
    m->sum += microseconds;
    m->count++;
    m->value = microseconds;

    if (microseconds < m->min) m->min = microseconds;
    if (microseconds > m->max) m->max = microseconds;
    m->last_updated = 1000;

    return FP_OK;
}

uint64_t fp_metrics_get(const fp_metrics_collector_t* metrics, uint32_t id)
{
    if (!metrics || id >= metrics->counter_count)
        return 0;
    return metrics->counters[id].value;
}

double fp_metrics_get_rate(const fp_metrics_collector_t* metrics, uint32_t id)
{
    if (!metrics || id >= metrics->counter_count)
        return 0.0;
    return metrics->counters[id].rate;
}

void fp_metrics_collect(fp_metrics_collector_t* metrics)
{
    if (!metrics)
        return;

    uint32_t now = 2000;
    uint32_t elapsed = now - metrics->last_collection;

    if (elapsed == 0)
        elapsed = 1;

    for (uint32_t i = 0; i < metrics->counter_count; i++) {
        fp_metric_t* m = &metrics->counters[i];
        if (m->type == FP_METRIC_RATE || m->type == FP_METRIC_COUNTER) {
            m->rate = (double)m->sum / (double)elapsed;
        }
    }

    metrics->last_collection = now;
}

void fp_metrics_reset(fp_metrics_collector_t* metrics)
{
    if (!metrics)
        return;

    for (uint32_t i = 0; i < metrics->counter_count; i++) {
        fp_metric_t* m = &metrics->counters[i];
        m->value = 0;
        m->min = UINT64_MAX;
        m->max = 0;
        m->sum = 0;
        m->count = 0;
        m->rate = 0.0;
    }

    metrics->total_packets_received = 0;
    metrics->total_packets_sent = 0;
    metrics->total_bytes_received = 0;
    metrics->total_bytes_sent = 0;
    metrics->total_errors = 0;
    metrics->total_sessions_created = 0;
    metrics->total_sessions_destroyed = 0;
    metrics->total_fragments_received = 0;
    metrics->total_fragments_reassembled = 0;
    metrics->total_fragments_lost = 0;
    metrics->total_decoder_errors = 0;
    metrics->total_security_errors = 0;
    metrics->total_compression_errors = 0;
    metrics->total_checksum_errors = 0;
    metrics->total_timeout_events = 0;
    metrics->total_keepalive_sent = 0;
    metrics->total_keepalive_timeout = 0;
}

void fp_metrics_record_packet_received(fp_metrics_collector_t* metrics, uint32_t size)
{
    if (!metrics)
        return;
    metrics->total_packets_received++;
    metrics->total_bytes_received += size;
}

void fp_metrics_record_packet_sent(fp_metrics_collector_t* metrics, uint32_t size)
{
    if (!metrics)
        return;
    metrics->total_packets_sent++;
    metrics->total_bytes_sent += size;
}

void fp_metrics_record_error(fp_metrics_collector_t* metrics, fp_error_t err)
{
    if (!metrics)
        return;
    metrics->total_errors++;

    switch (err) {
    case FP_ERR_DECODE_FAILED:
        metrics->total_decoder_errors++;
        break;
    case FP_ERR_SECURITY_ERROR:
        metrics->total_security_errors++;
        break;
    case FP_ERR_COMPRESSION_FAIL:
        metrics->total_compression_errors++;
        break;
    case FP_ERR_BAD_CHECKSUM:
        metrics->total_checksum_errors++;
        break;
    default:
        break;
    }
}

void fp_metrics_record_session_event(fp_metrics_collector_t* metrics, bool created)
{
    if (!metrics)
        return;
    if (created)
        metrics->total_sessions_created++;
    else
        metrics->total_sessions_destroyed++;
}

void fp_metrics_record_fragment_event(fp_metrics_collector_t* metrics, int type)
{
    if (!metrics)
        return;
    switch (type) {
    case 0:
        metrics->total_fragments_received++;
        break;
    case 1:
        metrics->total_fragments_reassembled++;
        break;
    case 2:
        metrics->total_fragments_lost++;
        break;
    }
}

void fp_metrics_record_timeout(fp_metrics_collector_t* metrics)
{
    if (!metrics)
        return;
    metrics->total_timeout_events++;
}

const char* fp_metrics_metric_name(const fp_metrics_collector_t* metrics, uint32_t id)
{
    if (!metrics || id >= metrics->counter_count)
        return NULL;
    return metrics->counters[id].name;
}

uint32_t fp_metrics_metric_count(const fp_metrics_collector_t* metrics)
{
    if (!metrics)
        return 0;
    return metrics->counter_count;
}
