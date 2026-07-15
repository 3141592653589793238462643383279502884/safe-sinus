#include "safe_sin.h"
#include <math.h>
#include <stdio.h>

/*
 *   Prüft das reguläre Verhalten der abgesicherten Sinusfunktion
 *   ohne gezielt injizierte Fehler.
 *
 * Getestet werden unter anderem:
 *   - korrekte Ergebnisse für gültige Eingaben,
 *   - Randwerte des erlaubten Eingabebereichs,
 *   - ungültige Eingaben,
 *   - interne Status- und Syndromwerte,
 *   - abschließende Decodierung der geschützten Ausgabe.
 */

#define PI_OVER_8 \
    0.39269908169872415481

#define NUMBER_OF_TEST_POINTS 2001u

#define CHECK(condition)                         \
    do {                                         \
        if (!(condition)) {                      \
            fprintf(                             \
                stderr,                          \
                "Test fehlgeschlagen: %s:%d\n",  \
                __FILE__,                        \
                __LINE__                         \
            );                                   \
            return 1;                            \
        }                                        \
    } while (0)

static int test_valid_inputs(void)
{
    double maximum_error = 0.0;

    for (unsigned int i = 0u;
         i < NUMBER_OF_TEST_POINTS;
         ++i) {

        const double ratio =
            (double)i /
            (double)(NUMBER_OF_TEST_POINTS - 1u);

        const double x =
            -PI_OVER_8 +
            2.0 * PI_OVER_8 * ratio;

        const protected_double_t input =
            protected_double_create(x);

        const safe_sin_result_t result =
            safe_sin(input);

        CHECK(result.status == SAFE_SIN_OK);
        CHECK(result.syndrome == 0u);

        double decoded_result = 0.0;

        const safe_sin_output_status_t output_status =
            safe_sin_result_decode(
                &result,
                &decoded_result
            );

        CHECK(
            output_status ==
            SAFE_SIN_OUTPUT_OK
        );

        const double error =
            fabs(decoded_result - sin(x));

        if (error > maximum_error) {
            maximum_error = error;
        }
    }

    printf(
        "Maximaler safe_sin-Fehler: %.17g\n",
        maximum_error
    );

    return 0;
}

static int test_corrupted_input(void)
{
    protected_double_t input =
        protected_double_create(0.2);

    input.bits ^= UINT64_C(1) << 22u;

    const safe_sin_result_t result =
        safe_sin(input);

    CHECK(
        result.status ==
        SAFE_SIN_INPUT_CORRUPTED
    );

    CHECK(
        (result.syndrome & SYNDROME_INPUT) != 0u
    );

    return 0;
}

static int test_domain_error(void)
{
    const protected_double_t input =
        protected_double_create(0.5);

    const safe_sin_result_t result =
        safe_sin(input);

    CHECK(
        result.status ==
        SAFE_SIN_DOMAIN_ERROR
    );

    return 0;
}

static int test_nonfinite_input(void)
{
    const protected_double_t input =
        protected_double_create(INFINITY);

    const safe_sin_result_t result =
        safe_sin(input);

    CHECK(
        result.status ==
        SAFE_SIN_NONFINITE_VALUE
    );

    CHECK(
        (result.syndrome &
         SYNDROME_NONFINITE) != 0u
    );

    return 0;
}

int main(void)
{
    if (test_valid_inputs() != 0) {
        return 1;
    }

    if (test_corrupted_input() != 0) {
        return 1;
    }

    if (test_domain_error() != 0) {
        return 1;
    }

    if (test_nonfinite_input() != 0) {
        return 1;
    }

    printf("safe_sin tests erfolgreich\n");

    return 0;
}