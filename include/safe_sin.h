#ifndef SAFE_SIN_H
#define SAFE_SIN_H

#include <stdint.h>

#include "protected_double.h"

/*
 * Öffentliche Schnittstelle der fehlertoleranten Sinusberechnung.
 *
 * Definiert:
 *   - interne Fehlerstatus,
 *   - Syndrombits,
 *   - geschützte Ergebnisstruktur,
 *   - Status der abschließenden Verbraucherprüfung,
 *   - safe_sin() und safe_sin_result_decode().
 */

typedef enum {
    SAFE_SIN_OK = 0,
    SAFE_SIN_DOMAIN_ERROR,
    SAFE_SIN_INPUT_CORRUPTED,
    SAFE_SIN_NONFINITE_VALUE,
    SAFE_SIN_POLYNOMIAL_MISMATCH,
    SAFE_SIN_DOUBLE_ANGLE_MISMATCH,
    SAFE_SIN_IDENTITY_MISMATCH,
    SAFE_SIN_CONTROL_FLOW_ERROR,
    SAFE_SIN_OUTPUT_ENCODING_MISMATCH
} safe_sin_status_t;

enum {
    SYNDROME_INPUT           = 1u << 0,
    SYNDROME_NONFINITE       = 1u << 1,
    SYNDROME_POLYNOMIAL      = 1u << 2,
    SYNDROME_DOUBLE_ANGLE    = 1u << 3,
    SYNDROME_IDENTITY        = 1u << 4,
    SYNDROME_CONTROL_FLOW    = 1u << 5,
    SYNDROME_OUTPUT_ENCODING = 1u << 6
};

typedef struct {
    safe_sin_status_t status;

    protected_double_t primary_value;
    protected_double_t checker_value;

    uint32_t syndrome;
} safe_sin_result_t;

typedef enum {
    SAFE_SIN_OUTPUT_OK = 0,
    SAFE_SIN_OUTPUT_INTERNAL_ERROR,
    SAFE_SIN_OUTPUT_PRIMARY_CORRUPTED,
    SAFE_SIN_OUTPUT_CHECKER_CORRUPTED,
    SAFE_SIN_OUTPUT_MISMATCH,
    SAFE_SIN_OUTPUT_RANGE_ERROR
} safe_sin_output_status_t;

safe_sin_result_t safe_sin(protected_double_t input);

safe_sin_output_status_t safe_sin_result_decode(
    const safe_sin_result_t *result,
    double *decoded_value
);

#endif