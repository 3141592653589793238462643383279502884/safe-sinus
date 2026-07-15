SafeSinus
=========

Experimentelle, fehlertolerante Sinusberechnung in C17

--------------------
1. Ziel des Projekts
--------------------

SafeSinus untersucht, wie sich Fehler in einer Gleitkommaberechnung erkennen
lassen. Im Mittelpunkt steht die Berechnung von sin(x) für einen begrenzten
Eingabebereich.

Das Projekt ist ein Forschungs- und Lernprojekt. Es ist keine zertifizierte
Safety-Bibliothek und liefert keinen allgemeinen Nachweis, dass alle denkbaren
Hardware-, Compiler- oder Softwarefehler erkannt werden.

SafeSinus kombiniert mehrere Schutzebenen:

1. Inverted-Bit-Codewort für Ein- und Ausgabe.
2. Zwei getrennte Eingabedecodierungen.
3. Rückbindung beider lokalen Eingaben an das ursprüngliche Codewort.
4. Bibliotheksberechnung und feste Polynomapproximation.
5. Vergleich von Sinus und Kosinus zwischen beiden Pfaden.
6. Doppelwinkeltheorem.
7. Identität sin(x)^2 + cos(x)^2 = 1.
8. Endlichkeits- und Bereichsprüfungen.
9. Getrennte geschützte Ausgaben.
10. Rückbindung der Ausgabecodewörter an die geprüften Rechenwerte.
11. Verbraucherprüfung beider Codewörter und beider Ergebnisse.
12. Systematische Single- und gezielte Double-Fault-Kampagnen.

--------------------------
2. Gültiger Eingabebereich
--------------------------

Die aktuelle Implementierung akzeptiert Eingaben im Bereich

    -pi/8 <= x <= pi/8

also ungefähr

    -0.392699081698724 <= x <= 0.392699081698724

Für diesen Bereich gilt

    |sin(x)| <= sin(pi/8)
             ~= 0.382683432365090

Der eingeschränkte Bereich ermöglicht eine sehr genaue feste
Polynomapproximation und eine zusätzliche Ausgabebereichsprüfung.


3. Sicherheitskonzept
---------------------

3.1 Geschützte Eingabe mit Inverted Bits

Ein double-Wert wird nicht nur als 64-Bit-Muster gespeichert. Zusätzlich wird
das bitweise invertierte Muster gespeichert:

    bits
    inverse_bits = ~bits

Beim Decodieren wird geprüft, ob beide Muster zueinander passen. Ein einzelner
Bitfehler in einem der beiden Codewortteile wird dadurch erkannt.

Die geschützte Darstellung schützt den gespeicherten oder übertragenen Wert.
Sie beweist jedoch nicht automatisch, dass der decodierte Wert während einer
anschließenden Berechnung unverändert geblieben ist.


3.2 Doppelter Berechnungsweg

Die Sinusberechnung verwendet zwei getrennte Pfade:

Pfad A:
    sin(x) und cos(x) aus der mathematischen Standardbibliothek.

Pfad B:
    feste Polynomapproximationen für sin(x) und cos(x).

Außerdem wird die geschützte Eingabe getrennt für beide Pfade decodiert:

    x_library
    x_checker

Ein Fehler muss dadurch mehrere voneinander getrennte Berechnungen konsistent
verändern, um unentdeckt zu bleiben.

Die Pfade sind nicht vollständig hardwareunabhängig. Sie laufen im aktuellen
Projekt auf demselben Prozessor und können gemeinsame Compiler-, Register- oder
Hardwareursachen besitzen. Die Trennung ist deshalb eine Softwarediversität,
aber keine vollständige physische Redundanz.


3.3 Zusätzliche Eingaberückprüfung

Nach den beiden getrennten Decodierungen werden x_library und x_checker erneut
mit dem ursprünglichen geschützten Eingabecodewort verglichen.

Vereinfacht:

    decode(input) -> x_library
    decode(input) -> x_checker

    protected_double_matches(input, x_library)
    protected_double_matches(input, x_checker)

