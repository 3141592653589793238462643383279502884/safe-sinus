#include "campaign_common.h"

#include "fault_injection.h"
#include "protected_double.h"

#include <float.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

/*
 * Enthält gemeinsam genutzte Hilfsfunktionen für Single- und
 * Double-Fault-Kampagnen.
 *
 * Dazu gehören:
 *   - fehlerfreie Baseline-Berechnung,
 *   - Konfiguration und Ausführung eines Kampagnenfalls,
 *   - Berechnung absoluter und relativer Fehler,
 *   - Klassifikation der Ergebnisse.
 */

#define APPLICATION_ABS_TOLERANCE 1e-12
#define APPLICATION_REL_TOLERANCE 1e-12



const char *classification_name(
    classification_t classification)
{
    switch (classification) {
        case CLASS_DETECTED_INTERNAL:
            return "DETECTED_INTERNAL";

        case CLASS_DETECTED_OUTPUT:
            return "DETECTED_OUTPUT";

        case CLASS_MASKED:
            return "MASKED";

        case CLASS_BENIGN:
            return "BENIGN";

        case CLASS_SDC:
            return "SDC";

        case CLASS_NOT_TRIGGERED:
            return "NOT_TRIGGERED";

        default:
            return "UNKNOWN";
    }
}

const char *status_name(
    safe_sin_status_t status)
{
    switch (status) {
        case SAFE_SIN_OK:
            return "SAFE_SIN_OK";

        case SAFE_SIN_DOMAIN_ERROR:
            return "SAFE_SIN_DOMAIN_ERROR";

        case SAFE_SIN_INPUT_CORRUPTED:
            return "SAFE_SIN_INPUT_CORRUPTED";

        case SAFE_SIN_NONFINITE_VALUE:
            return "SAFE_SIN_NONFINITE_VALUE";

        case SAFE_SIN_POLYNOMIAL_MISMATCH:
            return "SAFE_SIN_POLYNOMIAL_MISMATCH";

        case SAFE_SIN_DOUBLE_ANGLE_MISMATCH:
            return "SAFE_SIN_DOUBLE_ANGLE_MISMATCH";

        case SAFE_SIN_IDENTITY_MISMATCH:
            return "SAFE_SIN_IDENTITY_MISMATCH";

        case SAFE_SIN_CONTROL_FLOW_ERROR:
            return "SAFE_SIN_CONTROL_FLOW_ERROR";

        default:
            return "SAFE_SIN_UNKNOWN_STATUS";
    }
}

bool same_double_bits(
    double first,
    double second)
{
    uint64_t first_bits = 0u;
    uint64_t second_bits = 0u;

    memcpy(
        &first_bits,
        &first,
        sizeof(first_bits)
    );

    memcpy(
        &second_bits,
        &second,
        sizeof(second_bits)
    );

    return first_bits == second_bits;
}

bool error_is_acceptable(
    double absolute_error,
    double reference)
{
    const double tolerance =
        APPLICATION_ABS_TOLERANCE +
        APPLICATION_REL_TOLERANCE *
        fabs(reference);

    return absolute_error <= tolerance;
}

int compute_baseline(
    double x,
    double *baseline_output)
{
    fault_injection_disable();

    const protected_double_t input =
        protected_double_create(x);

    const safe_sin_result_t result =
        safe_sin(input);

    if (result.status != SAFE_SIN_OK) {
        fprintf(
            stderr,
            "Baseline fehlgeschlagen fuer x = %.17g: %s\n",
            x,
            status_name(result.status)
        );

        return 0;
    }

    const safe_sin_output_status_t output_status =
        safe_sin_result_decode(
            &result,
            baseline_output
        );

    if (output_status != SAFE_SIN_OUTPUT_OK) {
        fprintf(
            stderr,
            "Baseline-Ausgabe konnte nicht decodiert werden "
            "fuer x = %.17g\n",
            x
        );

        return 0;
    }

    return 1;
}

bool campaign_compute_baseline(
    double x,
    double *baseline_output)
{
    return compute_baseline(
        x,
        baseline_output
    ) != 0;
}

