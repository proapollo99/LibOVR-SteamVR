// Ein-Datei-Setup: installiert fehlende Voraussetzungen, legt das Add-on nach <Steam>\LibOVR-SteamVR und meldet es bei SteamVR an.
// Schalter: /entfernen, /freigeben <Spiel.exe>, /still (keine Fenster). Exitcodes: siehe Ergebnis.
#include <windows.h>
#include <shellapi.h>
#include <softpub.h>
#include <tlhelp32.h>
#include <urlmon.h>
#include <wintrust.h>
#include <filesystem>
#include <fstream>
#include <string>
namespace fs = std::filesystem;
using Text = std::wstring;

enum Ergebnis { Gut = 0, Fehler = 1, SteamVRLaeuft = 2, SteamFehlt = 3, MetaFehlt = 4 };

#ifndef META_DLL
#define META_DLL L"Support\\oculus-runtime\\LibOVRRT64_1.dll"
#endif
#ifndef META_URL
#define META_URL L"https://www.oculus.com/download_app/?id=1582076955407037"
#endif
static const wchar_t* const kTitel = L"LibOVR für SteamVR";
static const wchar_t* const kDeinst = L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\LibOVR-SteamVR";
static const wchar_t* const kRunOnce = L"Software\\Microsoft\\Windows\\CurrentVersion\\RunOnce";
static bool g_still = false;

static int Frage(const Text& t, UINT art) { return g_still ? IDCANCEL : MessageBoxW(nullptr, t.c_str(), kTitel, art | MB_SETFOREGROUND); }
static int Ende(int code, const Text& t) {
	if (g_still) { // ohne Fenster geht der Grund an eine umgeleitete Fehlerausgabe
		char u[2048]; DWORD n = 0;
		const int l = WideCharToMultiByte(CP_UTF8, 0, t.c_str(), (int)t.size(), u, sizeof(u), nullptr, nullptr);
		WriteFile(GetStdHandle(STD_ERROR_HANDLE), u, (DWORD)l, &n, nullptr);
	}
	Frage(t, code == Gut ? MB_ICONINFORMATION : MB_ICONERROR);
	return code;
}

static Text Reg(HKEY k, const wchar_t* pfad, const wchar_t* wert, DWORD sicht = 0) {
	wchar_t text[1024];
	DWORD bytes = sizeof(text);
	return RegGetValueW(k, pfad, wert, RRF_RT_REG_SZ | sicht, nullptr, text, &bytes) == ERROR_SUCCESS ? text : L"";
}
static bool Setze(const wchar_t* pfad, const wchar_t* wert, const Text& t) {
	return RegSetKeyValueW(HKEY_CURRENT_USER, pfad, wert, REG_SZ, t.c_str(), (DWORD)((t.size() + 1) * sizeof(wchar_t))) == ERROR_SUCCESS;
}
static bool Da(const fs::path& p) { std::error_code e; return fs::exists(p, e); }
static fs::path Selbst() { wchar_t p[32768]; return Text(p, GetModuleFileNameW(nullptr, p, 32768)); }

static bool Laeuft(const wchar_t* name, DWORD* pid = nullptr) {
	const HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
	PROCESSENTRY32W p{ sizeof(p) };
	bool ja = false;
	for (BOOL ok = Process32FirstW(s, &p); ok && !ja; ok = Process32NextW(s, &p))
		if (_wcsicmp(p.szExeFile, name) == 0) { ja = true; if (pid) *pid = p.th32ProcessID; }
	CloseHandle(s);
	return ja;
}

// Wartet auf das Ende. -1: ließ sich nicht starten.
static int Starte(const fs::path& exe, const Text& argumente, const fs::path& ordner) {
	Text zeile = L"\"" + exe.wstring() + L"\" " + argumente;
	STARTUPINFOW si{ sizeof(si) }; PROCESS_INFORMATION pi{};
	if (!CreateProcessW(exe.c_str(), zeile.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, ordner.c_str(), &si, &pi)) return -1;
	DWORD code = 1;
	WaitForSingleObject(pi.hProcess, INFINITE);
	GetExitCodeProcess(pi.hProcess, &code);
	CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
	return (int)code;
}