Diese Prüfung bindet beide lokalen Rechenwerte wieder an die ursprüngliche
Eingabe. Sie erkennt beispielsweise einen Bitfehler, der erst nach einer
erfolgreichen Decodierung in einem lokalen double-Wert auftritt.

Dies ist die erste zusätzliche Übergangsprüfung außerhalb der eigentlichen
mathematischen Identitäten.


3.4 Taylor-/Polynomprüfung

Der Bibliothekswert wird mit einer festen Polynomapproximation verglichen.

Für den Sinus wird eine ungerade Näherung der Form

    sin(x) ~= x - x^3/3! + x^5/5! - ...

verwendet.

Für den Kosinus wird entsprechend eine gerade Näherung verwendet:

    cos(x) ~= 1 - x^2/2! + x^4/4! - ...

Die Polynome werden in Horner-Form ausgewertet. Dadurch werden weniger
Multiplikationen benötigt und unnötige Rundungsschritte vermieden.

Geprüft werden sowohl

    sin_library  gegen sin_polynomial

als auch

    cos_library  gegen cos_polynomial.

Die Prüfung verwendet eine Kombination aus absoluter und relativer Toleranz:

    |a - b| <= absolute_tolerance
               + relative_tolerance * max(|a|, |b|)

Die absolute Toleranz ist besonders in der Nähe von null wichtig. Die relative
Toleranz berücksichtigt die Größenordnung der verglichenen Werte.


3.5 Doppelwinkeltheorem

Zusätzlich wird die Identität

    sin(2x) = 2 * sin(x) * cos(x)

geprüft.

Die linke Seite wird über eine eigene Polynomapproximation für sin(2x)
bestimmt. Die rechte Seite verwendet die Bibliothekswerte aus dem primären
Pfad.

Dadurch werden nicht nur zwei Sinuswerte verglichen. Es wird außerdem eine
strukturelle Beziehung zwischen Sinus und Kosinus geprüft.

Ein Fehler in sin(x), cos(x), 2x oder sin(2x) kann diese Beziehung verletzen
und dadurch erkannt werden.


3.6 Identitätsprüfung

Die trigonometrische Identität

    sin(x)^2 + cos(x)^2 = 1

liefert eine weitere unabhängige Konsistenzbedingung.

Sie prüft, ob die gemeinsam berechneten Sinus- und Kosinuswerte weiterhin auf
dem Einheitskreis liegen.

Diese Prüfung kann Fehler erkennen, die einen einzelnen Wert verändern, ohne
dass sofort ein nichtendlicher Wert entsteht. Sie ist allerdings nicht gegen
alle gemeinsamen oder korrelierten Veränderungen empfindlich.


3.7 Endlichkeits- und Bereichsprüfungen

Zwischenergebnisse werden mit isfinite geprüft. Dadurch werden NaN sowie
positive und negative Unendlichkeit abgelehnt.

Zusätzlich werden Eingabe und Ausgabe auf ihren erlaubten Bereich geprüft:

    |x| <= pi/8
    |sin(x)| <= sin(pi/8) + Toleranz

Die Ausgabebereichsprüfung ist besonders wirksam gegen Bitfehler im
Exponentenfeld eines IEEE-754-double, die andernfalls extrem große, aber
formal endliche Werte erzeugen könnten.


3.8 Geschützte Ausgabe

Der primäre Bibliothekswert und der Checkerwert werden getrennt als
protected_double_t codiert:

    primary_value
    checker_value

Beide Ausgaben besitzen jeweils ihr eigenes Bitmuster und das dazugehörige
invertierte Bitmuster.


3.9 Zusätzliche Ausgaberückprüfung

Direkt nach der Codierung wird jedes erzeugte Codewort gegen den zuvor
geprüften Rechenwert zurückgeprüft:

    protected_double_matches(primary_value, sin_library)
    protected_double_matches(checker_value, sin_polynomial)

Diese Prüfung erkennt Fehler, die nach den mathematischen Prüfungen, aber vor
oder während der Ausgabecodierung auftreten.

