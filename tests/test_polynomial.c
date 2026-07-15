#include "polynomial.h"

#include <math.h>
#include <stdio.h>

#define PI_OVER_4 \
0.78539816339744830962

#define NUMBER_OF_TEST_POINTS 10001u

/*
 *   Untersucht die Genauigkeit der Taylor- beziehungsweise
 *   Polynomapproximationen für Sinus und Kosinus.
 *
 *   Die Tests dienen zur Auswahl und Validierung eines ausreichend
 *   hohen Polynomgrades für den verwendeten Eingabebereich.
 */

int main(void)
{
    double maximum_sin_error = 0.0;
    double maximum_cos_error = 0.0;

    for (unsigned int i = 0u;
         i < NUMBER_OF_TEST_POINTS;
         ++i) {

        const double ratio =
            (double)i /
            (double)(NUMBER_OF_TEST_POINTS - 1u);

        const double x =
            -PI_OVER_4 +
            2.0 * PI_OVER_4 * ratio;

        const double sin_error =
            fabs(
                polynomial_sin_fixed(x) -
                sin(x)
            );

        const double cos_error =
            fabs(
                polynomial_cos_fixed(x) -
                cos(x)
            );

        if (sin_error > maximum_sin_error) {
            maximum_sin_error = sin_error;
        }

        if (cos_error > maximum_cos_error) {
            maximum_cos_error = cos_error;
        }
         }

    printf(
        "Maximaler Sinusfehler:   %.17g\n",
        maximum_sin_error
    );

    printf(
        "Maximaler Kosinusfehler: %.17g\n",
        maximum_cos_error
    );

    if (maximum_sin_error > 5e-14 ||
        maximum_cos_error > 5e-14) {

        fprintf(
            stderr,
            "Polynomfehler ist zu gross.\n"
        );

        return 1;
        }

    return 0;
}