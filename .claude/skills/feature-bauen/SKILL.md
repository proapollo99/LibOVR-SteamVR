---
name: feature-bauen
description: Setzt ein neues Feature in drei Schritten um – planen, coden, Tests schreiben. Nutzen, wenn eine neue Funktion gebaut werden soll.
argument-hint: "<Feature-Beschreibung>"
disable-model-invocation: true
---
Feature: $ARGUMENTS

1. **Planen:** Betroffene Dateien lesen, offene Fragen klären, kurzen Plan (max. 7 Schritte) vorlegen und auf Freigabe warten.
2. **Coden:** Plan umsetzen, kleinste sinnvolle Änderung, CLAUDE.md und `.claude/rules/` beachten.
3. **Tests schreiben:** Tests für Normalfall, Randfälle und Fehlerfall ergänzen, gesamte Testsuite ausführen, bis alles grün ist.

Abschluss: Kurzfassung der Änderungen und Testergebnis.
