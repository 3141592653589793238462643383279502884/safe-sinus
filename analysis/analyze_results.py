from __future__ import annotations
from typing import cast
import argparse
from pathlib import Path

import matplotlib.pyplot as plt
import pandas as pd

"""
Liest die CSV-Ergebnisse der Single- und Double-Fault-Kampagnen
ein und bereitet sie für die Auswertung auf.

Funktionen:
    - automatische Erkennung des Kampagnentyps,
    - Normalisierung der unterschiedlichen CSV-Schemata,
    - Gruppierung nach Fehlerpunkt, Bitklasse und Szenario,
    - Zusammenfassung erkannter, maskierter, benign akzeptierter
      und unzulässig akzeptierter Fehler.
Ausgabe:
    Das Skript erzeugt CSV-Zusammenfassungen nach Fehlerpunkt,
    Bitklasse und Syndrom, listet die größten akzeptierten
    numerischen Abweichungen auf und visualisiert die
    Fehlerklassifikationen je Fault-Injection-Punkt.
"""

CLASSIFICATIONS = [
    "DETECTED_INTERNAL",
    "DETECTED_OUTPUT",
    "MASKED",
    "BENIGN",
    "SDC",
    "NOT_TRIGGERED",
]

SYNDROME_BITS = {
    "INPUT": 1 << 0,
    "NONFINITE": 1 << 1,
    "POLYNOMIAL": 1 << 2,
    "DOUBLE_ANGLE": 1 << 3,
    "IDENTITY": 1 << 4,
    "CONTROL_FLOW": 1 << 5,
}
SINGLE_FAULT_COLUMNS = {
    "x",
    "fault_point",
    "bit_index",
    "status",
    "syndrome",
    "triggered",
    "output_decodable",
    "output",
    "reference",
    "absolute_error",
    "relative_error",
    "classification",
}

DOUBLE_FAULT_COLUMNS = {
    "scenario",
    "x",
    "fault_point_a",
    "bit_index_a",
    "fault_point_b",
    "bit_index_b",
    "configured_faults",
    "triggered_faults",
    "internal_status",
    "output_status",
    "syndrome",
    "output_accepted",
    "output",
    "reference",
    "absolute_error",
    "relative_error",
    "classification",
}

def normalize_campaign_dataframe(
        dataframe: pd.DataFrame,
) -> tuple[pd.DataFrame, str]:
    """
    Erkennt automatisch, ob eine Single- oder Double-Fault-CSV
    eingelesen wurde, und erzeugt gemeinsame Spaltennamen.
    """
    columns = set(dataframe.columns)

    if DOUBLE_FAULT_COLUMNS.issubset(columns):
        normalized = dataframe.copy()

        normalized["campaign_type"] = "double"

        # Gemeinsame Namen für bestehende Auswertungsfunktionen.
        normalized["status"] = normalized["internal_status"]

        normalized["triggered"] = (
                normalized["triggered_faults"]
                == normalized["configured_faults"]
        )

        normalized["output_decodable"] = (
            normalized["output_accepted"]
        )

        normalized["fault_point"] = (
                normalized["fault_point_a"].astype(str)
                + " + "
                + normalized["fault_point_b"].astype(str)
        )

        # Die aktuelle Double-Fault-Kampagne verwendet für beide
        # Fehler denselben Bitindex.
        same_bit_index = (
                normalized["bit_index_a"]
                == normalized["bit_index_b"]
        )

        if same_bit_index.all():
            normalized["bit_index"] = (
                normalized["bit_index_a"]
            )
        else:
            # Allgemeiner Fall: unterschiedliche Bits.
            normalized["bit_index"] = pd.NA
            normalized["bit_pair"] = (
                    normalized["bit_index_a"].astype(str)
                    + " / "
                    + normalized["bit_index_b"].astype(str)
            )

        return normalized, "double"

    if SINGLE_FAULT_COLUMNS.issubset(columns):
        normalized = dataframe.copy()

        normalized["campaign_type"] = "single"
        normalized["scenario"] = "SINGLE_FAULT"

        # Zusätzliche gemeinsame Double-Fault-Bezeichnungen.
        normalized["configured_faults"] = 1
        normalized["triggered_faults"] = (
            normalized["triggered"].astype(int)
        )
        normalized["internal_status"] = normalized["status"]
        normalized["output_accepted"] = (
            normalized["output_decodable"]
        )

        return normalized, "single"

    single_missing = sorted(
        SINGLE_FAULT_COLUMNS - columns
    )

    double_missing = sorted(
        DOUBLE_FAULT_COLUMNS - columns
    )

    raise ValueError(
        "Unbekanntes CSV-Format.\n"
        f"Für Single-Fault fehlen: {single_missing}\n"
        f"Für Double-Fault fehlen: {double_missing}"
    )
