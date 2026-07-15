#include "fault_injection.h"
#include "protected_double.h"
#include "safe_sin.h"
#include "campaign_common.h"

#include <float.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

/*
 * Führt eine systematische Single-Fault-Injection-Kampagne durch.
 *
 * Pro Lauf wird genau ein Bit an einem instrumentierten Fehlerpunkt
 * gekippt. Für viele Eingabewerte werden alle relevanten
 * Fehlerpunkte und alle 64 Bitpositionen untersucht.
 *
 * Die Ergebnisse werden klassifiziert und als CSV-Datei gespeichert.
 */

#define SAFE_SIN_MAX_ABS_INPUT \
    0.39269908169872415481

/*
 * Für die erste Kampagne verwenden wir eine vorläufige
 * Anwendungstoleranz.
 */
#define APPLICATION_ABS_TOLERANCE 1e-12
#define APPLICATION_REL_TOLERANCE 1e-12

#define NUMBER_OF_INPUTS 257u

typedef struct {
    uint64_t total;
    uint64_t triggered;
    uint64_t detected_internal;
    uint64_t detected_output;
    uint64_t masked;
    uint64_t benign;
    uint64_t sdc;
    uint64_t not_triggered;

    double maximum_accepted_absolute_error;
    bool accepted_nonfinite_output;
} campaign_statistics_t;

static const fault_point_t fault_points[] = {
    FI_AFTER_INPUT_DECODE_LIBRARY,
    FI_AFTER_INPUT_DECODE_CHECKER,

    FI_AFTER_LIBRARY_SIN,
    FI_AFTER_LIBRARY_COS,

    FI_AFTER_POLYNOMIAL_SIN,
    FI_AFTER_POLYNOMIAL_COS,

    FI_AFTER_DOUBLING,
    FI_AFTER_DOUBLE_ANGLE_POLYNOMIAL,

    FI_BEFORE_PRIMARY_OUTPUT_PROTECT,
    FI_BEFORE_CHECKER_OUTPUT_PROTECT,

    FI_PRIMARY_OUTPUT_BITS,
    FI_PRIMARY_OUTPUT_INVERSE_BITS,

    FI_CHECKER_OUTPUT_BITS,
    FI_CHECKER_OUTPUT_INVERSE_BITS
};


static void update_statistics(
    campaign_statistics_t *statistics,
    classification_t classification,
    bool output_decodable,
    double absolute_error)
{
    ++statistics->total;

    if (classification != CLASS_NOT_TRIGGERED) {
        ++statistics->triggered;
    }

    switch (classification) {
        case CLASS_DETECTED_INTERNAL:
            ++statistics->detected_internal;
            break;

        case CLASS_DETECTED_OUTPUT:
            ++statistics->detected_output;
            break;

        case CLASS_MASKED:
            ++statistics->masked;
            break;

        case CLASS_BENIGN:
            ++statistics->benign;
            break;

        case CLASS_SDC:
            ++statistics->sdc;
            break;

        case CLASS_NOT_TRIGGERED:
            ++statistics->not_triggered;
            break;

        default:
            break;
    }

    /*
     * "Akzeptiert" bedeutet hier:
     * - safe_sin meldet OK
     * - Ausgabe besteht die Inverted-Bits-Prüfung
     */
    if (output_decodable) {
        if (!isfinite(absolute_error)) {
            statistics->accepted_nonfinite_output = true;
            statistics->maximum_accepted_absolute_error =
                INFINITY;
        } else if (
            absolute_error >
            statistics->maximum_accepted_absolute_error) {

            statistics->maximum_accepted_absolute_error =
                absolute_error;
        }
    }
}

