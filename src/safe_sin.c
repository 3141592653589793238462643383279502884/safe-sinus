#include "safe_sin.h"
#include "fault_injection.h"
#include "polynomial.h"

#include <math.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/*
 *   Implementiert die fehlertolerante Sinusberechnung.
 *
 * Sicherheitsmechanismen:
 *   - getrennte Bibliotheks- und Polynompfade,
 *   - Vergleich der Sinus- und Kosinuswerte,
 *   - Prüfung des Doppelwinkeltheorems,
 *   - Prüfung von sin(x)^2 + cos(x)^2 = 1,
 *   - Endlichkeits- und Wertebereichsprüfungen,
 *   - Rückprüfung geschützter Ein- und Ausgabewerte.
 *
 * Die Funktion liefert keinen ungeschützten double, sondern eine
 * Ergebnisstruktur, die anschließend mit safe_sin_result_decode()
 * geprüft und decodiert werden muss.
 */

#define SAFE_SIN_MAX_ABS_INPUT \
    0.39269908169872415481

#define POLYNOMIAL_ABS_TOLERANCE 5e-15
#define POLYNOMIAL_REL_TOLERANCE 5e-15

#define DOUBLE_ANGLE_ABS_TOLERANCE 5e-14
#define DOUBLE_ANGLE_REL_TOLERANCE 5e-14

#define IDENTITY_ABS_TOLERANCE 1e-14
#define IDENTITY_REL_TOLERANCE 1e-14

#define OUTPUT_ABS_TOLERANCE 5e-15
#define OUTPUT_REL_TOLERANCE 5e-15
#define SAFE_SIN_MAX_ABS_OUTPUT \
0.38268343236508977173

static bool approximately_equal(
    double first,
    double second,
    double absolute_tolerance,
    double relative_tolerance)
{
    if (!isfinite(first) || !isfinite(second)) {
        return false;
    }

    const double difference = fabs(first - second);
    const double scale = fmax(fabs(first), fabs(second));

    return difference <=
        absolute_tolerance +
        relative_tolerance * scale;
}

safe_sin_output_status_t safe_sin_result_decode(
    const safe_sin_result_t *result,
    double *decoded_value)
{
    if (result == NULL ||
        decoded_value == NULL) {

        return SAFE_SIN_OUTPUT_INTERNAL_ERROR;
        }

    if (result->status != SAFE_SIN_OK) {
        return SAFE_SIN_OUTPUT_INTERNAL_ERROR;
    }

    double primary = 0.0;
    double checker = 0.0;

    if (!protected_double_decode(
            result->primary_value,
            &primary)) {

        return SAFE_SIN_OUTPUT_PRIMARY_CORRUPTED;
            }

    if (!protected_double_decode(
            result->checker_value,
            &checker)) {

        return SAFE_SIN_OUTPUT_CHECKER_CORRUPTED;
            }

    if (!isfinite(primary) ||
        !isfinite(checker)) {

        return SAFE_SIN_OUTPUT_MISMATCH;
        }

    if (fabs(primary) >
        SAFE_SIN_MAX_ABS_OUTPUT +
        OUTPUT_ABS_TOLERANCE ||
    fabs(checker) >
        SAFE_SIN_MAX_ABS_OUTPUT +
        OUTPUT_ABS_TOLERANCE) {

        return SAFE_SIN_OUTPUT_RANGE_ERROR;
        }
    if (!approximately_equal(
            primary,
            checker,
            OUTPUT_ABS_TOLERANCE,
            OUTPUT_REL_TOLERANCE)) {

        return SAFE_SIN_OUTPUT_MISMATCH;
            }

    /*
     * Der primäre Bibliothekswert wird als Nutzwert
     * ausgegeben. Der Checkerwert dient zur Überwachung.
     */
    *decoded_value = primary;

    return SAFE_SIN_OUTPUT_OK;
}

static safe_sin_status_t status_from_syndrome(
    uint32_t syndrome)
{
    if ((syndrome & SYNDROME_POLYNOMIAL) != 0u) {
        return SAFE_SIN_POLYNOMIAL_MISMATCH;
    }

    if ((syndrome & SYNDROME_DOUBLE_ANGLE) != 0u) {
        return SAFE_SIN_DOUBLE_ANGLE_MISMATCH;
    }

    if ((syndrome & SYNDROME_IDENTITY) != 0u) {
        return SAFE_SIN_IDENTITY_MISMATCH;
    }

    return SAFE_SIN_OK;
}

