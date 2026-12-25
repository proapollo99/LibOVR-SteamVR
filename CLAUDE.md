# LibOVR-SteamVR

SteamVR-Add-on ohne eigene App: erkennt 64-Bit-Spiele, die LibOVR nutzen (auch über OVRPlugin.dll), und lädt den Übersetzer LibOVR → OpenVR hinein.

## Tech-Stack
- C++17, MSVC Build Tools 2022, OpenVR-Treiberschnittstelle (`extern/openvr_driver.h`)
- Übersetzer: `LibRevive64.dll` 1.64 (MIT, unverändert aus Revive, nur `Input/oculus_touch_default.json` hat zusätzlich die Menütaste; die Revive-App ist nicht nötig)

## Befehle
- Bauen: `.\build.cmd`
- Testen: `.\build.cmd test ["Pfad\OVRPlugin.dll" …]` (SteamVR muss laufen, Meta-Runtime installiert)
- Installieren: `dist\LibOVR-SteamVR-Setup.exe` (legt das Add-on nach `<Steam>\LibOVR-SteamVR` und meldet es an)
- Entfernen: Windows-Einstellungen → Apps, oder Setup mit `/entfernen`; `/still` unterdrückt Fenster (Exitcodes in `setup/setup.cpp`)

## Struktur
- `src/waechter.h` – Erkennung und Laden, ohne SteamVR testbar
- `src/driver.cpp` – SteamVR-Hülle, Einstellungen, Meta-Bibliotheken
- `src/haende.h`, `src/haende.cpp` – Handhaltung; `libovr_haende.dll` läuft im Spiel neben LibRevive und ersetzt dessen Handversatz
- `addon/libovr/` – fertiges Add-on, so wie SteamVR es lädt
- `setup/` – Ein-Datei-Setup; lädt fehlende Oculus-Software von Meta und prüft deren Signatur
- `dist/` – fertiges Setup zum Weitergeben
- `test/` – Testspiel und Tests

## Einstellungen (`steamvr.vrsettings`, Abschnitt `driver_libovr`)
- `force_translation`: auch Spiele übersetzen, die SteamVR selbst können
- `extra_folders`: Spieleordner, die sonst ausgenommen sind (Temp, native Spiele unter Program Files), mit `;` getrennt
- `hand_pitch`, `hand_yaw`, `hand_roll` (Grad), `hand_side`, `hand_up`, `hand_back` (cm): Feineinstellung der Hände, über `IVRSettings`; wirkt sofort (gemessen), links gespiegelt. Ob das Menü „LibOVR (Oculus-Spiele)“ in SteamVR erscheint, ist ungeprüft; falls nicht, im Schema `"show_without_hmd": true` ergänzen
- Übrige Änderungen über `IVRSettings` setzen (ein direkter Eintrag in der Datei ging beim SteamVR-Start verloren), wirksam nach SteamVR-Neustart.

## Geprüft am 24.12.2026 (SteamVR 2.19.7, PSVR2)
- VR-X Player mit `force_translation` und `-vrmode oculus`: Unity-Gerät „oculus“, 120 Bilder/s, 0 verworfen (Startmenü, 8 s).
- 25.12.2026: Vader Immortal Ep. 1 aus `D:\Games` (nur Oculus): Bild 120 Bilder/s, Tasten vom Nutzer bestätigt, Ton am Windows-Standardgerät. Handhaltung mit PS-VR2-Controllern vom Nutzer als gut bestätigt: Grundwerte so lassen. Ep. 2 läuft laut Nutzer ebenso gut.

## Verhalten
- Erkennung überall, nicht nur in Steam-Bibliotheken; außerhalb von Steam wird auch bei beiliegender `openvr_api.dll` übersetzt.
- Spiele mit „Als Administrator ausführen“ sind für vrserver gesperrt. Das Add-on startet dann `LibOVR-SteamVR-Setup.exe /freigeben <exe>`, das nachfragt und nur diesen Schalter entfernt.
- Ton: Vor dem Übersetzen meldet die Brille das Windows-Standardgerät, sonst landet er an ihrer Kopfhörerbuchse.
- Hände: LibRevive dreht die Rohpose pauschal um -45° ohne Verschiebung. SteamVRs Oculus-Treiber nutzt 39,4° und (∓0,7 | 3,6 | -3,8) cm (aus `driver_oculus.dll` gelesen); `haende.h` rechnet genau das zurück. Der PS-VR2-Treiber hat laut Rendermodell dieselbe Rohpose wie Touch.
- `haende.cpp` hängt an `IVRSystem_022`, Platz 16 (`ApplyTransform`). Bei neuer `LibRevive64.dll` beides prüfen.

## Regeln
- Metas Runtime nie beilegen, nur von Meta laden; Metas Bedingungen bestätigt der Nutzer selbst.
- Spiele mit Anti-Cheat nie anfassen, auch nicht mit `force_translation`.
- Nicht `LibReviveXR64.dll` nehmen: scheitert an SteamVR 2.19.7 (`xrLocateViews` vor `xrBeginSession`).
- Einfachste funktionierende Lösung; jede Änderung mit Test, Tests vor Abschluss grün.
