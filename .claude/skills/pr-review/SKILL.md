---
name: pr-review
description: Prüft den aktuellen Diff oder Pull Request anhand der Projekt-Checkliste auf Korrektheit und Sicherheit. Nutzen, wenn Code vor einem Commit oder Merge geprüft werden soll.
argument-hint: "[Branch oder PR-Nummer]"
---
Prüfe die Änderungen ($ARGUMENTS, sonst `git diff` gegen den Hauptbranch) Punkt für Punkt:

1. **Korrektheit:** Erfüllt der Code die Anforderung? Randfälle, Null-/Leerwerte, Fehlerpfade.
2. **Tests:** Gibt es Tests für neues Verhalten? Laufen alle Tests grün?
3. **Sicherheit:** Injection (SQL, Shell, XSS), fehlende Auth-/Rechteprüfung, Geheimnisse im Code, unsichere Abhängigkeiten.
4. **Regeln:** Hält sich der Code an CLAUDE.md und die passenden `.claude/rules/`?
5. **Einfachheit:** Unnötige Abstraktionen, toter Code, Duplikate.

Ausgabe: Tabelle mit Datei:Zeile, Schweregrad (kritisch/mittel/gering), Befund, Vorschlag. Nur belegte Befunde melden.
