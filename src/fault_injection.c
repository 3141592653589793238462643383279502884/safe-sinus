#include "fault_injection.h"

#include <string.h>

/*
 *   Implementiert die gezielte Injektion reproduzierbarer Bitfehler.
 *
 * Fehlerpläne legen fest:
 *   - an welchem instrumentierten Punkt,
 *   - beim wievielten Auftreten,
 *   - an welcher Bitposition
 *   ein Bit gekippt wird.
 *
 * Mehrere gleichzeitig aktive Fehlerpläne ermöglichen auch
 * Double-Fault-Kampagnen.
 */

const char *fault_point_name(fault_point_t point)
{
    switch (point) {
    case FI_NONE:
        return "FI_NONE";

    case FI_AFTER_INPUT_DECODE_LIBRARY:
        return "FI_AFTER_INPUT_DECODE_LIBRARY";

    case FI_AFTER_INPUT_DECODE_CHECKER:
        return "FI_AFTER_INPUT_DECODE_CHECKER";

    case FI_AFTER_LIBRARY_SIN:
        return "FI_AFTER_LIBRARY_SIN";

    case FI_AFTER_LIBRARY_COS:
        return "FI_AFTER_LIBRARY_COS";

    case FI_AFTER_POLYNOMIAL_SIN:
        return "FI_AFTER_POLYNOMIAL_SIN";

    case FI_AFTER_POLYNOMIAL_COS:
        return "FI_AFTER_POLYNOMIAL_COS";

    case FI_AFTER_DOUBLING:
        return "FI_AFTER_DOUBLING";

    case FI_AFTER_DOUBLE_ANGLE_POLYNOMIAL:
        return "FI_AFTER_DOUBLE_ANGLE_POLYNOMIAL";

    case FI_BEFORE_PRIMARY_OUTPUT_PROTECT:
        return "FI_BEFORE_PRIMARY_OUTPUT_PROTECT";

    case FI_BEFORE_CHECKER_OUTPUT_PROTECT:
        return "FI_BEFORE_CHECKER_OUTPUT_PROTECT";

    case FI_PRIMARY_OUTPUT_BITS:
        return "FI_PRIMARY_OUTPUT_BITS";

    case FI_PRIMARY_OUTPUT_INVERSE_BITS:
        return "FI_PRIMARY_OUTPUT_INVERSE_BITS";

    case FI_CHECKER_OUTPUT_BITS:
        return "FI_CHECKER_OUTPUT_BITS";

    case FI_CHECKER_OUTPUT_INVERSE_BITS:
        return "FI_CHECKER_OUTPUT_INVERSE_BITS";

    default:
        return "FI_UNKNOWN";
    }
}

typedef struct {
    bool enabled;
    bool triggered;

    fault_point_t point;

    unsigned int target_occurrence;
    unsigned int current_occurrence;
    unsigned int bit_index;
} fault_plan_t;

static fault_plan_t active_plans[
    FAULT_INJECTION_MAX_PLANS
] = {0};


bool fault_injection_configure_plan(
    unsigned int plan_index,
    fault_point_t point,
    unsigned int occurrence,
    unsigned int bit_index)
{
    if (plan_index >= FAULT_INJECTION_MAX_PLANS ||
        point == FI_NONE ||
        occurrence == 0u ||
        bit_index >= 64u) {
        return false;
        }

    fault_plan_t *plan =
        &active_plans[plan_index];

    plan->enabled = true;
    plan->triggered = false;
    plan->point = point;
    plan->target_occurrence = occurrence;
    plan->current_occurrence = 0u;
    plan->bit_index = bit_index;

    return true;
}

bool fault_injection_configure(
    fault_point_t point,
    unsigned int occurrence,
    unsigned int bit_index)
{
    fault_injection_disable_all();

    return fault_injection_configure_plan(
        0u,
        point,
        occurrence,
        bit_index
    );
}
void fault_injection_disable(void)
{
    fault_injection_disable_all();
}
void fault_injection_disable_all(void)
{
    for (unsigned int i = 0u;
         i < FAULT_INJECTION_MAX_PLANS;
         ++i) {

        active_plans[i].enabled = false;
        active_plans[i].triggered = false;
        active_plans[i].point = FI_NONE;
        active_plans[i].target_occurrence = 0u;
        active_plans[i].current_occurrence = 0u;
        active_plans[i].bit_index = 0u;
         }
}

bool fault_injection_plan_was_triggered(
    unsigned int plan_index)
{
    if (plan_index >= FAULT_INJECTION_MAX_PLANS) {
        return false;
    }

    return active_plans[plan_index].triggered;
}
bool fault_injection_was_triggered(void)
{
    return fault_injection_plan_was_triggered(0u);
}
bool fault_injection_all_plans_triggered(void)
{
    bool found_active_plan = false;

    for (unsigned int i = 0u;
         i < FAULT_INJECTION_MAX_PLANS;
         ++i) {

        const fault_plan_t *plan =
            &active_plans[i];

        if (!plan->enabled) {
            continue;
        }

        found_active_plan = true;

        if (!plan->triggered) {
            return false;
        }
         }

    return found_active_plan;
}

uint64_t fault_inject_u64(
    fault_point_t point,
    uint64_t value)
{
    for (unsigned int i = 0u;
         i < FAULT_INJECTION_MAX_PLANS;
         ++i) {

        fault_plan_t *plan =
            &active_plans[i];

        if (!plan->enabled ||
            plan->point != point) {
            continue;
            }

        ++plan->current_occurrence;

        if (plan->current_occurrence !=
            plan->target_occurrence) {
            continue;
            }

        value ^=
            UINT64_C(1) << plan->bit_index;

        plan->triggered = true;
         }

    return value;
}

double fault_inject_double(
    fault_point_t point,
    double value)
{
    uint64_t bits = 0u;

    memcpy(&bits, &value, sizeof(bits));

    for (unsigned int i = 0u;
         i < FAULT_INJECTION_MAX_PLANS;
         ++i) {

        fault_plan_t *plan =
            &active_plans[i];

        if (!plan->enabled ||
            plan->point != point) {
            continue;
            }

        ++plan->current_occurrence;

        if (plan->current_occurrence !=
            plan->target_occurrence) {
            continue;
            }

        bits ^=
            UINT64_C(1) << plan->bit_index;

        plan->triggered = true;
         }

    memcpy(&value, &bits, sizeof(value));

    return value;
}