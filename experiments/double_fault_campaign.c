#include "campaign_common.h"

#include "fault_injection.h"

#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

/*
 * Führt gezielte Double-Fault-Injection-Kampagnen durch.
 *
 * Pro Lauf werden zwei Fehlerpläne aktiviert. Untersucht werden
 * korrelierte Fehler, bei denen dasselbe Bit in zwei
 * unterschiedlichen Rechen- oder Ausgabepfaden gekippt wird.
 */

#define SAFE_SIN_MAX_ABS_INPUT \
    0.39269908169872415481

#define NUMBER_OF_INPUTS 257u

typedef struct {
    const char *name;
    fault_point_t point_a;
    fault_point_t point_b;
} double_fault_scenario_t;


typedef struct {
    uint64_t total;

    uint64_t detected_internal;
    uint64_t detected_output;

    uint64_t masked;
    uint64_t benign;
    uint64_t sdc;

    uint64_t not_triggered;
    uint64_t partially_triggered;

    double maximum_accepted_absolute_error;
    bool accepted_nonfinite_output;
} campaign_statistics_t;

/*
 * Zunächst untersuchen wir gezielte korrelierte Fehler:
 * In beiden Pfaden wird jeweils derselbe Bitindex gekippt.
 */
static const double_fault_scenario_t scenarios[] = {
    {
        .name = "SAME_INPUT_BIT",
        .point_a =
            FI_AFTER_INPUT_DECODE_LIBRARY,
        .point_b =
            FI_AFTER_INPUT_DECODE_CHECKER
    },
    {
        .name = "SAME_OUTPUT_BIT_BEFORE_PROTECT",
        .point_a =
            FI_BEFORE_PRIMARY_OUTPUT_PROTECT,
        .point_b =
            FI_BEFORE_CHECKER_OUTPUT_PROTECT
    },
    {
        .name = "SAME_SIN_RESULT_BIT",
        .point_a =
            FI_AFTER_LIBRARY_SIN,
        .point_b =
            FI_AFTER_POLYNOMIAL_SIN
    }
};

static const char *output_status_name(
    safe_sin_output_status_t status)
{
    switch (status) {
        case SAFE_SIN_OUTPUT_OK:
            return "SAFE_SIN_OUTPUT_OK";

        case SAFE_SIN_OUTPUT_INTERNAL_ERROR:
            return "SAFE_SIN_OUTPUT_INTERNAL_ERROR";

        case SAFE_SIN_OUTPUT_PRIMARY_CORRUPTED:
            return "SAFE_SIN_OUTPUT_PRIMARY_CORRUPTED";

        case SAFE_SIN_OUTPUT_CHECKER_CORRUPTED:
            return "SAFE_SIN_OUTPUT_CHECKER_CORRUPTED";

        case SAFE_SIN_OUTPUT_MISMATCH:
            return "SAFE_SIN_OUTPUT_MISMATCH";

        default:
            return "SAFE_SIN_OUTPUT_UNKNOWN";
    }
}

static void update_statistics(
    campaign_statistics_t *statistics,
    const campaign_result_t *result)
{
    ++statistics->total;

    switch (result->classification) {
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

        case CLASS_PARTIALLY_TRIGGERED:
            ++statistics->partially_triggered;
            break;

        default:
            break;
    }

    /*
     * Eine Ausgabe gilt hier als akzeptiert, wenn sie die
     * Verbraucherprüfung bestanden hat.
     */
    if (!result->output_accepted) {
        return;
    }

    if (!isfinite(result->absolute_error)) {
        statistics->accepted_nonfinite_output = true;
        statistics->maximum_accepted_absolute_error =
            INFINITY;

        return;
    }

    if (result->absolute_error >
        statistics->maximum_accepted_absolute_error) {

        statistics->maximum_accepted_absolute_error =
            result->absolute_error;
    }
}

static void print_statistics(
    const char *label,
    const campaign_statistics_t *statistics)
{
    const uint64_t detected =
        statistics->detected_internal +
        statistics->detected_output;

    const uint64_t harmful =
        detected +
        statistics->sdc;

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

    printf("\n%s\n", label);
    printf("----------------------------------------\n");

    printf(
        "Gesamte Laeufe:                %llu\n",
        (unsigned long long)statistics->total
    );

    printf(
        "Intern erkannt:                %llu\n",
        (unsigned long long)
        statistics->detected_internal
    );

    printf(
        "Am Ausgang erkannt:            %llu\n",
        (unsigned long long)
        statistics->detected_output
    );

    printf(
        "Maskiert:                      %llu\n",
        (unsigned long long)statistics->masked
    );

    printf(
        "Benigne Abweichungen:          %llu\n",
        (unsigned long long)statistics->benign
    );

    printf(
        "Silent Data Corruptions:       %llu\n",
        (unsigned long long)statistics->sdc
    );

    printf(
        "Nicht ausgeloest:              %llu\n",
        (unsigned long long)
        statistics->not_triggered
    );

    printf(
        "Nur teilweise ausgeloest:      %llu\n",
        (unsigned long long)
        statistics->partially_triggered
    );

    printf(
        "Erkennungsquote schaedlicher "
        "Fehler: %.6f %%\n",
        100.0 * harmful_detection_rate
    );

    printf(
        "SDC-Rate:                      %.6f %%\n",
        100.0 * sdc_rate
    );

    if (statistics->accepted_nonfinite_output) {
        printf(
            "Maximal akzeptierter Fehler:  "
            "nicht endlich\n"
        );
    } else {
        printf(
            "Maximal akzeptierter Fehler:  %.17g\n",
            statistics
                ->maximum_accepted_absolute_error
        );
    }
}