def classify_bit(bit_index: int) -> str:
    if 0 <= bit_index <= 51:
        return "mantissa"

    if 52 <= bit_index <= 62:
        return "exponent"

    if bit_index == 63:
        return "sign"

    return "invalid"


def require_columns(
        dataframe: pd.DataFrame,
        required_columns: set[str],
) -> None:
    missing = required_columns - set(dataframe.columns)

    if missing:
        missing_text = ", ".join(sorted(missing))
        raise ValueError(
            f"CSV enthält nicht alle benötigten Spalten: "
            f"{missing_text}"
        )


def create_fault_point_summary(
        dataframe: pd.DataFrame,
) -> pd.DataFrame:
    summary = pd.crosstab(
        dataframe["fault_point"],
        dataframe["classification"],
    )

    summary = summary.reindex(
        columns=CLASSIFICATIONS,
        fill_value=0,
    )

    summary["TOTAL"] = summary[CLASSIFICATIONS].sum(axis=1)

    summary["DETECTED"] = (
            summary["DETECTED_INTERNAL"]
            + summary["DETECTED_OUTPUT"]
    )

    # Als schädlich zählen hier erkannte schädliche Fehler
    # und nicht erkannte Silent Data Corruptions.
    summary["HARMFUL"] = (
            summary["DETECTED"]
            + summary["SDC"]
    )

    summary["HARMFUL_DETECTION_RATE_PERCENT"] = (
            100.0
            * summary["DETECTED"]
            / summary["HARMFUL"].replace(0, pd.NA)
    )

    summary["SDC_RATE_PERCENT"] = (
            100.0
            * summary["SDC"]
            / summary["TOTAL"].replace(0, pd.NA)
    )

    return summary


def create_bit_class_summary(
        dataframe: pd.DataFrame,
) -> pd.DataFrame:
    summary = pd.crosstab(
        [
            dataframe["fault_point"],
            dataframe["bit_class"],
        ],
        dataframe["classification"],
    )

    return summary.reindex(
        columns=CLASSIFICATIONS,
        fill_value=0,
    )


def create_syndrome_summary(
        dataframe: pd.DataFrame,
) -> pd.DataFrame:
    syndrome_values = dataframe["syndrome"]

    rows: list[dict[str, int | str]] = []

    for name, mask in SYNDROME_BITS.items():
        count = int(
            ((syndrome_values & mask) != 0).sum()
        )

        rows.append({
            "syndrome": name,
            "count": count,
        })

    return pd.DataFrame(rows)


def print_global_summary(
        dataframe: pd.DataFrame,
) -> None:
    counts = (
        dataframe["classification"]
        .value_counts()
        .reindex(CLASSIFICATIONS, fill_value=0)
    )

    detected = int(
        counts["DETECTED_INTERNAL"]
        + counts["DETECTED_OUTPUT"]
    )

    sdc = int(counts["SDC"])
    harmful = detected + sdc
    total = len(dataframe)

    detection_rate = (
        100.0 * detected / harmful
        if harmful > 0
        else 100.0
    )

    sdc_rate = (
        100.0 * sdc / total
        if total > 0
        else 0.0
    )

    accepted = dataframe[
        dataframe["output_accepted"]
    ]

    maximum_accepted_error = (
        accepted["absolute_error"].max()
        if not accepted.empty
        else float("nan")
    )

    print("\nGlobale Kampagnenauswertung")
    print("---------------------------")
    print(f"Gesamte Injektionen:        {total}")
    print(f"Intern erkannt:             {counts['DETECTED_INTERNAL']}")
    print(f"Am Ausgang erkannt:         {counts['DETECTED_OUTPUT']}")
    print(f"Maskiert:                   {counts['MASKED']}")
    print(f"Benigne Abweichungen:       {counts['BENIGN']}")
    print(f"Silent Data Corruptions:    {sdc}")
    print(f"Nicht ausgelöst:            {counts['NOT_TRIGGERED']}")
    print(
        "Erkennungsquote schädlicher Fehler: "
        f"{detection_rate:.6f} %"
    )
    print(f"SDC-Rate:                   {sdc_rate:.6f} %")
    print(
        "Maximal akzeptierter Fehler: "
        f"{maximum_accepted_error:.17g}"
    )


