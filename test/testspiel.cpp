// Verhält sich wie ein LibOVR-Spiel: lädt die Runtime über ihren Originalpfad und spricht mit dem Headset.
#include <openvr.h>
#include "../src/haende.h"
#include <windows.h>
#include <cstdio>
#include <cstring>
#include <string>

// Ruft ApplyTransform so auf wie LibRevive. Statt -45° muss der Versatz aus haende.h herauskommen.
static bool HandStimmt() {
	const auto hole = (void* (*)(const char*, vr::EVRInitError*))GetProcAddress(GetModuleHandleW(L"openvr_api64.dll"), "VR_GetGenericInterface");
	vr::EVRInitError e{};
	auto* const s = hole ? (vr::IVRSystem*)hole("IVRSystem_022", &e) : nullptr;
	if (!s) return false;
	vr::TrackedDevicePose_t ein{}, aus{};
	ein.bPoseIsValid = true;
	for (int i = 0; i < 3; ++i) ein.mDeviceToAbsoluteTracking.m[i][i] = 1;
	vr::HmdMatrix34_t t, normal;
	haende::Mat m = haende::Dreh(0, -45);
	memcpy(&t, &m, sizeof(t));
	s->ApplyTransform(&aus, &ein, &t);
	const float z = aus.mDeviceToAbsoluteTracking.m[2][3];
	m = haende::Dreh(0, 30); // jeder andere Aufruf bleibt unverändert
	memcpy(&normal, &m, sizeof(normal));
	vr::TrackedDevicePose_t aus2{};
	s->ApplyTransform(&aus2, &ein, &normal);
	printf("hand z %.3f y %.3f, sonst %.3f\n", z, aus.mDeviceToAbsoluteTracking.m[1][3], aus2.mDeviceToAbsoluteTracking.m[2][3]);
	return z > 0.03f && z < 0.08f && aus2.mDeviceToAbsoluteTracking.m[2][3] == 0;
}

int wmain(int argc, wchar_t** argv) {
	setvbuf(stdout, nullptr, _IONBF, 0);
	const wchar_t* name = L"LibOVRRT64_1.dll";
	Sleep(1500);
	wchar_t basis[MAX_PATH]; DWORD b = sizeof(basis);
	if (RegGetValueW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\WOW6432Node\\Oculus VR, LLC\\Oculus", L"Base", RRF_RT_REG_SZ, nullptr, basis, &b)) return 10;
	HMODULE plugin = nullptr;
	if (argc > 1) { // echte OVRPlugin.dll eines Spiels
		plugin = LoadLibraryW(argv[1]);
		if (!plugin) { printf("plugin fehler %lu\n", GetLastError()); return 11; }
		if (auto f = (int(*)())GetProcAddress(plugin, "ovrp_PreInitialize")) printf("ovrp_PreInitialize %d\n", f());
	}
	HMODULE m = LoadLibraryW((std::wstring(basis) + L"Support\\oculus-runtime\\" + name).c_str());
	if (!m) return 12;
	wchar_t ist[MAX_PATH]; GetModuleFileNameW(m, ist, MAX_PATH);
	const bool umgeleitet = wcsstr(ist, L"LibRevive64.dll") != nullptr;
	printf("runtime %ls\nmeta-runtime geladen: %d\n", ist, GetModuleHandleW(L"LibOVRRTImpl64_1.dll") != nullptr);
	if (!umgeleitet) return 1;
	if (argc > 1) return 0;

	auto init = (int(*)(const void*))GetProcAddress(m, "ovr_Initialize");
	auto create = (int(*)(void**, LUID*))GetProcAddress(m, "ovr_Create");
	auto desc = (void*(*)(void*, void*))GetProcAddress(m, "ovr_GetHmdDesc"); // großer Rückgabewert = versteckter Zeiger
	auto destroy = (void(*)(void*))GetProcAddress(m, "ovr_Destroy");
	auto ende = (void(*)())GetProcAddress(m, "ovr_Shutdown");
	struct { unsigned flags, version; void* log; void* daten; unsigned wartezeit, rest; } start = { 4, 40, nullptr, nullptr, 0, 0 }; // ovrInitParams
	int r = init(&start);
	printf("ovr_Initialize %d\n", r);
	if (r < 0) return 2;
	void* sitzung = nullptr; LUID luid{};
	r = create(&sitzung, &luid);
	printf("ovr_Create %d luid %lx\n", r, luid.LowPart);
	if (r >= 0) {
		alignas(16) char d[4096] = {};
		desc(d, sitzung);
		printf("hmd typ %d, %s / %s\n", *(int*)d, d + 8, d + 72);
		wchar_t belegung[MAX_PATH] = L"";
		GetEnvironmentVariableW(L"REVIVE_ACTION_MANIFEST", belegung, MAX_PATH);
		printf("belegung %ls\n", belegung);
		destroy(sitzung);
		if (!wcsstr(belegung, L"action_manifest.json")) r = -1;
		if (!HandStimmt()) r = -1;
	}
	ende();
	return r < 0 ? 3 : 0;
}
