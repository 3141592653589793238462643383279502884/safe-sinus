#ifndef FAULT_INJECTION_H
#define FAULT_INJECTION_H
#define FAULT_INJECTION_MAX_PLANS 4u
#include <stdbool.h>
#include <stdint.h>

/*
 * Öffentliche Schnittstelle des Fault-Injection-Systems.
 *
 * Definiert die instrumentierten Fehlerpunkte sowie Funktionen
 * zur Konfiguration einzelner und mehrerer Fehlerpläne.
 */

typedef enum {
    FI_NONE = 0,

    FI_AFTER_INPUT_DECODE_LIBRARY,
    FI_AFTER_INPUT_DECODE_CHECKER,

    FI_AFTER_LIBRARY_SIN,
    FI_AFTER_LIBRARY_COS,

    FI_AFTER_POLYNOMIAL_SIN,
    FI_AFTER_POLYNOMIAL_COS,

    FI_AFTER_DOUBLING,
    FI_AFTER_DOUBLE_ANGLE_POLYNOMIAL,

    FI_BEFORE_PRIMARY_OUTPUT_PROTECT,
    FI_BEFORE_CHECKER_OUTPUT_PROTECT,

    FI_PRIMARY_OUTPUT_BITS,
    FI_PRIMARY_OUTPUT_INVERSE_BITS,

    FI_CHECKER_OUTPUT_BITS,
    FI_CHECKER_OUTPUT_INVERSE_BITS
} fault_point_t;

/*
 * Konfiguriert genau eine Fehlerinjektion.
 *
 * occurrence:
 *   1 = erstes Auftreten des Fehlerpunkts
 *   2 = zweites Auftreten usw.
 *
 * bit_index:
 *   0 bis 63
 */
bool fault_injection_configure_plan(
    unsigned int plan_index,
    fault_point_t point,
    unsigned int occurrence,
    unsigned int bit_index
);
void fault_injection_disable(void);
void fault_injection_disable_all(void);

bool fault_injection_plan_was_triggered(
    unsigned int plan_index
);

bool fault_injection_all_plans_triggered(void);

bool fault_injection_configure(
    fault_point_t point,
    unsigned int occurrence,
    unsigned int bit_index
);

void fault_injection_disable(void);

bool fault_injection_was_triggered(void);

double fault_inject_double(
    fault_point_t point,
    double value
);

uint64_t fault_inject_u64(
    fault_point_t point,
    uint64_t value
);
const char *fault_point_name(fault_point_t point);
#endif