classification_t classify_result(
    bool triggered,
    safe_sin_result_t result,
    double baseline_output,
    double reference,
    bool *output_decodable,
    double *output,
    double *absolute_error,
    double *relative_error)
{
    *output_decodable = false;
    *output = NAN;
    *absolute_error = NAN;
    *relative_error = NAN;

    if (!triggered) {
        return CLASS_NOT_TRIGGERED;
    }

    /*
     * Eine interne Prüfung hat den Fehler erkannt.
     */
    if (result.status != SAFE_SIN_OK) {
        return CLASS_DETECTED_INTERNAL;
    }

    const safe_sin_output_status_t output_status =
    safe_sin_result_decode(
        &result,
        output
    );

    if (output_status != SAFE_SIN_OUTPUT_OK) {
        return CLASS_DETECTED_OUTPUT;
    }

    /*
     * Die Funktion selbst meldete OK.
     * Jetzt prüft der Verbraucher die geschützte Ausgabe.
     */
    *output_decodable = true;

    /*
     * Eine korrekt codierte, aber nicht endliche Ausgabe
     * ist eine Silent Data Corruption.
     */
    if (!isfinite(*output)) {
        *absolute_error = INFINITY;
        *relative_error = INFINITY;
        return CLASS_SDC;
    }

    *absolute_error =
        fabs(*output - reference);

    *relative_error =
        *absolute_error /
        fmax(fabs(reference), DBL_MIN);

    /*
     * Der Fehlerpunkt wurde erreicht, hatte aber keine
     * Auswirkung auf die endgültigen Ausgabebits.
     */
    if (same_double_bits(
            *output,
            baseline_output)) {

        return CLASS_MASKED;
            }

    /*
     * Die Ausgabe hat sich verändert, bleibt aber innerhalb
     * der vorläufigen Anwendungstoleranz.
     */
    if (error_is_acceptable(
            *absolute_error,
            reference)) {

        return CLASS_BENIGN;
            }

    return CLASS_SDC;
}

bool campaign_run_case(
    double x,
    double baseline_output,
    double reference,
    const campaign_case_t *campaign_case,
    campaign_result_t *campaign_result)
{
    if (campaign_case == NULL ||
        campaign_result == NULL ||
        campaign_case->fault_count == 0u ||
        campaign_case->fault_count >
            FAULT_INJECTION_MAX_PLANS) {

        return false;
    }

    *campaign_result =
        (campaign_result_t){0};

    fault_injection_disable_all();

    for (unsigned int i = 0u;
         i < campaign_case->fault_count;
         ++i) {

        const campaign_fault_t *fault =
            &campaign_case->faults[i];

        if (!fault_injection_configure_plan(
                i,
                fault->point,
                fault->occurrence,
                fault->bit_index)) {

            fault_injection_disable_all();
            return false;
        }
    }

    const protected_double_t input =
        protected_double_create(x);

    const safe_sin_result_t safe_result =
        safe_sin(input);

    unsigned int triggered_faults = 0u;

    for (unsigned int i = 0u;
         i < campaign_case->fault_count;
         ++i) {

        if (fault_injection_plan_was_triggered(i)) {
            ++triggered_faults;
        }
    }

    fault_injection_disable_all();

    campaign_result->configured_faults =
        campaign_case->fault_count;

    campaign_result->triggered_faults =
        triggered_faults;

    campaign_result->internal_status =
        safe_result.status;

    campaign_result->syndrome =
        safe_result.syndrome;

    campaign_result->output_status =
        SAFE_SIN_OUTPUT_INTERNAL_ERROR;

    campaign_result->output_accepted = false;
    campaign_result->output = NAN;
    campaign_result->absolute_error = NAN;
    campaign_result->relative_error = NAN;

    if (triggered_faults == 0u) {
        campaign_result->classification =
            CLASS_NOT_TRIGGERED;

        return true;
    }

    if (triggered_faults <
        campaign_case->fault_count) {

        campaign_result->classification =
            CLASS_PARTIALLY_TRIGGERED;

        return true;
    }

    if (safe_result.status != SAFE_SIN_OK) {
        campaign_result->classification =
            CLASS_DETECTED_INTERNAL;

        return true;
    }

    double output = NAN;

    const safe_sin_output_status_t output_status =
        safe_sin_result_decode(
            &safe_result,
            &output
        );

    campaign_result->output_status =
        output_status;

    if (output_status != SAFE_SIN_OUTPUT_OK) {
        campaign_result->classification =
            CLASS_DETECTED_OUTPUT;

        return true;
    }

    campaign_result->output_accepted = true;
    campaign_result->output = output;

    if (!isfinite(output)) {
        campaign_result->absolute_error =
            INFINITY;

        campaign_result->relative_error =
            INFINITY;

        campaign_result->classification =
            CLASS_SDC;

        return true;
    }

    campaign_result->absolute_error =
        fabs(output - reference);

    campaign_result->relative_error =
        campaign_result->absolute_error /
        fmax(fabs(reference), DBL_MIN);

    if (same_double_bits(
            output,
            baseline_output)) {

        campaign_result->classification =
            CLASS_MASKED;

        return true;
    }

    if (error_is_acceptable(
            campaign_result->absolute_error,
            reference)) {

        campaign_result->classification =
            CLASS_BENIGN;

        return true;
    }

    campaign_result->classification =
        CLASS_SDC;

    return true;
}