Sie verhindert insbesondere, dass zwei identisch beschädigte Rohwerte
anschließend korrekt codiert werden und sich beim späteren Vergleich
gegenseitig bestätigen.

Dies ist die zweite zusätzliche Übergangsprüfung außerhalb der eigentlichen
mathematischen Identitäten.


3.10 Verbraucherprüfung

Die Funktion safe_sin_result_decode() prüft die zurückgegebene Struktur aus
Sicht des Verbrauchers.

Der Ablauf ist:

1. Interner Status muss SAFE_SIN_OK sein.
2. Primäres Codewort wird geprüft und decodiert.
3. Checker-Codewort wird geprüft und decodiert.
4. Beide Werte müssen endlich sein.
5. Beide Werte müssen im zulässigen Ausgabebereich liegen.
6. Primär- und Checkerwert müssen innerhalb der Toleranz übereinstimmen.
7. Erst danach wird der primäre Wert als Nutzwert ausgegeben.

Damit werden Fehler unterschieden, die bereits intern erkannt werden, und
Fehler, die erst nach der internen Berechnung im gespeicherten Ausgabecodewort
auftreten.


4. Fehlerstatus und Syndrom
---------------------------

safe_sin() liefert nicht nur einen Wert, sondern zusätzlich:

- einen internen Status,
- ein Syndrom mit gesetzten Prüfungsbits,
- ein primäres geschütztes Codewort,
- ein geschütztes Checker-Codewort.

Das Syndrom zeigt, welche Prüfung fehlgeschlagen ist. Mehrere Syndrombits
können gleichzeitig gesetzt sein.

Beispiele:

    SYNDROME_INPUT
    SYNDROME_NONFINITE
    SYNDROME_POLYNOMIAL
    SYNDROME_DOUBLE_ANGLE
    SYNDROME_IDENTITY
    SYNDROME_OUTPUT_ENCODING

Der Status gibt eine zusammengefasste Hauptursache zurück. Das Syndrom enthält
die detailliertere Information.


5. Tests
--------

5.1 Unit- und Integrationstests

Die normalen Tests prüfen unter anderem:

- Erzeugung und Decodierung von protected_double_t,
- Erkennung beschädigter bits oder inverse_bits,
- Genauigkeit der festen Sinus- und Kosinuspolynome,
- gültige und ungültige Eingabebereiche,
- Verhalten von safe_sin(),
- Verhalten von safe_sin_result_decode(),
- korrekte Aktivierung der Fault-Injection-Punkte,
- erwartete interne oder externe Fehlererkennung.

Diese Tests prüfen konkrete Anforderungen mit bekannten Eingaben und
erwarteten Ergebnissen.


5.2 Single-Fault-Kampagne

In der Single-Fault-Kampagne wird pro Testlauf genau ein Bit an genau einem
instrumentierten Fehlerpunkt gekippt.

Grundprinzip:

    Originalwert XOR (1ULL << bit_index)

Für jeden untersuchten Fehlerpunkt werden alle 64 Bitpositionen eines
double- oder uint64_t-Wertes getestet.

Das ist wichtig, weil die Bitpositionen eines IEEE-754-double unterschiedliche
Bedeutungen besitzen:

    Bit 63       Vorzeichen
    Bits 52-62   Exponent
    Bits 0-51    Mantisse/Fraction

Ein Mantissenbit erzeugt häufig eine kleine numerische Änderung. Ein
Exponentenbit kann den Wert um viele Größenordnungen verändern. Ein
Vorzeichenbit kann das Vorzeichen vollständig umkehren.

Die Kampagne wird für viele Eingabewerte im gesamten zulässigen Bereich
wiederholt. Dadurch werden sowohl Werte nahe null als auch Werte nahe den
Bereichsgrenzen untersucht.


5.3 Double-Fault-Kampagne

In der Double-Fault-Kampagne werden pro Testlauf zwei Fehlerpläne aktiviert.
Es werden also zwei Bitfehler innerhalb derselben Berechnung injiziert.

Die aktuelle Kampagne untersucht gezielt korrelierte Szenarien:

