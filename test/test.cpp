#include "../src/waechter.h"
#include "../src/haende.h"
#include <cstdio>
#include <mutex>
using namespace libovr;
static int g_fehler = 0;
#define PRUEFE(x) do { const bool ok = (x); printf("%s  %s\n", ok ? "ok    " : "FEHLER", #x); if (!ok) ++g_fehler; } while (0)

static void Datei(const fs::path& p, const std::wstring& inhalt = L"x", size_t vorlauf = 0) {
	fs::create_directories(p.parent_path());
	std::ofstream f(p, std::ios::binary);
	f << std::string(vorlauf, 'a');
	f.write((const char*)inhalt.data(), inhalt.size() * 2);
}

static int Starte(const fs::path& exe, const std::wstring& arg = L"") {
	std::wstring zeile = L"\"" + exe.wstring() + L"\"" + (arg.empty() ? L"" : L" \"" + arg + L"\"");
	STARTUPINFOW si{ sizeof(si) }; PROCESS_INFORMATION pi{};
	fflush(stdout);
	if (!CreateProcessW(nullptr, zeile.data(), nullptr, nullptr, TRUE, 0, nullptr, nullptr, &si, &pi)) return -1;
	DWORD code = 99;
	if (WaitForSingleObject(pi.hProcess, 40000) != WAIT_OBJECT_0) TerminateProcess(pi.hProcess, 98);
	GetExitCodeProcess(pi.hProcess, &code);
	CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
	return (int)code;
}

