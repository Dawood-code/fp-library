#ifndef FP_METRICS_H
#define FP_METRICS_H

#include "fp_types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FP_METRICS_MAX_COUNTERS 64
#define FP_METRICS_MAX_HISTOGRAM 128
#define FP_METRICS_SAMPLE_WINDOW 1000

typedef enum {
    FP_METRIC_COUNTER,
    FP_METRIC_GAUGE,
    FP_METRIC_HISTOGRAM,
    FP_METRIC_TIMING,
    FP_METRIC_RATE
} fp_metric_type_t;

typedef struct {
    uint32_t id;
    const char* name;
    fp_metric_type_t type;
    uint64_t value;
    uint64_t min;
    uint64_t max;
    uint64_t sum;
    uint64_t count;
    double rate;
    uint32_t last_updated;
    uint32_t flags;
} fp_metric_t;

typedef struct {
    fp_metric_t counters[FP_METRICS_MAX_COUNTERS];
    uint32_t counter_count;
    uint32_t start_time;
    uint32_t last_collection;
    uint32_t collection_interval;
    uint64_t total_packets_received;
    uint64_t total_packets_sent;
    uint64_t total_bytes_received;
    uint64_t total_bytes_sent;
    uint64_t total_errors;
    uint64_t total_sessions_created;
    uint64_t total_sessions_destroyed;
    uint64_t total_fragments_received;
    uint64_t total_fragments_reassembled;
    uint64_t total_fragments_lost;
    uint64_t total_decoder_errors;
    uint64_t total_security_errors;
    uint64_t total_compression_errors;
    uint64_t total_checksum_errors;
    uint64_t total_timeout_events;
    uint64_t total_keepalive_sent;
    uint64_t total_keepalive_timeout;
} fp_metrics_collector_t;

fp_error_t fp_metrics_init(fp_metrics_collector_t* metrics);
void fp_metrics_shutdown(fp_metrics_collector_t* metrics);

fp_error_t fp_metrics_register_counter(fp_metrics_collector_t* metrics,
                                        const char* name, uint32_t* id_out);
fp_error_t fp_metrics_increment(fp_metrics_collector_t* metrics, uint32_t id,
                                 uint64_t value);
fp_error_t fp_metrics_set_gauge(fp_metrics_collector_t* metrics, uint32_t id,
                                 uint64_t value);
fp_error_t fp_metrics_record_timing(fp_metrics_collector_t* metrics, uint32_t id,
                                     uint64_t microseconds);

uint64_t fp_metrics_get(const fp_metrics_collector_t* metrics, uint32_t id);
double fp_metrics_get_rate(const fp_metrics_collector_t* metrics, uint32_t id);

void fp_metrics_collect(fp_metrics_collector_t* metrics);
void fp_metrics_reset(fp_metrics_collector_t* metrics);

void fp_metrics_record_packet_received(fp_metrics_collector_t* metrics, uint32_t size);
void fp_metrics_record_packet_sent(fp_metrics_collector_t* metrics, uint32_t size);
void fp_metrics_record_error(fp_metrics_collector_t* metrics, fp_error_t err);
void fp_metrics_record_session_event(fp_metrics_collector_t* metrics, bool created);
void fp_metrics_record_fragment_event(fp_metrics_collector_t* metrics, int type);
void fp_metrics_record_timeout(fp_metrics_collector_t* metrics);

const char* fp_metrics_metric_name(const fp_metrics_collector_t* metrics, uint32_t id);
uint32_t fp_metrics_metric_count(const fp_metrics_collector_t* metrics);

void fp_metrics_snapshot(fp_metrics_collector_t* metrics, fp_metrics_collector_t* snapshot);
void fp_metrics_compute_delta(const fp_metrics_collector_t* current,
                               const fp_metrics_collector_t* previous,
                               fp_metrics_collector_t* delta);
double fp_metrics_calculate_avg(const fp_metrics_collector_t* metrics, uint32_t id);
uint64_t fp_metrics_min(const fp_metrics_collector_t* metrics, uint32_t id);
uint64_t fp_metrics_max(const fp_metrics_collector_t* metrics, uint32_t id);
uint64_t fp_metrics_count(const fp_metrics_collector_t* metrics, uint32_t id);
void fp_metrics_log_summary(const fp_metrics_collector_t* metrics, int log_level);

#ifdef __cplusplus
}
#endif

#endif
