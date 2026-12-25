// Erkennt LibOVR-Spiele und lädt den Übersetzer hinein. Ohne SteamVR-Abhängigkeit, damit testbar.
#pragma once
#include <windows.h>
#include <psapi.h>
#include <tlhelp32.h>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <thread>
#include <vector>

namespace libovr {
namespace fs = std::filesystem;

enum class Urteil { NichtZustaendig, KeinLibOvr, AntiCheat, KannSteamVR, Uebersetzen };

struct Einstellungen {
	bool erzwingen = false;               // auch Spiele übersetzen, die SteamVR selbst können
	std::vector<fs::path> spieleOrdner;   // hier wird auch geprüft, was sonst ausgenommen ist
};

inline std::wstring Klein(std::wstring s) {
	if (!s.empty()) CharLowerBuffW(s.data(), (DWORD)s.size());
	return s;
}

inline bool Existiert(const fs::path& p) { std::error_code e; return fs::exists(p, e); }

// Jeder LibOVR-Client bildet den Namen der Runtime aus dieser UTF-16-Zeichenkette (OVR_CAPIShim).
inline bool EnthaeltLibOvr(const fs::path& datei) {
	// Zur Laufzeit gebildet, damit dieses Programm sich nicht selbst als LibOVR-Spiel erkennt.
	std::string muster;
	for (const char c : std::string("LibOVRRT")) muster += { c, '\0' };
	const std::boyer_moore_horspool_searcher suche(muster.begin(), muster.end());
	std::ifstream f(datei, std::ios::binary);
	std::vector<char> puffer(4 << 20);
	size_t rest = 0;
	while (f) {
		f.read(puffer.data() + rest, puffer.size() - rest);
		const size_t n = rest + (size_t)f.gcount();
		if (std::search(puffer.begin(), puffer.begin() + n, suche) != puffer.begin() + n) return true;
		rest = std::min(n, muster.size() - 1);
		std::copy(puffer.begin() + (n - rest), puffer.begin() + n, puffer.begin());
	}
	return false;
}

struct Ort {
	fs::path wurzel;          // bis hier oben wird nach Engine und Anti-Cheat gesucht, leer = nicht zuständig
	bool steam = false;       // Steam-Fassungen können meist selbst SteamVR
	bool exeLesen = true;
};

inline bool Unter(const std::wstring& pfad, std::wstring ordner) {
	if (ordner.empty()) return false;
	if (ordner.back() != L'\\') ordner += L'\\';
	return pfad.compare(0, ordner.size(), Klein(ordner)) == 0;
}

inline Ort FindeOrt(const fs::path& exe, const Einstellungen& e) {
	const std::wstring voll = Klein(exe.wstring()), steam = L"\\steamapps\\common\\";
	Ort ort;
	if (const size_t i = voll.find(steam); i != std::wstring::npos) {
		ort.steam = true;
		ort.wurzel = exe.wstring().substr(0, voll.find(L'\\', i + steam.size()));
		return ort;
	}
	bool gewaehlt = false;
	fs::path grenze; // in "Program Files" liegt ein EasyAntiCheat-Ordner, der zu keinem Spiel gehört
	for (const auto& ordner : e.spieleOrdner) gewaehlt = gewaehlt || Unter(voll, ordner.wstring());
	if (!gewaehlt) {
		wchar_t p[MAX_PATH + 1] = L"";
		if (GetWindowsDirectoryW(p, MAX_PATH) && Unter(voll, p)) return ort;
		if (wchar_t lang[MAX_PATH + 1]; GetTempPathW(MAX_PATH + 1, p) && GetLongPathNameW(p, lang, MAX_PATH + 1) && Unter(voll, lang)) return ort;
		// Dort liegen vor allem normale Programme, also nicht jede EXE durchlesen.
		for (const wchar_t* v : { L"ProgramW6432", L"ProgramFiles(x86)" })
			if (const DWORD n = GetEnvironmentVariableW(v, p, MAX_PATH); n && n < MAX_PATH && Unter(voll, p)) { ort.exeLesen = false; grenze = p; }
	}
	// Unreal: <Spiel>\<Projekt>\Binaries\Win64\x.exe, also höchstens drei Ebenen hoch, nie bis zum Laufwerk.
	ort.wurzel = exe.parent_path();
	for (int i = 0; i < 3 && !Existiert(ort.wurzel / L"Engine"); ++i) {
		const fs::path hoeher = ort.wurzel.parent_path();
		if (hoeher == hoeher.root_path() || Klein(hoeher.wstring()) == Klein(grenze.wstring())) break;
		ort.wurzel = hoeher;
	}
	return ort;
}

inline Urteil Beurteile(const fs::path& exe, const Einstellungen& e) {
	const Ort platz = FindeOrt(exe, e);
	const fs::path& wurzel = platz.wurzel;
	if (wurzel.empty()) return Urteil::NichtZustaendig;
	if (Klein(exe.wstring()).find(L"\\engine\\binaries\\") != std::wstring::npos) return Urteil::KeinLibOvr; // Unreals Hilfsprogramme

	// Unity legt Plugins neben die Daten, Unreal unter Engine\Binaries\ThirdParty.
	const fs::path daten = exe.parent_path() / (exe.stem().wstring() + L"_Data") / L"Plugins";
	const std::vector<fs::path> orte = { exe.parent_path(), daten, daten / L"x86_64", daten / L"x86" };
	bool plugin = false, steamvr = false, antiCheat = false;
	for (const auto& ort : orte) {
		plugin = plugin || EnthaeltLibOvr(ort / L"OVRPlugin.dll");
		steamvr = steamvr || Existiert(ort / L"openvr_api.dll");
	}

	fs::path ordner = exe.parent_path();
	for (;;) {
		for (const wchar_t* n : { L"EasyAntiCheat", L"EasyAntiCheat_EOS", L"BattlEye", L"start_protected_game.exe" })
			antiCheat = antiCheat || Existiert(ordner / n);
		const fs::path dritt = ordner / L"Engine" / L"Binaries" / L"ThirdParty";
		steamvr = steamvr || Existiert(dritt / L"OpenVR");
		std::error_code fehler;
		for (fs::recursive_directory_iterator it(dritt / L"Oculus", fs::directory_options::skip_permission_denied, fehler), ende;
			!plugin && !fehler && it != ende; it.increment(fehler))
			plugin = Klein(it->path().filename().wstring()) == L"ovrplugin.dll" && EnthaeltLibOvr(it->path());
		if (Klein(ordner.wstring()) == Klein(wurzel.wstring()) || ordner == ordner.parent_path()) break;
		ordner = ordner.parent_path();
	}

	if (!plugin && !(platz.exeLesen && EnthaeltLibOvr(exe))) return Urteil::KeinLibOvr;
	if (antiCheat) return Urteil::AntiCheat;
	return steamvr && platz.steam && !e.erzwingen ? Urteil::KannSteamVR : Urteil::Uebersetzen;
}

struct Handle {
	HANDLE h;
	explicit Handle(HANDLE x) : h(x == INVALID_HANDLE_VALUE ? nullptr : x) {}
	~Handle() { if (h) CloseHandle(h); }
	Handle(const Handle&) = delete;
	Handle& operator=(const Handle&) = delete;
	operator HANDLE() const { return h; }
};

inline std::map<std::wstring, BYTE*> Module(DWORD pid) {
	std::map<std::wstring, BYTE*> module;
	HANDLE roh;
	int versuche = 0;
	do roh = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, pid);
	while (roh == INVALID_HANDLE_VALUE && GetLastError() == ERROR_BAD_LENGTH && ++versuche < 20);
	Handle schnappschuss(roh);
	MODULEENTRY32W m{ sizeof(m) };
	if (schnappschuss && Module32FirstW(schnappschuss, &m))
		do module[Klein(m.szModule)] = m.modBaseAddr; while (Module32NextW(schnappschuss, &m));
	return module;
}