int wmain(int argc, wchar_t** argv) {
	SetConsoleOutputCP(CP_UTF8);
	const fs::path hier = fs::absolute(argv[0]).parent_path(), ordner = argv[1], basis = hier / L"spiele äö" / L"steamapps" / L"common";
	std::error_code fe; fs::remove_all(hier / L"spiele äö", fe);
	Einstellungen e, zwang; zwang.erzwingen = true;
	const std::wstring ovr = std::wstring(L"%lsLibOVR") + L"RT%hs_%d.dll"; // geteilt, sonst gilt test.exe selbst als Spiel

	Datei(basis / L"U/U.exe"); Datei(basis / L"U/U_Data/Plugins/x86_64/OVRPlugin.dll", ovr);
	PRUEFE(Beurteile(basis / L"U\\U.exe", e) == Urteil::Uebersetzen);
	Datei(basis / L"D/D.exe"); Datei(basis / L"D/D_Data/Plugins/OVRPlugin.dll", ovr); Datei(basis / L"D/D_Data/Plugins/openvr_api.dll");
	PRUEFE(Beurteile(basis / L"D\\D.exe", e) == Urteil::KannSteamVR);
	PRUEFE(Beurteile(basis / L"D\\D.exe", zwang) == Urteil::Uebersetzen);
	Datei(basis / L"A/A.exe", ovr); Datei(basis / L"A/start_protected_game.exe");
	PRUEFE(Beurteile(basis / L"A\\A.exe", zwang) == Urteil::AntiCheat);
	Datei(basis / L"E/G/Binaries/Win64/G.exe"); Datei(basis / L"E/Engine/Binaries/ThirdParty/Oculus/OVRPlugin/1/Win64/OVRPlugin.dll", ovr);
	PRUEFE(Beurteile(basis / L"E\\G\\Binaries\\Win64\\G.exe", e) == Urteil::Uebersetzen);
	Datei(basis / L"E2/G/Binaries/Win64/G.exe", ovr); Datei(basis / L"E2/EasyAntiCheat/x");
	PRUEFE(Beurteile(basis / L"E2\\G\\Binaries\\Win64\\G.exe", e) == Urteil::AntiCheat);
	Datei(basis / L"X/X.exe"); Datei(basis / L"X/X_Data/Plugins/OVRPlugin.dll", L"nur OpenXR");
	PRUEFE(Beurteile(basis / L"X\\X.exe", e) == Urteil::KeinLibOvr);
	for (size_t v : { (size_t)(4 << 20) - 6, (size_t)(4 << 20), (size_t)(8 << 20) - 9 }) {
		Datei(basis / L"P/P.exe", ovr, v); // Muster über der Puffergrenze
		PRUEFE(Beurteile(basis / L"P\\P.exe", e) == Urteil::Uebersetzen);
	}
	PRUEFE(Beurteile(L"C:\\Windows\\System32\\notepad.exe", zwang) == Urteil::NichtZustaendig);
	// Außerhalb von Steam: wie D:/Games, auch wenn eine openvr_api.dll beiliegt.
	const fs::path frei = hier / L"spiele äö" / L"Games";
	Datei(frei / L"V/Ep1/WKND/Binaries/Win64/W.exe"); Datei(frei / L"V/Ep1/Engine/Binaries/ThirdParty/Oculus/OVRPlugin/OVRPlugin/Win64/OVRPlugin.dll", ovr);
	Datei(frei / L"V/Ep1/Engine/Binaries/ThirdParty/OpenVR/x/openvr_api.dll");
	PRUEFE(Beurteile(frei / L"V\\Ep1\\WKND\\Binaries\\Win64\\W.exe", e) == Urteil::Uebersetzen);
	Datei(frei / L"V/Ep1/Engine/Binaries/Win64/UnrealCEFSubProcess.exe");
	PRUEFE(Beurteile(frei / L"V\\Ep1\\Engine\\Binaries\\Win64\\UnrealCEFSubProcess.exe", e) == Urteil::KeinLibOvr);
	Datei(frei / L"N/N.exe", ovr);
	PRUEFE(Beurteile(frei / L"N\\N.exe", e) == Urteil::Uebersetzen);
	Datei(frei / L"AC/bin/N.exe", ovr); Datei(frei / L"AC/EasyAntiCheat/x");
	PRUEFE(Beurteile(frei / L"AC\\bin\\N.exe", zwang) == Urteil::AntiCheat);
	PRUEFE(Beurteile(fs::absolute(argv[0]), e) == Urteil::KeinLibOvr);
	Datei(frei / L"AC/Editor.exe");
	PRUEFE(Beurteile(frei / L"AC\\Editor.exe", e) == Urteil::KeinLibOvr); // kein LibOVR, also auch keine Meldung

	// Handversatz: muss Valves Weg LibOVR -> Rohpose genau aufheben, und rechts/links müssen Spiegelbilder sein.
	using namespace haende;
	for (const bool links : { true, false }) {
		const Mat eins = Mal(Mal(Schieb(links ? -0.007f : 0.007f, 0.036124f, -0.037617f), Dreh(0, 39.4f)), Versatz(links, {}));
		float fehler = 0;
		for (int i = 0; i < 3; ++i) for (int j = 0; j < 4; ++j) fehler += std::fabs(eins.m[i][j] - (i == j ? 1.f : 0.f));
		PRUEFE(fehler < 1e-5f);
	}
	const Fein f{ 10, 20, 5, 3, 2, 1 };
	const Mat ml = Versatz(true, f), mr = Versatz(false, f);
	float schief = 0;
	for (int i = 0; i < 3; ++i) for (int j = 0; j < 4; ++j) schief += std::fabs(ml.m[i][j] * ((i == 0) != (j == 0) ? -1.f : 1.f) - mr.m[i][j]);
	PRUEFE(schief < 1e-5f);
	PRUEFE(IstReviveVersatz(Dreh(0, -45)) && !IstReviveVersatz(Dreh(0, 45)));

	wchar_t kurz[MAX_PATH + 1], lang[MAX_PATH + 1];
	GetTempPathW(MAX_PATH + 1, kurz); GetLongPathNameW(kurz, lang, MAX_PATH + 1);
	const fs::path temp = fs::path(lang) / L"libovr-test äö";
	fs::remove_all(temp, fe);
	const fs::path spiel = temp / L"Echt" / L"Echt.exe"; // Temp ist ausgenommen, sonst übersetzt ein in SteamVR aktives Add-on mit
	Einstellungen nurTest; nurTest.spieleOrdner = { temp };
	fs::create_directories(spiel.parent_path()); fs::copy_file(hier / L"testspiel.exe", spiel);
	PRUEFE(Beurteile(spiel, zwang) == Urteil::NichtZustaendig);
	PRUEFE(Beurteile(spiel, nurTest) == Urteil::Uebersetzen);
	PRUEFE(Starte(spiel) == 1); // Gegenprobe: ohne Wächter lädt die Meta-Runtime
	{
		std::mutex m; std::vector<std::wstring> log;
		Waechter w(ordner, nurTest, [&](const std::wstring& t) { std::lock_guard l(m); log.push_back(t); });
		PRUEFE(Starte(spiel) == 0);
		PRUEFE(Starte(spiel) == 0); // zweiter Start aus dem Zwischenspeicher
		for (int i = 2; i < argc; ++i) PRUEFE(Starte(spiel, argv[i]) == 0);
		std::lock_guard l(m);
		int gut = 0;
		for (auto& t : log) if (t == L"Echt.exe: LibOVR-Spiel erkannt, läuft jetzt über SteamVR") ++gut;
		PRUEFE(gut == argc);
	}
	fs::remove_all(hier / L"spiele äö", fe); fs::remove_all(temp, fe);
	printf(g_fehler ? "%d Fehler\n" : "alles gruen\n", g_fehler);
	return g_fehler != 0;
}