SAME_INPUT_BIT
    Dasselbe Bit wird in x_library und x_checker gekippt.

SAME_OUTPUT_BIT_BEFORE_PROTECT
    Dasselbe Bit wird im primären und im Checkerwert unmittelbar vor der
    Ausgabecodierung gekippt.

SAME_SIN_RESULT_BIT
    Dasselbe Bit wird im Bibliotheks-Sinus und im Polynom-Sinus gekippt.

In diesen Szenarien wird für beide Fehler derselbe Bitindex verwendet. Das ist
absichtlich strenger als zwei zufällige, unabhängige Fehler: Zwei gleiche
Veränderungen können Vergleichsprüfungen umgehen, weil beide Pfade weiterhin
denselben falschen Wert liefern.

Die Double-Fault-Kampagne wurde daher besonders auf mögliche Common-Mode- oder
Common-Cause-artige Fehler ausgerichtet.


5.4 Klassifikation der Ergebnisse

Jeder Fault-Injection-Lauf wird einer Klasse zugeordnet:

DETECTED_INTERNAL
    safe_sin() hat den Fehler bereits intern erkannt.

DETECTED_OUTPUT
    Die interne Berechnung war formal erfolgreich, aber
    safe_sin_result_decode() hat das Ausgabecodewort oder die Inkonsistenz
    erkannt.

MASKED
    Der Fehler wurde injiziert, hat aber das ausgegebene Bitmuster nicht
    verändert.

BENIGN
    Der ausgegebene Wert unterscheidet sich, bleibt aber innerhalb der
    festgelegten numerischen Akzeptanzgrenze.

SDC
    Silent Data Corruption: Ein unzulässig falscher Wert wurde akzeptiert.

NOT_TRIGGERED
    Der konfigurierte Fehlerpunkt wurde in diesem Lauf nicht erreicht.

PARTIALLY_TRIGGERED
    Bei einer Mehrfachfehlerkampagne wurde nur ein Teil der konfigurierten
    Fehler ausgelöst.



6. CSV-Ausgabe und Analyse
--------------------------

Die Fault-Kampagnen schreiben pro Lauf eine CSV-Zeile mit unter anderem:

- Eingabewert,
- Fehlerpunkt,
- Bitindex,
- internem Status,
- Ausgangsstatus,
- Syndrom,
- absolutem und relativem Fehler,
- Klassifikation.

Die Double-Fault-CSV enthält zusätzlich beide Fehlerpunkte, beide Bitindizes,
die Zahl der konfigurierten Fehler und die Zahl der tatsächlich ausgelösten
Fehler.

Das Python-Skript analysis/analyze_results.py erkennt Single- und
Double-Fault-Dateien und normalisiert beide Formate auf gemeinsame interne
Spalten.


7. Interpretation der Ergebnisse
---------------------------------

Ein Ergebnis mit null SDCs bedeutet:

    In den getesteten Eingaben, instrumentierten Fehlerpunkten,
    Bitpositionen und Fehlerszenarien wurde keine unzulässig falsche
    Ausgabe akzeptiert.

Es bedeutet nicht:

    Alle denkbaren Fehler in jeder Hardware-, Compiler- und
    Laufzeitumgebung werden garantiert erkannt.

Die Aussagekraft hängt von folgenden Punkten ab:

- Auswahl der Instrumentierungspunkte,
- Auswahl der Eingabewerte,
- untersuchte Bitpositionen,
- Einzel- oder Mehrfachfehlermodell,
- Compiler und Optimierungsoptionen,
- verwendete Hardware,
- gewählte Toleranzen.


8. Aktueller technischer Rahmen
--------------------------------

Sprache:
    C17

Buildsystem:
    CMake und Ninja

Tests:
    CTest

Gleitkomma:
    IEEE-754-double

Wichtige Compileroption:
    -ffp-contract=off

Die deaktivierte FMA-Kontraktion reduziert unerwartete Unterschiede zwischen
vorgesehenen Rechenpfaden und macht die numerischen Tests reproduzierbarer.


