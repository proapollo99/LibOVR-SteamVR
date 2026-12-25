// Handpose: Umrechnung von der SteamVR-Rohpose des Controllers zur Handpose von LibOVR.
#pragma once
#include <cmath>
#include <cstring>

namespace haende {
struct Mat { float m[3][4]; };

// Feineinstellung in Grad und Zentimetern. Drehen, Rollen und Seite gelten für rechts und werden links gespiegelt.
struct Fein { float neigung = 0, drehung = 0, rollen = 0, seite = 0, hoehe = 0, tiefe = 0; };

inline Mat Mal(const Mat& a, const Mat& b) {
	Mat r{};
	for (int i = 0; i < 3; ++i)
		for (int j = 0; j < 4; ++j)
			r.m[i][j] = a.m[i][0] * b.m[0][j] + a.m[i][1] * b.m[1][j] + a.m[i][2] * b.m[2][j] + (j == 3 ? a.m[i][3] : 0);
	return r;
}
inline Mat Dreh(int achse, float grad) {
	const float w = grad * 3.14159265f / 180, c = std::cos(w), s = std::sin(w);
	const int a = (achse + 1) % 3, b = (achse + 2) % 3;
	Mat r{};
	r.m[achse][achse] = 1; r.m[a][a] = r.m[b][b] = c; r.m[a][b] = -s; r.m[b][a] = s;
	return r;
}
inline Mat Schieb(float x, float y, float z) { return { { { 1, 0, 0, x }, { 0, 1, 0, y }, { 0, 0, 1, z } } }; }

// SteamVRs eigener Oculus-Treiber macht aus der LibOVR-Handpose die Rohpose mit: Schieb(∓0,007 | 0,036124 | -0,037617), dann 39,4° um X.
// Hier die Umkehrung. LibRevive nimmt stattdessen pauschal -45° ohne Verschiebung. Der PS-VR2-Treiber nutzt dieselbe Rohpose wie Touch.
inline Mat Versatz(bool links, const Fein& f) {
	const float s = links ? -1.f : 1.f;
	const Mat grund = Mal(Dreh(0, -39.4f), Schieb(-s * 0.007f, -0.036124f, 0.037617f));
	const Mat dreh = Mal(Mal(Dreh(1, s * f.drehung), Dreh(0, f.neigung)), Dreh(2, s * f.rollen));
	return Mal(Mal(grund, Schieb(s * f.seite / 100, f.hoehe / 100, f.tiefe / 100)), dreh);
}

inline bool IstReviveVersatz(const Mat& t) {
	const Mat r = Dreh(0, -45);
	for (int i = 0; i < 3; ++i)
		for (int j = 0; j < 4; ++j)
			if (std::fabs(t.m[i][j] - r.m[i][j]) > 1e-4f) return false;
	return true;
}
}
