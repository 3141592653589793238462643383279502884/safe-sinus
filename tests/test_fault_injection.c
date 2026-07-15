#include "fault_injection.h"
#include "protected_double.h"
#include "safe_sin.h"

#include <math.h>
#include <stdio.h>

/*
 * Prüft die grundlegende Funktionsweise der gezielten
 * Fault-Injection-Punkte.
 *
 * Für ausgewählte Fehlerpunkte wird jeweils ein festgelegtes Bit
 * gekippt. Anschließend wird geprüft, ob
 *
 *   - der Fehler tatsächlich ausgelöst wurde,
 *   - die erwartete Schutzschicht ihn erkennt,
 *   - der passende Status und das passende Syndrom gesetzt werden.
 *
 */

#define CHECK(condition)                         \
    do {                                         \
        if (!(condition)) {                      \
            fprintf(                             \
                stderr,                          \
                "Test fehlgeschlagen: %s:%d\n",  \
                __FILE__,                        \
                __LINE__                         \
            );                                   \
            fault_injection_disable();           \
            return 1;                            \
        }                                        \
    } while (0)

static int test_without_fault(void)
{
    fault_injection_disable();

    const protected_double_t input =
        protected_double_create(0.2);

    const safe_sin_result_t result =
        safe_sin(input);

    CHECK(result.status == SAFE_SIN_OK);
    CHECK(result.syndrome == 0u);

    return 0;
}

static int test_library_input_sign_flip(void)
{
    const bool configured =
        fault_injection_configure(
            FI_AFTER_INPUT_DECODE_LIBRARY,
            1u,
            63u
        );

    CHECK(configured);

    const protected_double_t input =
        protected_double_create(0.2);

    const safe_sin_result_t result =
        safe_sin(input);

    CHECK(fault_injection_was_triggered());

    /*
     * x_library wurde verändert.
     * Die Rückprüfung gegen das ursprüngliche
     * geschützte Eingabecodewort muss das erkennen.
     */
    CHECK(
        result.status ==
        SAFE_SIN_INPUT_CORRUPTED
    );

    CHECK(
        (result.syndrome & SYNDROME_INPUT) != 0u
    );

    fault_injection_disable();

    return 0;
}

static int test_checker_input_sign_flip(void)
{
    const bool configured =
        fault_injection_configure(
            FI_AFTER_INPUT_DECODE_CHECKER,
            1u,
            63u
        );

    CHECK(configured);

    const protected_double_t input =
        protected_double_create(0.2);

    const safe_sin_result_t result =
        safe_sin(input);

    CHECK(fault_injection_was_triggered());

    /*
     * x_checker wurde verändert.
     * Auch dies muss durch die Rückprüfung erkannt werden.
     */
    CHECK(
        result.status ==
        SAFE_SIN_INPUT_CORRUPTED
    );

    CHECK(
        (result.syndrome & SYNDROME_INPUT) != 0u
    );

    fault_injection_disable();

    return 0;
}


int main(void)
{
   if (test_without_fault() != 0) {
        return 1;
      }

   if (test_library_input_sign_flip() != 0) {
       return 1;
    }

    if (test_checker_input_sign_flip() != 0) {
        return 1;
    }

    printf("Fault-Injection-Tests erfolgreich\n");

    return 0;
}