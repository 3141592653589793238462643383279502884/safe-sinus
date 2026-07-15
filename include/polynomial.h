#ifndef POLYNOMIAL_H
#define POLYNOMIAL_H

#include <stdbool.h>

/*
 * Deklariert die Taylor- und festen Polynomapproximationen für
 * Sinus und Kosinus.
 */
bool polynomial_sin_taylor_n(
    double x,
    unsigned int number_of_terms,
    double *result
);

bool polynomial_cos_taylor_n(
    double x,
    unsigned int number_of_terms,
    double *result
);

/*
 * Feste Straight-Line-Varianten.
 */
double polynomial_sin_fixed(double x);
double polynomial_cos_fixed(double x);

#endif