static void print_summary(
    const campaign_statistics_t *statistics,
    const char *output_path)
{
    const uint64_t harmful =
        statistics->detected_internal +
        statistics->detected_output +
        statistics->sdc;

    const uint64_t detected =
        statistics->detected_internal +
        statistics->detected_output;

    double harmful_detection_rate = 0.0;
    double sdc_rate = 0.0;

    if (harmful != 0u) {
        harmful_detection_rate =
            (double)detected /
            (double)harmful;
    }

    if (statistics->total != 0u) {
        sdc_rate =
            (double)statistics->sdc /
            (double)statistics->total;
    }

    printf("\nFault-Injection-Kampagne abgeschlossen\n");
    printf("-------------------------------------\n");
    printf(
        "CSV-Datei:                    %s\n",
        output_path
    );
    printf(
        "Gesamte Injektionen:          %llu\n",
        (unsigned long long)statistics->total
    );
    printf(
        "Ausgeloeste Injektionen:      %llu\n",
        (unsigned long long)statistics->triggered
    );
    printf(
        "Intern erkannt:               %llu\n",
        (unsigned long long)
        statistics->detected_internal
    );
    printf(
        "Durch Ausgabeschutz erkannt:  %llu\n",
        (unsigned long long)
        statistics->detected_output
    );
    printf(
        "Maskiert:                     %llu\n",
        (unsigned long long)statistics->masked
    );
    printf(
        "Benigne Abweichungen:         %llu\n",
        (unsigned long long)statistics->benign
    );
    printf(
        "Silent Data Corruptions:      %llu\n",
        (unsigned long long)statistics->sdc
    );
    printf(
        "Nicht ausgeloest:             %llu\n",
        (unsigned long long)
        statistics->not_triggered
    );
    printf(
        "Erkennungsquote schaedlicher "
        "Fehler: %.6f %%\n",
        100.0 * harmful_detection_rate
    );
    printf(
        "SDC-Rate aller Injektionen:   %.6f %%\n",
        100.0 * sdc_rate
    );

    if (statistics->accepted_nonfinite_output) {
        printf(
            "Maximal akzeptierter Fehler: nicht endlich\n"
        );
    } else {
        printf(
            "Maximal akzeptierter Fehler: %.17g\n",
            statistics
                ->maximum_accepted_absolute_error
        );
    }
}

int main(int argc, char **argv)
{
    const char *output_path =
        argc >= 2
            ? argv[1]
            : "fault_campaign.csv";

    FILE *output_file =
        fopen(output_path, "w");

    if (output_file == NULL) {
        fprintf(
            stderr,
            "CSV-Datei konnte nicht geoeffnet werden: %s\n",
            output_path
        );

        return EXIT_FAILURE;
    }

    fprintf(
        output_file,
        "x,"
        "fault_point,"
        "bit_index,"
        "status,"
        "syndrome,"
        "triggered,"
        "output_decodable,"
        "output,"
        "reference,"
        "absolute_error,"
        "relative_error,"
        "classification\n"
    );

    campaign_statistics_t statistics = {0};

    const size_t number_of_fault_points =
        sizeof(fault_points) /
        sizeof(fault_points[0]);

    for (unsigned int input_index = 0u;
         input_index < NUMBER_OF_INPUTS;
         ++input_index) {

        const double ratio =
            (double)input_index /
            (double)(NUMBER_OF_INPUTS - 1u);

        const double x =
            -SAFE_SIN_MAX_ABS_INPUT +
            2.0 *
            SAFE_SIN_MAX_ABS_INPUT *
            ratio;

        double baseline_output = 0.0;

        if (!compute_baseline(
                x,
                &baseline_output)) {

            fclose(output_file);
            return EXIT_FAILURE;
        }

    
        const double reference = sin(x);

        for (size_t point_index = 0u;
             point_index < number_of_fault_points;
             ++point_index) {

            const fault_point_t point =
                fault_points[point_index];

            for (unsigned int bit_index = 0u;
                 bit_index < 64u;
                 ++bit_index) {

                const bool configured =
                    fault_injection_configure(
                        point,
                        1u,
                        bit_index
                    );

                if (!configured) {
                    fprintf(
                        stderr,
                        "Fehlerkonfiguration fehlgeschlagen: "
                        "%s, Bit %u\n",
                        fault_point_name(point),
                        bit_index
                    );

                    fclose(output_file);
                    return EXIT_FAILURE;
                }

                const protected_double_t input =
                    protected_double_create(x);

                const safe_sin_result_t result =
                    safe_sin(input);

                const bool triggered =
                    fault_injection_was_triggered();

                fault_injection_disable();

                bool output_decodable = false;
                double calculated_output = NAN;
                double absolute_error = NAN;
                double relative_error = NAN;

                const classification_t classification =
                    classify_result(
                        triggered,
                        result,
                        baseline_output,
                        reference,
                        &output_decodable,
                        &calculated_output,
                        &absolute_error,
                        &relative_error
                    );

                update_statistics(
                    &statistics,
                    classification,
                    output_decodable,
                    absolute_error
                );

                fprintf(
                    output_file,
                    "%.17g,"
                    "%s,"
                    "%u,"
                    "%s,"
                    "%u,"
                    "%u,"
                    "%u,"
                    "%.17g,"
                    "%.17g,"
                    "%.17g,"
                    "%.17g,"
                    "%s\n",
                    x,
                    fault_point_name(point),
                    bit_index,
                    status_name(result.status),
                    (unsigned int)result.syndrome,
                    triggered ? 1u : 0u,
                    output_decodable ? 1u : 0u,
                    calculated_output,
                    reference,
                    absolute_error,
                    relative_error,
                    classification_name(classification)
                );
            }
        }
    }

    fclose(output_file);

    print_summary(
        &statistics,
        output_path
    );

    return EXIT_SUCCESS;
}