static bool write_csv_row(
    FILE *output_file,
    const double_fault_scenario_t *scenario,
    double x,
    unsigned int bit_a,
    unsigned int bit_b,
    double reference,
    const campaign_result_t *result)
{
    const int written = fprintf(
        output_file,
        "%s,"
        "%.17g,"
        "%s,"
        "%u,"
        "%s,"
        "%u,"
        "%u,"
        "%u,"
        "%s,"
        "%s,"
        "%u,"
        "%u,"
        "%.17g,"
        "%.17g,"
        "%.17g,"
        "%.17g,"
        "%s\n",

        scenario->name,
        x,

        fault_point_name(scenario->point_a),
        bit_a,

        fault_point_name(scenario->point_b),
        bit_b,

        result->configured_faults,
        result->triggered_faults,

        status_name(result->internal_status),
        output_status_name(result->output_status),

        (unsigned int)result->syndrome,

        result->output_accepted ? 1u : 0u,

        result->output,
        reference,
        result->absolute_error,
        result->relative_error,

        classification_name(result->classification)
    );

    return written >= 0;
}

int main(int argc, char **argv)
{
    const char *output_path =
        argc >= 2
            ? argv[1]
            : "double_fault_campaign.csv";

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
        "scenario,"
        "x,"
        "fault_point_a,"
        "bit_index_a,"
        "fault_point_b,"
        "bit_index_b,"
        "configured_faults,"
        "triggered_faults,"
        "internal_status,"
        "output_status,"
        "syndrome,"
        "output_accepted,"
        "output,"
        "reference,"
        "absolute_error,"
        "relative_error,"
        "classification\n"
    );

    const size_t number_of_scenarios =
        sizeof(scenarios) /
        sizeof(scenarios[0]);

    campaign_statistics_t global_statistics = {0};

    campaign_statistics_t scenario_statistics[
        sizeof(scenarios) /
        sizeof(scenarios[0])
    ];

    for (size_t i = 0u;
         i < number_of_scenarios;
         ++i) {

        scenario_statistics[i] =
            (campaign_statistics_t){0};
    }

    for (size_t scenario_index = 0u;
         scenario_index < number_of_scenarios;
         ++scenario_index) {

        const double_fault_scenario_t *scenario =
            &scenarios[scenario_index];

        printf(
            "Starte Szenario: %s\n",
            scenario->name
        );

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

            if (!campaign_compute_baseline(
                    x,
                    &baseline_output)) {

                fprintf(
                    stderr,
                    "Baseline fehlgeschlagen "
                    "fuer x = %.17g\n",
                    x
                );

                fclose(output_file);
                return EXIT_FAILURE;
            }

            
            const double reference =
                sin(x);

            /*
             * Im ersten Double-Fault-Versuch wird in beiden
             * Pfaden jeweils dasselbe Bit gekippt.
             */
            for (unsigned int bit_index = 0u;
                 bit_index < 64u;
                 ++bit_index) {

                const campaign_case_t campaign_case = {
                    .fault_count = 2u,
                    .faults = {
                        {
                            .point =
                                scenario->point_a,
                            .occurrence = 1u,
                            .bit_index = bit_index
                        },
                        {
                            .point =
                                scenario->point_b,
                            .occurrence = 1u,
                            .bit_index = bit_index
                        }
                    }
                };
                campaign_result_t campaign_result = {0};

                if (!campaign_run_case(
                        x,
                        baseline_output,
                        reference,
                        &campaign_case,
                        &campaign_result)) {

                    fprintf(
                        stderr,
                        "Kampagnenlauf fehlgeschlagen: "
                        "%s, x = %.17g, Bit = %u\n",
                        scenario->name,
                        x,
                        bit_index
                    );

                    fclose(output_file);
                    return EXIT_FAILURE;
                }

                update_statistics(
                    &global_statistics,
                    &campaign_result
                );

                update_statistics(
                    &scenario_statistics[
                        scenario_index
                    ],
                    &campaign_result
                );

                if (!write_csv_row(
                        output_file,
                        scenario,
                        x,
                        bit_index,
                        bit_index,
                        reference,
                        &campaign_result)) {

                    fprintf(
                        stderr,
                        "Fehler beim Schreiben der CSV-Datei.\n"
                    );

                    fclose(output_file);
                    return EXIT_FAILURE;
                }
            }
        }
    }

    if (fclose(output_file) != 0) {
        fprintf(
            stderr,
            "CSV-Datei konnte nicht korrekt "
            "geschlossen werden.\n"
        );

        return EXIT_FAILURE;
    }

    printf(
        "\nDouble-Fault-Campaign abgeschlossen\n"
    );

    printf(
        "CSV-Datei: %s\n",
        output_path
    );

    print_statistics(
        "Gesamtauswertung",
        &global_statistics
    );

    for (size_t scenario_index = 0u;
         scenario_index < number_of_scenarios;
         ++scenario_index) {

        print_statistics(
            scenarios[scenario_index].name,
            &scenario_statistics[scenario_index]
        );
    }

    return EXIT_SUCCESS;
}