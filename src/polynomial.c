#include "polynomial.h"

#include <math.h>
#include <stddef.h>

/*
 * Implementiert unabhängige Polynomapproximationen für Sinus
 * und Kosinus.
 *
 * Die Polynome basieren auf Taylorentwicklungen um null und werden
 * in Horner-Form ausgewertet. Sie bilden den zweiten Rechenpfad
 * neben den Funktionen sin() und cos() der Standardbibliothek.
 */

#define MAX_TAYLOR_TERMS 20u

bool polynomial_sin_taylor_n(
    double x,
    unsigned int number_of_terms,
    double *result)
{
    if (result == NULL ||
        !isfinite(x) ||
        number_of_terms == 0u ||
        number_of_terms > MAX_TAYLOR_TERMS) {
        return false;
    }

    const double x_squared = x * x;

    double term = x;
    double sum = term;

    for (unsigned int k = 1u;
         k < number_of_terms;
         ++k) {

        const double denominator =
            (double)(2u * k) *
            (double)(2u * k + 1u);

        term *= -x_squared / denominator;
        sum += term;
    }

    if (!isfinite(sum)) {
        return false;
    }

    *result = sum;
    return true;
}

bool polynomial_cos_taylor_n(
    double x,
    unsigned int number_of_terms,
    double *result)
{
    if (result == NULL ||
        !isfinite(x) ||
        number_of_terms == 0u ||
        number_of_terms > MAX_TAYLOR_TERMS) {
        return false;
    }

    const double x_squared = x * x;

    double term = 1.0;
    double sum = term;

    for (unsigned int k = 1u;
         k < number_of_terms;
         ++k) {

        const double denominator =
            (double)(2u * k - 1u) *
            (double)(2u * k);

        term *= -x_squared / denominator;
        sum += term;
    }

    if (!isfinite(sum)) {
        return false;
    }

    *result = sum;
    return true;
}

double polynomial_sin_fixed(double x)
{
    const double x_squared = x * x;

    /*
     * P13(x) =
     * x - x^3/3! + x^5/5! - ... + x^13/13!
     */
    double polynomial = 1.0 / 6227020800.0;

    polynomial =
        -1.0 / 39916800.0 + x_squared * polynomial;

    polynomial =
         1.0 / 362880.0 + x_squared * polynomial;

    polynomial =
        -1.0 / 5040.0 + x_squared * polynomial;

    polynomial =
         1.0 / 120.0 + x_squared * polynomial;

    polynomial =
        -1.0 / 6.0 + x_squared * polynomial;

    polynomial =
         1.0 + x_squared * polynomial;

    return x * polynomial;
}

double polynomial_cos_fixed(double x)
{
    const double x_squared = x * x;

    /*
     * P14(x) =
     * 1 - x^2/2! + x^4/4! - ... + x^12/12! - x^14/14!
     */
    double polynomial = -1.0 / 87178291200.0; /* -1 / 14! */

    polynomial =
         1.0 / 479001600.0 + x_squared * polynomial; /* +1 / 12! */

    polynomial =
        -1.0 / 3628800.0 + x_squared * polynomial;   /* -1 / 10! */

    polynomial =
         1.0 / 40320.0 + x_squared * polynomial;     /* +1 / 8! */

    polynomial =
        -1.0 / 720.0 + x_squared * polynomial;       /* -1 / 6! */

    polynomial =
         1.0 / 24.0 + x_squared * polynomial;        /* +1 / 4! */

    polynomial =
        -1.0 / 2.0 + x_squared * polynomial;         /* -1 / 2! */

    polynomial =
         1.0 + x_squared * polynomial;

    return polynomial;
}