inline bool FernAufruf(HANDLE p, void* funktion, const std::wstring& text) {
	const SIZE_T bytes = (text.size() + 1) * sizeof(wchar_t);
	void* fern = VirtualAllocEx(p, nullptr, bytes, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
	if (!fern) return false;
	Handle t(WriteProcessMemory(p, fern, text.c_str(), bytes, nullptr)
		? CreateRemoteThread(p, nullptr, 0, (LPTHREAD_START_ROUTINE)funktion, fern, 0, nullptr) : nullptr);
	if (t && WaitForSingleObject(t, 10000) != WAIT_OBJECT_0) return false; // Speicher bleibt, der Thread liest ihn evtl. noch
	VirtualFreeEx(p, fern, 0, MEM_RELEASE);
	return t != nullptr;
}

static const wchar_t* const kKeinZugriff = L"kein Zugriff (läuft das Spiel als Administrator?)";

// ordner enthält LibRevive64.dll, openvr_api64.dll, libovr_haende.dll und Input. Leerer Rückgabewert = geladen, sonst der Grund.
inline std::wstring LadeUebersetzer(DWORD pid, const fs::path& ordner) {
	Handle p(OpenProcess(PROCESS_CREATE_THREAD | PROCESS_QUERY_INFORMATION | PROCESS_VM_OPERATION | PROCESS_VM_WRITE | PROCESS_VM_READ, FALSE, pid));
	if (!p) return kKeinZugriff;

	// shortcut: nur 64-Bit-Spiele, für 32 Bit braucht es einen 32-Bit-Hilfsprozess
	USHORT gast = 0, wirt = 0;
	if (!IsWow64Process2(p, &gast, &wirt) || gast != IMAGE_FILE_MACHINE_UNKNOWN) return L"32-Bit-Spiel wird nicht unterstützt";

	auto module = Module(pid);
	if (module.count(L"librevive64.dll") || module.count(L"librevivexr64.dll")) return L"Übersetzer ist schon geladen";
	if (module.count(L"libovrrt64_1.dll")) return L"zu spät, die Oculus-Runtime ist schon geladen – Spiel neu starten";

	// Der Übersetzer findet seine Controller-Belegung sonst nur über eine installierte Revive-App.
	void* laden = (void*)LoadLibraryW;
	const HMODULE crt = LoadLibraryW(L"ucrtbase.dll");
	const auto putenv = crt ? (BYTE*)GetProcAddress(crt, "_wputenv") : nullptr;
	if (!putenv || !FernAufruf(p, laden, L"ucrtbase.dll")) return L"C-Laufzeit im Spiel fehlt";
	module = Module(pid);
	const auto fern = module.find(L"ucrtbase.dll");
	if (fern == module.end()) return L"C-Laufzeit im Spiel fehlt";
	if (!FernAufruf(p, fern->second + (putenv - (BYTE*)crt), L"REVIVE_ACTION_MANIFEST=" + (ordner / L"Input" / L"action_manifest.json").wstring()))
		return L"Controller-Belegung ließ sich nicht setzen";

	for (const wchar_t* dll : { L"openvr_api64.dll", L"LibRevive64.dll", L"libovr_haende.dll" })
		if (!FernAufruf(p, laden, (ordner / dll).wstring())) return std::wstring(dll) + L" ließ sich nicht laden";
	return Module(pid).count(L"librevive64.dll") ? L"" : L"LibRevive64.dll ließ sich nicht laden";
}

class Waechter {
public:
	using Melder = std::function<void(const std::wstring&)>;

	Waechter(fs::path ordner, Einstellungen e, Melder melde, std::function<void()> vor = [] {}, std::function<void(const std::wstring&)> admin = [](auto&) {})
		: m_ordner(std::move(ordner)), m_einst(std::move(e)), m_melde(std::move(melde)), m_vorher(std::move(vor)), m_alsAdmin(std::move(admin)), m_stopp(CreateEventW(nullptr, TRUE, FALSE, nullptr)) {
		if (m_stopp) m_thread = std::thread([this] { Lauf(); });
	}
	~Waechter() {
		if (m_stopp) SetEvent(m_stopp);
		if (m_thread.joinable()) m_thread.join();
	}

private:
	void Lauf() {
		std::set<DWORD> bekannt;
		std::vector<DWORD> pids(4096);
		do {
			DWORD bytes = 0;
			while (EnumProcesses(pids.data(), (DWORD)(pids.size() * sizeof(DWORD)), &bytes) && bytes == pids.size() * sizeof(DWORD))
				pids.resize(pids.size() * 2);
			std::set<DWORD> jetzt(pids.begin(), pids.begin() + bytes / sizeof(DWORD));
			for (DWORD pid : jetzt) {
				if (bekannt.count(pid)) continue;
				// Ein Fehler hier darf nie vrserver mitreißen.
				try { Pruefe(pid); }
				catch (const std::exception&) { m_melde(L"Prüfung von Prozess " + std::to_wstring(pid) + L" fehlgeschlagen"); }
			}
			bekannt.swap(jetzt);
		} while (WaitForSingleObject(m_stopp, 50) == WAIT_TIMEOUT);
	}

	void Pruefe(DWORD pid) {
		std::wstring pfad(32768, L'\0');
		DWORD laenge = (DWORD)pfad.size();
		{
			Handle p(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid));
			if (!p || !QueryFullProcessImageNameW(p, 0, pfad.data(), &laenge)) return;
		}
		pfad.resize(laenge);
		auto [eintrag, neu] = m_urteile.try_emplace(Klein(pfad), Urteil::KeinLibOvr);
		if (neu) eintrag->second = Beurteile(pfad, m_einst);
		const std::wstring name = fs::path(pfad).filename().wstring();
		switch (eintrag->second) {
		case Urteil::AntiCheat: m_melde(name + L": Anti-Cheat gefunden, bleibt unberührt"); break;
		case Urteil::KannSteamVR: m_melde(name + L": kann SteamVR selbst, keine Übersetzung nötig"); break;
		case Urteil::Uebersetzen: {
			m_vorher();
			const std::wstring fehler = LadeUebersetzer(pid, m_ordner);
			if (fehler == kKeinZugriff) m_alsAdmin(pfad);
			m_melde(name + (fehler.empty() ? L": LibOVR-Spiel erkannt, läuft jetzt über SteamVR" : L": nicht übersetzt – " + fehler));
			break;
		}
		default: break;
		}
	}

	fs::path m_ordner;
	Einstellungen m_einst;
	Melder m_melde;
	std::function<void()> m_vorher;                           // direkt vor dem Übersetzen
	std::function<void(const std::wstring& exe)> m_alsAdmin;  // Spiel läuft mit höheren Rechten als SteamVR
	std::map<std::wstring, Urteil> m_urteile;
	Handle m_stopp;
	std::thread m_thread;
};
}