static bool VonMeta(const fs::path& datei, HANDLE h) {
	WINTRUST_FILE_INFO f{ sizeof(f), datei.c_str(), h, nullptr };
	WINTRUST_DATA d{ sizeof(d) };
	d.dwUIChoice = WTD_UI_NONE; d.fdwRevocationChecks = WTD_REVOKE_NONE; d.dwUnionChoice = WTD_CHOICE_FILE; d.pFile = &f; d.dwStateAction = WTD_STATEACTION_VERIFY;
	GUID art = WINTRUST_ACTION_GENERIC_VERIFY_V2;
	bool gut = WinVerifyTrust((HWND)INVALID_HANDLE_VALUE, &art, &d) == ERROR_SUCCESS;
	if (gut) {
		wchar_t firma[256] = L"";
		CRYPT_PROVIDER_DATA* p = WTHelperProvDataFromStateData(d.hWVTStateData);
		CRYPT_PROVIDER_SGNR* s = p ? WTHelperGetProvSignerFromChain(p, 0, FALSE, 0) : nullptr;
		CRYPT_PROVIDER_CERT* c = s ? WTHelperGetProvCertFromChain(s, 0) : nullptr;
		if (c) CertGetNameStringW(c->pCert, CERT_NAME_ATTR_TYPE, 0, (void*)szOID_ORGANIZATION_NAME, firma, 256);
		gut = wcscmp(firma, L"Meta Platforms, Inc.") == 0;
	}
	d.dwStateAction = WTD_STATEACTION_CLOSE;
	WinVerifyTrust((HWND)INVALID_HANDLE_VALUE, &art, &d);
	return gut;
}

