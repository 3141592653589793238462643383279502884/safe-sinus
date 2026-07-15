#ifndef CAMPAIGN_COMMON_H
#define CAMPAIGN_COMMON_H

#include "fault_injection.h"
#include "safe_sin.h"

#include <stdbool.h>
#include <stdint.h>

/*
 * Gemeinsame Datentypen und Funktionsdeklarationen für die
 * Fault-Injection-Kampagnen.
 *
 * Definiert insbesondere Kampagnenfälle, Einzelfehler,
 * Klassifikationen und Ergebnisstrukturen.
 */

typedef enum {
    CLASS_DETECTED_INTERNAL = 0,
    CLASS_DETECTED_OUTPUT,
    CLASS_MASKED,
    CLASS_BENIGN,
    CLASS_SDC,
    CLASS_NOT_TRIGGERED,
    CLASS_PARTIALLY_TRIGGERED
} classification_t;

typedef struct {
    fault_point_t point;
    unsigned int occurrence;
    unsigned int bit_index;
} campaign_fault_t;

typedef struct {
    campaign_fault_t faults[
        FAULT_INJECTION_MAX_PLANS
    ];

    unsigned int fault_count;
} campaign_case_t;

typedef struct {
    classification_t classification;
    safe_sin_status_t internal_status;
    safe_sin_output_status_t output_status;
    unsigned int configured_faults;
    unsigned int triggered_faults;
    bool output_accepted;
    double output;
    double absolute_error;
    double relative_error;
    uint32_t syndrome;
} campaign_result_t;

const char *classification_name(
    classification_t classification
);

const char *status_name(
    safe_sin_status_t status
);

bool same_double_bits(
    double first,
    double second
);

bool error_is_acceptable(
    double absolute_error,
    double reference
);

int compute_baseline(
    double x,
    double *baseline_output
);

classification_t classify_result(
    bool triggered,
    safe_sin_result_t result,
    double baseline_output,
    double reference,
    bool *output_decodable,
    double *output,
    double *absolute_error,
    double *relative_error
);
bool campaign_compute_baseline(
    double x,
    double *baseline_output
);

bool campaign_run_case(
    double x,
    double baseline_output,
    double reference,
    const campaign_case_t *campaign_case,
    campaign_result_t *campaign_result
);

#endif