#include "protected_double.h"
#include "safe_sin.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>

/*
 * Demonstriert die Verwendung der SafeSinus-Bibliothek über
 * die Kommandozeile.
 *
 * Das Programm liest einen double-Wert aus einem Programmargument,
 * erzeugt daraus eine geschützte Eingabe, ruft safe_sin() auf und
 * prüft anschließend die geschützte Ausgabe.
 *
 * Beispiel:
 *   safe_sin_demo.exe 0.25
 */

int main(int argc, char *argv[])
{
    if (argc != 2) {
        fprintf(
            stderr,
            "Verwendung: %s <x in Radiant>\n",
            argv[0]
        );

        return 1;
    }

    errno = 0;
    char *end = NULL;

    const double x = strtod(argv[1], &end);

    if (errno != 0 ||
        end == argv[1] ||
        *end != '\0') {

        fprintf(stderr, "Ungueltige Zahl: %s\n", argv[1]);
        return 1;
    }

    const protected_double_t input =
        protected_double_create(x);

    const safe_sin_result_t result =
        safe_sin(input);

    if (result.status != SAFE_SIN_OK) {
        fprintf(
            stderr,
            "Interner Fehler: Status=%d, Syndrom=0x%08X\n",
            (int)result.status,
            (unsigned int)result.syndrome
        );

        return 1;
    }

    double output = 0.0;

    const safe_sin_output_status_t output_status =
        safe_sin_result_decode(
            &result,
            &output
        );

    if (output_status != SAFE_SIN_OUTPUT_OK) {
        fprintf(
            stderr,
            "Ausgabepruefung fehlgeschlagen: %d\n",
            (int)output_status
        );

        return 1;
    }

    printf("x             = %.17g\n", x);
    printf("safe_sin(x)   = %.17g\n", output);

    return 0;
}