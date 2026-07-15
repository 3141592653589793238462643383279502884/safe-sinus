#ifndef PROTECTED_DOUBLE_H
#define PROTECTED_DOUBLE_H

/*
 * Öffentliche Schnittstelle für geschützte double-Werte.
 *
 * Ein protected_double_t enthält das IEEE-754-Bitmuster eines
 * double-Wertes sowie dessen bitweise Invertierung.
 */

#include <stdint.h>
#include <stdbool.h>
typedef struct {
    uint64_t bits;
    uint64_t inverse_bits;
} protected_double_t;

protected_double_t protected_double_create(double value);

int protected_double_decode(
    protected_double_t protected_value,
    double *decoded_value
);
bool protected_double_matches(
    protected_double_t protected_value,
    double decoded_value
);

#endif