// Läuft im Spiel neben LibRevive64.dll und ersetzt dessen pauschalen Handversatz.
#include <windows.h>
#include <openvr.h>
#include <algorithm>
#include "haende.h"

using namespace vr;
using HoleSchnittstelle = void* (*)(const char*, EVRInitError*);
using Wende = void (*)(IVRSystem*, TrackedDevicePose_t*, const TrackedDevicePose_t*, const HmdMatrix34_t*);
static const char* const kSystem = "IVRSystem_022";                      // Fassung, mit der LibRevive64.dll gebaut ist
static_assert(sizeof(haende::Mat) == sizeof(HmdMatrix34_t));
static const int kApplyTransform = 16;                                    // Platz in deren Funktionstabelle
static HoleSchnittstelle g_hole = nullptr;
static Wende g_wende = nullptr;

static haende::Fein LiesFein() {
	static haende::Fein fein;
	static ULONGLONG naechstes = 0;
	const ULONGLONG jetzt = GetTickCount64();
	if (jetzt < naechstes) return fein;
	naechstes = jetzt + 500; // so wirken die Regler sofort im laufenden Spiel
	EVRInitError e = VRInitError_None;
	auto* const s = (IVRSettings*)g_hole(IVRSettings_Version, &e);
	if (!s) return fein;
	const auto lies = [&](const char* name, int grenze) {
		EVRSettingsError f = VRSettingsError_None;
		const int32_t w = s->GetInt32("driver_libovr", name, &f);
		return f == VRSettingsError_None ? (float)std::clamp(w, -grenze, grenze) : 0.f;
	};
	fein = { lies("hand_pitch", 90), lies("hand_yaw", 90), lies("hand_roll", 90), lies("hand_side", 20), lies("hand_up", 20), lies("hand_back", 20) };
	return fein;
}

static void Haken(IVRSystem* system, TrackedDevicePose_t* aus, const TrackedDevicePose_t* ein, const HmdMatrix34_t* t) {
	haende::Mat m;
	if (t) memcpy(&m, t, sizeof(m));
	if (!t || !haende::IstReviveVersatz(m)) return g_wende(system, aus, ein, t);
	// LibRevive rechnet erst links, dann rechts, beide aus demselben Feld. Der Abstand verrät die rechte Hand.
	thread_local const TrackedDevicePose_t* vorher = nullptr;
	const auto l = (INT_PTR)(int)system->GetTrackedDeviceIndexForControllerRole(TrackedControllerRole_LeftHand);
	const auto r = (INT_PTR)(int)system->GetTrackedDeviceIndexForControllerRole(TrackedControllerRole_RightHand);
	const bool rechts = l == -1 || (r != -1 && ((INT_PTR)ein - (INT_PTR)vorher) == (r - l) * (INT_PTR)sizeof(*ein));
	vorher = ein;
	m = haende::Versatz(!rechts, LiesFein());
	HmdMatrix34_t neu;
	memcpy(&neu, &m, sizeof(neu));
	g_wende(system, aus, ein, &neu);
}

static bool Tausche(void** platz, void* neu) {
	DWORD alt;
	if (!VirtualProtect(platz, sizeof(void*), PAGE_READWRITE, &alt)) return false;
	*platz = neu;
	VirtualProtect(platz, sizeof(void*), alt, &alt);
	return true;
}

static void* Hole(const char* name, EVRInitError* fehler) {
	void* const p = g_hole(name, fehler);
	if (p && name && strcmp(name, kSystem) == 0) {
		void** const platz = *(void***)p + kApplyTransform;
		if (*platz != (void*)Haken) { g_wende = (Wende)*platz; Tausche(platz, (void*)Haken); }
	}
	return p;
}

// Ersetzt in LibRevive64.dll den Import von VR_GetGenericInterface.
static void HaengeEin(HMODULE revive) {
	auto* const basis = (BYTE*)revive;
	const auto* nt = (IMAGE_NT_HEADERS*)(basis + ((IMAGE_DOS_HEADER*)basis)->e_lfanew);
	const auto& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
	if (!dir.VirtualAddress) return;
	for (auto* d = (IMAGE_IMPORT_DESCRIPTOR*)(basis + dir.VirtualAddress); d->Name; ++d)
		for (auto* t = (IMAGE_THUNK_DATA*)(basis + d->FirstThunk); t->u1.Function; ++t)
			if ((void*)t->u1.Function == (void*)g_hole) Tausche((void**)&t->u1.Function, (void*)Hole);
}

BOOL WINAPI DllMain(HINSTANCE selbst, DWORD grund, void*) {
	if (grund != DLL_PROCESS_ATTACH) return TRUE;
	DisableThreadLibraryCalls(selbst);
	const HMODULE api = GetModuleHandleW(L"openvr_api64.dll"), revive = GetModuleHandleW(L"LibRevive64.dll");
	g_hole = api ? (HoleSchnittstelle)GetProcAddress(api, "VR_GetGenericInterface") : nullptr;
	if (!g_hole || !revive) return FALSE;
	HaengeEin(revive);
	EVRInitError e = VRInitError_None;
	Hole(kSystem, &e); // falls das Spiel SteamVR schon geöffnet hat
	return TRUE;
}