safe_sin_result_t safe_sin(protected_double_t input)
{
    safe_sin_result_t result = {
        .status = SAFE_SIN_OK,

        .primary_value = {
            .bits = 0u,
            .inverse_bits = 0u
        },

        .checker_value = {
            .bits = 0u,
            .inverse_bits = 0u
        },

        .syndrome = 0u
    };

    double x_library = 0.0;
    double x_checker = 0.0;

    /*
     * 1. Inverted-Bits-Prüfung
     */
    if (!protected_double_decode(
        input,
        &x_library)) {

        result.status = SAFE_SIN_INPUT_CORRUPTED;
        result.syndrome |= SYNDROME_INPUT;
        return result;
        }

    x_library = fault_inject_double(
        FI_AFTER_INPUT_DECODE_LIBRARY,
        x_library
    );

    if (!protected_double_decode(
            input,
            &x_checker)) {

        result.status = SAFE_SIN_INPUT_CORRUPTED;
        result.syndrome |= SYNDROME_INPUT;
        return result;
            }

    x_checker = fault_inject_double(
        FI_AFTER_INPUT_DECODE_CHECKER,
        x_checker
    );

    if (!isfinite(x_library) ||
    !isfinite(x_checker)) {

        result.status = SAFE_SIN_NONFINITE_VALUE;
        result.syndrome |= SYNDROME_NONFINITE;
        return result;
    }

    if (fabs(x_library) > SAFE_SIN_MAX_ABS_INPUT ||
        fabs(x_checker) > SAFE_SIN_MAX_ABS_INPUT) {

        result.status = SAFE_SIN_DOMAIN_ERROR;
        return result;
        }

    /*
     * Pfad A: mathematische Standardbibliothek
     */
    const double sin_library =
    fault_inject_double(
        FI_AFTER_LIBRARY_SIN,
        sin(x_library)
    );

    const double cos_library =
        fault_inject_double(
            FI_AFTER_LIBRARY_COS,
            cos(x_library)
        );

    /*
     * Pfad B: feste Polynomapproximation
     */
    const double sin_polynomial =
    fault_inject_double(
        FI_AFTER_POLYNOMIAL_SIN,
        polynomial_sin_fixed(x_checker)
    );

    const double cos_polynomial =
        fault_inject_double(
            FI_AFTER_POLYNOMIAL_COS,
            polynomial_cos_fixed(x_checker)
        );

    const double doubled_x =
        fault_inject_double(
            FI_AFTER_DOUBLING,
            2.0 * x_checker
        );

    const double sin_double_polynomial =
        fault_inject_double(
            FI_AFTER_DOUBLE_ANGLE_POLYNOMIAL,
            polynomial_sin_fixed(doubled_x)
        );
    const bool library_input_valid =
    protected_double_matches(
        input,
        x_library
    );

    const bool checker_input_valid =
        protected_double_matches(
            input,
            x_checker
        );

    if (!library_input_valid ||
        !checker_input_valid) {

        result.status = SAFE_SIN_INPUT_CORRUPTED;
        result.syndrome |= SYNDROME_INPUT;
        return result;
        }

    if (!isfinite(sin_library) ||
        !isfinite(cos_library) ||
        !isfinite(sin_polynomial) ||
        !isfinite(cos_polynomial) ||
        !isfinite(sin_double_polynomial)) {

        result.status = SAFE_SIN_NONFINITE_VALUE;
        result.syndrome |= SYNDROME_NONFINITE;
        return result;
    }

    /*
     * 2. Reihen-/Polynomprüfung
     *
     * Wir vergleichen sowohl Sinus als auch Kosinus.
     */
    const bool polynomial_valid =
        approximately_equal(
            sin_library,
            sin_polynomial,
            POLYNOMIAL_ABS_TOLERANCE,
            POLYNOMIAL_REL_TOLERANCE
        )
        &&
        approximately_equal(
            cos_library,
            cos_polynomial,
            POLYNOMIAL_ABS_TOLERANCE,
            POLYNOMIAL_REL_TOLERANCE
        );

    if (!polynomial_valid) {
        result.syndrome |= SYNDROME_POLYNOMIAL;
    }

    /*
     * 3. Doppelwinkelprüfung
     *
     * sin(2x) = 2 sin(x) cos(x)
     */
    const double double_angle_reference =
        2.0 * sin_library * cos_library;

    const bool double_angle_valid =
        approximately_equal(
            double_angle_reference,
            sin_double_polynomial,
            DOUBLE_ANGLE_ABS_TOLERANCE,
            DOUBLE_ANGLE_REL_TOLERANCE
        );

    if (!double_angle_valid) {
        result.syndrome |= SYNDROME_DOUBLE_ANGLE;
    }

    /*
     * 4. Identitätsprüfung
     *
     * sin²(x) + cos²(x) = 1
     */
    const double identity =
        sin_library * sin_library +
        cos_library * cos_library;

    const bool identity_valid =
        approximately_equal(
            identity,
            1.0,
            IDENTITY_ABS_TOLERANCE,
            IDENTITY_REL_TOLERANCE
        );

    if (!identity_valid) {
        result.syndrome |= SYNDROME_IDENTITY;
    }

    if (result.syndrome != 0u) {
        result.status =
            status_from_syndrome(result.syndrome);

        return result;
    }

    /*
     * Geschützte Ausgabe.
     */
    const double primary_output =
    fault_inject_double(
        FI_BEFORE_PRIMARY_OUTPUT_PROTECT,
        sin_library
    );

    const double checker_output =
        fault_inject_double(
            FI_BEFORE_CHECKER_OUTPUT_PROTECT,
            sin_polynomial
        );

    result.primary_value =
        protected_double_create(primary_output);

    result.checker_value =
        protected_double_create(checker_output);



    const bool primary_encoding_valid =
    protected_double_matches(
        result.primary_value,
        sin_library
    );

    const bool checker_encoding_valid =
        protected_double_matches(
            result.checker_value,
            sin_polynomial
        );

    if (!primary_encoding_valid ||
        !checker_encoding_valid) {

        result.status =
            SAFE_SIN_OUTPUT_ENCODING_MISMATCH;

        result.syndrome |=
            SYNDROME_OUTPUT_ENCODING;

        return result;
        }


    result.primary_value.bits =
    fault_inject_u64(
        FI_PRIMARY_OUTPUT_BITS,
        result.primary_value.bits
    );

    result.primary_value.inverse_bits =
        fault_inject_u64(
            FI_PRIMARY_OUTPUT_INVERSE_BITS,
            result.primary_value.inverse_bits
        );

    result.checker_value.bits =
        fault_inject_u64(
            FI_CHECKER_OUTPUT_BITS,
            result.checker_value.bits
        );

    result.checker_value.inverse_bits =
        fault_inject_u64(
            FI_CHECKER_OUTPUT_INVERSE_BITS,
            result.checker_value.inverse_bits
        );

    return result;
}