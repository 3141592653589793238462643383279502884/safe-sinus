#include "protected_double.h"

#include <stddef.h>
#include <string.h>

/*
 * Implementiert eine geschützte Darstellung von double-Werten.
 *
 * Ein Wert wird als ursprüngliches 64-Bit-Muster und als bitweise
 * invertiertes Muster gespeichert. Beim Decodieren wird geprüft,
 * ob beide Teile weiterhin konsistent sind.
 */

protected_double_t protected_double_create(double value)
{
    protected_double_t result;

    memcpy(&result.bits, &value, sizeof(value));
    result.inverse_bits = ~result.bits;

    return result;
}

int protected_double_decode(
    protected_double_t protected_value,
    double *decoded_value)
{
    if (decoded_value == NULL) {
        return 0;
    }

    if (protected_value.bits != ~protected_value.inverse_bits) {
        return 0;
    }

    memcpy(
        decoded_value,
        &protected_value.bits,
        sizeof(*decoded_value)
    );

    return 1;
}
bool protected_double_matches(
    protected_double_t protected_value,
    double decoded_value)
{
    const protected_double_t reconstructed =
        protected_double_create(decoded_value);

    return reconstructed.bits ==
               protected_value.bits
        && reconstructed.inverse_bits ==
               protected_value.inverse_bits;
}