def create_plot(
        summary: pd.DataFrame,
        output_path: Path,
) -> None:
    plotted_columns = [
        "DETECTED_INTERNAL",
        "DETECTED_OUTPUT",
        "MASKED",
        "BENIGN",
        "SDC",
    ]

    axis = summary[plotted_columns].plot(
        kind="bar",
        stacked=True,
        figsize=(14, 7),
    )

    axis.set_title(
        "Fault-Injection-Klassifikation nach Fehlerpunkt"
    )
    axis.set_xlabel("Fehlerpunkt")
    axis.set_ylabel("Anzahl der Injektionen")
    axis.legend(title="Klassifikation")

    plt.xticks(rotation=45, ha="right")
    plt.tight_layout()
    plt.savefig(output_path, dpi=160)
    plt.close()


def main() -> None:


    parser = argparse.ArgumentParser(
        description=(
            "Analysiert eine SafeSinus "
            "Fault-Injection-Kampagne."
        )
    )

    parser.add_argument(
        "csv_path",
        type=Path,
        help="Pfad zur fault_campaign CSV-Datei",
    )

    parser.add_argument(
        "--output-directory",
        type=Path,
        default=Path("analysis/results"),
        help="Zielordner für Tabellen und Diagramme",
    )

    arguments = parser.parse_args()

    csv_path: Path = arguments.csv_path
    output_directory: Path = arguments.output_directory

    dataframe = cast(
    pd.DataFrame,
    pd.read_csv(
        csv_path,
        iterator=False,
        chunksize=None,
    ),
)

    dataframe, campaign_type = (
        normalize_campaign_dataframe(dataframe)
    )

    print(f"Erkanntes CSV-Format: {campaign_type}")

    dataframe["bit_index"] = pd.to_numeric(
        dataframe["bit_index"],
        errors="raise",
    ).astype("Int64")

    dataframe["syndrome"] = pd.to_numeric(
        dataframe["syndrome"],
        errors="coerce",
    ).fillna(0).astype("uint32")

    dataframe["absolute_error"] = pd.to_numeric(
        dataframe["absolute_error"],
        errors="coerce",
    )

    dataframe["relative_error"] = pd.to_numeric(
        dataframe["relative_error"],
        errors="coerce",
    )

    dataframe["output_accepted"] = (
        pd.to_numeric(
            dataframe["output_decodable"],
            errors="coerce",
        )
        .fillna(0)
        .astype(int)
        .eq(1)
    )

    dataframe["bit_class"] = dataframe["bit_index"].apply(
        lambda bit_index: (
            classify_bit(int(bit_index))
            if pd.notna(bit_index)
            else "different_bits"
        )
    )

    output_directory = arguments.output_directory
    output_directory.mkdir(
        parents=True,
        exist_ok=True,
    )

    fault_point_summary = create_fault_point_summary(
        dataframe
    )

    bit_class_summary = create_bit_class_summary(
        dataframe
    )

    syndrome_summary = create_syndrome_summary(
        dataframe
    )

    accepted_outputs = dataframe[
        dataframe["output_accepted"]
    ]

    largest_accepted_errors = (
        accepted_outputs
        .sort_values(
            "absolute_error",
            ascending=False,
        )
        .head(50)
    )

    fault_point_summary.to_csv(
        output_directory
        / "summary_by_fault_point.csv"
    )

    bit_class_summary.to_csv(
        output_directory
        / "summary_by_bit_class.csv"
    )

    syndrome_summary.to_csv(
        output_directory
        / "syndrome_counts.csv",
        index=False,
        )

    largest_accepted_errors.to_csv(
        output_directory
        / "largest_accepted_errors.csv",
        index=False,
        )

    create_plot(
        fault_point_summary,
        output_directory
        / "classifications_by_fault_point.png",
        )

    print_global_summary(dataframe)

    print("\nAuswertung pro Fehlerpunkt")
    print("--------------------------")
    print(fault_point_summary.to_string())

    print(
        f"\nErgebnisse gespeichert unter: "
        f"{output_directory.resolve()}"
    )


if __name__ == "__main__":
    main()