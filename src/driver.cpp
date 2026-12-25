// SteamVR-Add-on "libovr": meldet keine Geräte an, sondern lässt nur den Wächter laufen.
#include <openvr_driver.h>
#include "waechter.h"
#include <mmdeviceapi.h>
#include <memory>
#include <sstream>

using namespace vr;
static const char* const kBereich = "driver_libovr";

static std::string Utf8(const std::wstring& w) {
	std::string s(WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr), '\0');
	WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), s.data(), (int)s.size(), nullptr, nullptr);
	return s;
}

static std::wstring Utf16(const std::string& s) {
	std::wstring w(MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0), L'\0');
	MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), w.data(), (int)w.size());
	return w;
}

static std::wstring RegText(HKEY schluessel, const wchar_t* pfad, const wchar_t* wert) {
	wchar_t text[1024];
	DWORD bytes = sizeof(text);
	return RegGetValueW(schluessel, pfad, wert, RRF_RT_REG_SZ, nullptr, text, &bytes) == ERROR_SUCCESS ? text : L"";
}

// Spiele aus dem Meta-Shop liegen in <Bibliothek>\Software\<Spiel>.
static void MetaBibliotheken(std::vector<std::filesystem::path>& ordner) {
	const std::wstring basis = L"Software\\Oculus VR, LLC\\Oculus\\Libraries";
	HKEY k;
	if (RegOpenKeyExW(HKEY_CURRENT_USER, basis.c_str(), 0, KEY_READ, &k) != ERROR_SUCCESS) return;
	wchar_t id[256];
	for (DWORD i = 0, n = 256; RegEnumKeyExW(k, i, id, &n, nullptr, nullptr, nullptr, nullptr) == ERROR_SUCCESS; ++i, n = 256) {
		const std::wstring pfad = RegText(HKEY_CURRENT_USER, (basis + L"\\" + id).c_str(), L"OriginalPath");
		if (!pfad.empty()) ordner.push_back(std::filesystem::path(pfad) / L"Software");
	}
	RegCloseKey(k);
}

// LibRevive gibt den Ton am Gerät aus, das die Brille meldet, also an ihrer Kopfhörerbuchse. SteamVR-Spiele nehmen
// das Windows-Standardgerät. Damit beide gleich klingen, meldet die Brille vor dem Übersetzen dieses Gerät.
static void TonWieWindows() {
	const HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
	IMMDeviceEnumerator* liste = nullptr;
	IMMDevice* geraet = nullptr;
	LPWSTR id = nullptr;
	if (SUCCEEDED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&liste)))
		&& SUCCEEDED(liste->GetDefaultAudioEndpoint(eRender, eConsole, &geraet)) && SUCCEEDED(geraet->GetId(&id))) {
		const auto brille = VRProperties()->TrackedDeviceToPropertyContainer(k_unTrackedDeviceIndex_Hmd);
		const auto fehler = VRProperties()->SetStringProperty(brille, Prop_Audio_DefaultPlaybackDeviceId_String, Utf8(id).c_str());
		if (fehler != TrackedProp_Success) VRDriverLog()->Log(("Tonausgabe nicht gesetzt, Fehler " + std::to_string(fehler)).c_str());
	}
	CoTaskMemFree(id);
	if (geraet) geraet->Release();
	if (liste) liste->Release();
	if (SUCCEEDED(com)) CoUninitialize();
}

// Fragt in einem eigenen Prozess nach, damit vrserver nie auf ein Fenster wartet.
static void FrageNachRechten(const std::filesystem::path& setup, const std::wstring& exe) {
	std::wstring zeile = L"\"" + setup.wstring() + L"\" /freigeben \"" + exe + L"\"";
	STARTUPINFOW si{ sizeof(si) }; PROCESS_INFORMATION pi{};
	if (!CreateProcessW(setup.c_str(), zeile.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) return;
	CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
}

class Anbieter : public IServerTrackedDeviceProvider {
public:
	EVRInitError Init(IVRDriverContext* kontext) override {
		VR_INIT_SERVER_DRIVER_CONTEXT(kontext);

		HMODULE selbst = nullptr;
		wchar_t pfad[32768];
		GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)&kBereich, &selbst);
		const DWORD n = GetModuleFileNameW(selbst, pfad, 32768);
		const auto ordner = std::filesystem::path(std::wstring(pfad, n)).parent_path();
		for (const wchar_t* datei : { L"LibRevive64.dll", L"openvr_api64.dll", L"libovr_haende.dll", L"Input\\action_manifest.json" })
			if (!libovr::Existiert(ordner / datei)) {
				VRDriverLog()->Log(("Datei fehlt im Add-on-Ordner: " + Utf8(datei)).c_str());
				return VRInitError_Init_FileNotFound;
			}

		libovr::Einstellungen e;
		EVRSettingsError fehler = VRSettingsError_None;
		e.erzwingen = VRSettings()->GetBool(kBereich, "force_translation", &fehler) && fehler == VRSettingsError_None;
		char text[4096] = "";
		VRSettings()->GetString(kBereich, "extra_folders", text, sizeof(text), &fehler);
		if (fehler == VRSettingsError_None) {
			std::stringstream liste(text);
			for (std::string o; std::getline(liste, o, ';');)
				if (!o.empty()) e.spieleOrdner.push_back(Utf16(o));
		}
		MetaBibliotheken(e.spieleOrdner);

		m_waechter = std::make_unique<libovr::Waechter>(ordner, e, [](const std::wstring& t) { VRDriverLog()->Log(Utf8(t).c_str()); }, TonWieWindows,
			[setup = ordner.parent_path().parent_path().parent_path() / L"LibOVR-SteamVR-Setup.exe"](const std::wstring& exe) { FrageNachRechten(setup, exe); });
		VRDriverLog()->Log("Wächter für LibOVR-Spiele läuft");
		return VRInitError_None;
	}
	void Cleanup() override {
		m_waechter.reset();
		VR_CLEANUP_SERVER_DRIVER_CONTEXT();
	}
	const char* const* GetInterfaceVersions() override { return k_InterfaceVersions; }
	void RunFrame() override {}
	bool ShouldBlockStandbyMode() override { return false; }
	void EnterStandby() override {}
	void LeaveStandby() override {}

private:
	std::unique_ptr<libovr::Waechter> m_waechter;
};

extern "C" __declspec(dllexport) void* HmdDriverFactory(const char* name, int* code) {
	static Anbieter anbieter;
	if (strcmp(name, IServerTrackedDeviceProvider_Version) == 0) return &anbieter;
	if (code) *code = VRInitError_Init_InterfaceNotFound;
	return nullptr;
}