static bool MetaDa() {
	const Text basis = Reg(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Oculus VR, LLC\\Oculus", L"Base", RRF_SUBKEY_WOW6432KEY);
	return !basis.empty() && Da(fs::path(basis) / META_DLL);
}

// Lädt Metas Setup und lässt es den Nutzer durchlaufen: Den Bedingungen von Meta muss er selbst zustimmen.
static Text InstalliereMeta() {
	if (!g_still && Frage(L"Die Oculus-Software von Meta fehlt noch. Sie wird jetzt direkt von Meta geladen und installiert.\n\n"
		L"Folge bitte dem Meta-Fenster und schließe es am Ende. Danach geht es hier von selbst weiter.", MB_OKCANCEL | MB_ICONINFORMATION) != IDOK) return L"Abgebrochen.";
	wchar_t temp[MAX_PATH + 1], ordner[MAX_PATH];
	if (!GetTempPathW(MAX_PATH + 1, temp) || !GetTempFileNameW(temp, L"ovr", 0, ordner)) return L"Kein Platz für temporäre Dateien.";
	DeleteFileW(ordner);
	const fs::path datei = fs::path(ordner) / L"OculusSetup.exe";
	std::error_code e;
	Text grund;
	if (!CreateDirectoryW(ordner, nullptr) || FAILED(URLDownloadToFileW(nullptr, META_URL, datei.c_str(), 0, nullptr)))
		grund = L"Die Oculus-Software ließ sich nicht laden. Bitte prüfe die Internetverbindung.";
	else {
		// Bis zum Ende offen halten, damit niemand die geprüfte Datei austauscht.
		const HANDLE h = CreateFileW(datei.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
		if (h == INVALID_HANDLE_VALUE || !VonMeta(datei, h)) grund = L"Die geladene Datei ist nicht gültig von Meta signiert und wurde nicht gestartet.";
#ifndef TEST_META
		else {
			Setze(kRunOnce, L"LibOVR-SteamVR", L"\"" + Selbst().wstring() + L"\""); // falls Meta einen Neustart verlangt
			SHELLEXECUTEINFOW s{ sizeof(s) };
			s.fMask = SEE_MASK_NOCLOSEPROCESS; s.lpFile = datei.c_str(); s.nShow = SW_SHOWNORMAL;
			if (ShellExecuteExW(&s) && s.hProcess) { WaitForSingleObject(s.hProcess, INFINITE); CloseHandle(s.hProcess); }
			while (!MetaDa() && Frage(L"Die Oculus-Software ist noch nicht fertig installiert.\n\nWenn Meta fertig ist, auf „Wiederholen“ klicken.", MB_RETRYCANCEL | MB_ICONWARNING) == IDRETRY);
			RegDeleteKeyValueW(HKEY_CURRENT_USER, kRunOnce, L"LibOVR-SteamVR");
		}
#endif
		if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
		if (grund.empty() && !MetaDa()) grund = L"Die Oculus-Software wurde nicht installiert. Bitte das Setup erneut starten.";
	}
	fs::remove_all(ordner, e);
	return grund;
}

static fs::path SteamVROrdner(const fs::path& steam) {
	const Text o = Reg(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\Steam App 250820", L"InstallLocation", RRF_SUBKEY_WOW6464KEY);
	return o.empty() ? steam / L"steamapps" / L"common" / L"SteamVR" : fs::path(o);
}
static bool SteamVRDa(const fs::path& steam) {
	DWORD da = 0, n = sizeof(da);
	RegGetValueW(HKEY_CURRENT_USER, L"Software\\Valve\\Steam\\Apps\\250820", L"Installed", RRF_RT_REG_DWORD, nullptr, &da, &n);
	return da == 1 && Da(SteamVROrdner(steam) / L"bin" / L"win64" / L"vrpathreg.exe");
}

static bool BeendeSteamVR() {
	if (!Laeuft(L"vrserver.exe")) return true;
	if (Frage(L"SteamVR läuft noch. Mit OK wird es geschlossen und die Einrichtung geht weiter.\n\nBeende vorher ein laufendes VR-Spiel.", MB_OKCANCEL | MB_ICONWARNING) != IDOK) return false;
	DWORD pid = 0;
	if (Laeuft(L"vrmonitor.exe", &pid))
		EnumWindows([](HWND w, LPARAM p) -> BOOL { DWORD id = 0; GetWindowThreadProcessId(w, &id); if (id == (DWORD)p && IsWindowVisible(w)) PostMessageW(w, WM_CLOSE, 0, 0); return TRUE; }, pid);
	for (int i = 0; i < 60 && Laeuft(L"vrserver.exe"); ++i) Sleep(500);
	return !Laeuft(L"vrserver.exe");
}

static bool Entpacke(const fs::path& ziel) {
	const HRSRC r = FindResourceW(nullptr, MAKEINTRESOURCEW(1), RT_RCDATA);
	const HGLOBAL g = r ? LoadResource(nullptr, r) : nullptr;
	if (!g) return false;
	std::error_code e;
	fs::create_directories(ziel, e);
	fs::remove_all(ziel / L"libovr", e);
	const fs::path zip = ziel / L"addon.zip";
	{
		std::ofstream f(zip, std::ios::binary);
		f.write((const char*)LockResource(g), SizeofResource(nullptr, r));
		if (!f.flush()) return false;
	}
	wchar_t sys[MAX_PATH];
	GetSystemDirectoryW(sys, MAX_PATH);
	const bool gut = Starte(fs::path(sys) / L"tar.exe", L"-xf addon.zip", ziel) == 0; // tar gehört zu Windows ab 10 1803
	fs::remove(zip, e);
	return gut && Da(ziel / L"libovr" / L"bin" / L"win64" / L"driver_libovr.dll");
}

static int Installiere(const fs::path& steam, const fs::path& ziel) {
	if (!SteamVRDa(steam)) {
		if (Frage(L"SteamVR fehlt noch. Mit OK öffnet Steam die Installation. Sobald sie fertig ist, geht es hier von selbst weiter.", MB_OKCANCEL | MB_ICONINFORMATION) != IDOK) return SteamFehlt;
		ShellExecuteW(nullptr, L"open", L"steam://install/250820", nullptr, nullptr, SW_SHOWNORMAL);
		for (int i = 0; i < 1800 && !SteamVRDa(steam); ++i) Sleep(2000); // höchstens eine Stunde
		if (!SteamVRDa(steam)) return Ende(SteamFehlt, L"SteamVR wurde nicht installiert. Bitte das Setup danach erneut starten.");
	}
	if (!MetaDa())
		if (const Text grund = InstalliereMeta(); !grund.empty()) return Ende(MetaFehlt, grund);
	if (!BeendeSteamVR()) return Ende(SteamVRLaeuft, L"SteamVR läuft noch. Bitte beenden und das Setup erneut starten.");

	if (!Entpacke(ziel)) return Ende(Fehler, L"Die Dateien ließen sich nicht nach\n" + ziel.wstring() + L"\nschreiben.");
	const fs::path werkzeug = SteamVROrdner(steam) / L"bin" / L"win64" / L"vrpathreg.exe";
	Starte(werkzeug, L"removedriverswithname libovr", ziel); // ältere Anmeldung, auch aus einem anderen Ordner
	if (Starte(werkzeug, L"adddriver \"" + (ziel / L"libovr").wstring() + L"\"", ziel) != 0 || Starte(werkzeug, L"finddriver libovr", ziel) != 0)
		return Ende(Fehler, L"SteamVR hat das Add-on nicht angenommen. Bitte SteamVR einmal starten, beenden und das Setup wiederholen.");

	const fs::path kopie = ziel / L"LibOVR-SteamVR-Setup.exe";
	std::error_code e;
	if (!fs::equivalent(Selbst(), kopie, e)) fs::copy_file(Selbst(), kopie, fs::copy_options::overwrite_existing, e);
	if (!Da(kopie) || !Setze(kDeinst, L"DisplayName", kTitel) || !Setze(kDeinst, L"DisplayVersion", L"1.0")
		|| !Setze(kDeinst, L"InstallLocation", ziel.wstring()) || !Setze(kDeinst, L"UninstallString", L"\"" + kopie.wstring() + L"\" /entfernen"))
		return Ende(Fehler, L"Das Add-on ist eingerichtet, aber der Eintrag zum Deinstallieren fehlt.");

	if (Frage(L"Fertig. Oculus-Spiele laufen jetzt über SteamVR.\n\nStarte immer zuerst SteamVR, dann das Spiel.\n\nSteamVR jetzt starten?", MB_YESNO | MB_ICONINFORMATION) == IDYES)
		ShellExecuteW(nullptr, L"open", L"steam://rungameid/250820", nullptr, nullptr, SW_SHOWNORMAL);
	return Gut;
}

static int Entferne(const fs::path& steam, const fs::path& ziel) {
	if (Frage(L"LibOVR für SteamVR entfernen?\n\nSteamVR und die Oculus-Software bleiben installiert.", MB_OKCANCEL | MB_ICONQUESTION) != IDOK && !g_still) return Fehler;
	if (!BeendeSteamVR()) return Ende(SteamVRLaeuft, L"SteamVR läuft noch. Bitte beenden und erneut versuchen.");
	const fs::path werkzeug = SteamVROrdner(steam) / L"bin" / L"win64" / L"vrpathreg.exe";
	if (Da(werkzeug)) Starte(werkzeug, L"removedriver \"" + (ziel / L"libovr").wstring() + L"\"", steam);
	std::error_code e;
	fs::remove_all(ziel / L"libovr", e);
	if (Da(ziel / L"libovr")) return Ende(Fehler, L"Einige Dateien sind noch in Benutzung. Bitte den PC neu starten und erneut versuchen.");
	RegDeleteTreeW(HKEY_CURRENT_USER, kDeinst);
	Ende(Gut, L"LibOVR für SteamVR ist entfernt.");

	// Die laufende EXE kann sich nicht selbst löschen. rmdir ohne /s entfernt nur einen leeren Ordner.
	const fs::path kopie = ziel / L"LibOVR-SteamVR-Setup.exe";
	wchar_t sys[MAX_PATH];
	GetSystemDirectoryW(sys, MAX_PATH);
	const fs::path cmd = fs::path(sys) / L"cmd.exe";
	Text zeile = L"\"" + cmd.wstring() + L"\" /d /s /c \"ping -n 3 127.0.0.1 >nul & del \"" + kopie.wstring() + L"\" & rmdir \"" + ziel.wstring() + L"\"\"";
	STARTUPINFOW si{ sizeof(si) }; PROCESS_INFORMATION pi{};
	if (CreateProcessW(cmd.c_str(), zeile.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, sys, &si, &pi)) { CloseHandle(pi.hThread); CloseHandle(pi.hProcess); }
	return Gut;
}

// Ein Spiel mit "Als Administrator ausführen" ist für SteamVR und das Add-on gesperrt. Entfernt nur diesen einen Schalter.
static int GibFrei(const Text& exe) {
	const wchar_t* const ort = L"Software\\Microsoft\\Windows NT\\CurrentVersion\\AppCompatFlags\\Layers";
	Text rest, wort;
	bool da = false;
	for (const wchar_t c : Reg(HKEY_CURRENT_USER, ort, exe.c_str()) + L" ") {
		if (c != L' ') { wort += c; continue; }
		if (_wcsicmp(wort.c_str(), L"RUNASADMIN") == 0) da = true;
		else if (!wort.empty()) rest += (rest.empty() ? L"" : L" ") + wort;
		wort.clear();
	}
	if (!da) return Gut; // anders gestartet, hier gibt es nichts umzustellen
	if (!g_still && Frage(fs::path(exe).filename().wstring() + L" ist auf „Als Administrator ausführen“ gestellt. So kommt kein Bild in die Brille.\n\n"
		L"Diese Einstellung für das Spiel entfernen? Danach das Spiel bitte neu starten.\n\n" + exe, MB_YESNO | MB_ICONQUESTION) != IDYES) return Fehler;
	if (rest.empty() || rest == L"~" ? RegDeleteKeyValueW(HKEY_CURRENT_USER, ort, exe.c_str()) == ERROR_SUCCESS : Setze(ort, exe.c_str(), rest)) return Gut;
	return Ende(Fehler, L"Die Einstellung ließ sich nicht ändern.");
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
	SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32); // nichts aus dem Download-Ordner nachladen
	bool entfernen = false;
	for (int i = 1; i < __argc; ++i) {
		if (_wcsicmp(__wargv[i], L"/still") == 0) g_still = true;
		if (_wcsicmp(__wargv[i], L"/entfernen") == 0) entfernen = true;
	}
	if (__argc >= 3 && _wcsicmp(__wargv[1], L"/freigeben") == 0) return GibFrei(__wargv[2]);
	fs::path steam = Reg(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"SteamPath");
	if (steam.empty() || !Da(steam / L"steam.exe")) return Ende(SteamFehlt, L"Steam ist nicht installiert. Bitte zuerst Steam einrichten: https://store.steampowered.com/about/");
	steam.make_preferred();
	const fs::path ziel = steam / L"LibOVR-SteamVR";
	return entfernen ? Entferne(steam, ziel) : Installiere(steam, ziel);
}
