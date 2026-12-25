# LibOVR-SteamVR

SteamVR-Add-on, das Oculus-Spiele für den PC (LibOVR/OVRPlugin, 64 Bit) automatisch erkennt und über SteamVR laufen lässt. Die Revive-App ist dafür nicht nötig.

**[Setup herunterladen](https://github.com/proapollo99/LibOVR-SteamVR/releases/latest/download/LibOVR-SteamVR-Setup.exe)** · [Alle Versionen](https://github.com/proapollo99/LibOVR-SteamVR/releases)

## Installieren

1. SteamVR beenden.
2. `LibOVR-SteamVR-Setup.exe` starten. Fehlt die Oculus-Software, lädt das Setup sie direkt von Meta und prüft deren Signatur.
3. SteamVR starten und das Spiel wie gewohnt öffnen.

Das Setup ist nicht signiert, Windows kann deshalb beim Start warnen. Die SHA-256-Prüfsumme steht beim jeweiligen Release.

**Entfernen:** Windows-Einstellungen → Apps → „LibOVR für SteamVR“.

## Funktionen

- Erkennt Spiele unabhängig davon, in welchem Ordner sie liegen
- Gibt den Ton über das Windows-Standardgerät aus
- Tasten, Vibration und angepasste Handhaltung für PS-VR2-Controller
- Weist auf Spiele hin, die als Administrator laufen und deshalb nicht erreichbar sind

## Getestet

| Spiel | Brille | SteamVR | Ergebnis |
|---|---|---|---|
| Vader Immortal, Episode 1 | PS VR2 | 2.19.7 | läuft |
| Vader Immortal, Episode 2 | PS VR2 | 2.19.7 | läuft |

Andere Spiele und Brillen sind ungetestet. Rückmeldungen gern als [Issue](https://github.com/proapollo99/LibOVR-SteamVR/issues).

## Grenzen

- Keine 32-Bit-Spiele
- Spiele mit Anti-Cheat werden nicht verändert
- Gedacht für Spiele, die dir gehören; Spiele sind nicht enthalten

## Selbst bauen

Nötig sind Windows und die Visual Studio Build Tools 2022 (C++).

```powershell
.\build.cmd
```

Mit Tests (SteamVR muss laufen, die Oculus-Software installiert sein):

```powershell
.\build.cmd test
```

Das fertige Setup liegt danach unter `dist\`.

## So funktioniert es

Ein SteamVR-Treiber achtet auf neue Spiele. Nutzt eines LibOVR, lädt er die Übersetzungsbibliothek von [Revive](https://github.com/LibreVR/Revive) (LibOVR → OpenVR) in dessen Prozess. Die Spieldateien bleiben unverändert.

## Lizenz

[MIT](LICENSE). Die enthaltenen Teile von Revive, OpenVR und weiteren Projekten stehen unter ihren eigenen [Lizenzen](addon/libovr/LIZENZEN-Revive.txt). Metas Software ist nicht enthalten.

Dieses Projekt steht in keiner Verbindung zu Meta, Valve, Sony oder dem Revive-Projekt. Alle Marken gehören ihren Inhabern.
