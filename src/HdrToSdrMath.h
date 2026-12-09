// HdrToSdrMath.h - pure colour math, no AE dependencies (also used by the test tool).
//
// Pipeline, per pixel:
//   HLG R'G'B' (BT.2020)  -> [optional decode-matrix fix]
//   -> HLG inverse OETF (scene light)  -> HLG OOTF (display light, nits, peak Lw)
//   -> exposure
//   -> tone mapping: ITU-R BT.2446 Method A (or BT.2408 clip, 203 nit = SDR white)
//   -> BT.2020 -> BT.709 primaries, hue-preserving gamut fit, saturation
//   -> output encoding: BT.1886 (2.4), sRGB, or gamma 2.2
//
// References: ITU-R BT.2100-2 (HLG), ITU-R BT.2408-7 (203 nit reference white),
// ITU-R BT.2446-1 section 5 (Method A). Written from the specs.

#pragma once

#include <cmath>
#include <algorithm>

namespace hdr2sdr {

struct Settings {
	int    tonemap    = 1;      // 1 = BT.2446A, 2 = clip
	int    matrixFix  = 1;      // 1 = as is (BT.2020), 2 = re-matrix BT.709-decoded RGB to BT.2020
	double peakNits   = 1000.0; // HLG nominal peak display luminance Lw
	double exposure   = 0.0;    // stops, applied to display light
	double saturation = 1.0;
	int    output     = 1;      // 1 = BT.1886 (2.4), 2 = sRGB, 3 = gamma 2.2
};

// Per-render constants derived from Settings.
struct Prepared {
	Settings s;
	double hlgGamma;      // system gamma for Lw
	double expGain;
	double pHdr, pSdr;    // BT.2446A perceptual constants
	double logPHdr;
};

inline Prepared prepare(const Settings &s)
{
	Prepared p;
	p.s = s;
	p.s.peakNits = std::max(100.0, std::min(10000.0, s.peakNits));
	// BT.2100 extended range formula, valid for 400..2000 nits; clamp to stay sane.
	p.hlgGamma = 1.2 + 0.42 * std::log10(std::max(400.0, std::min(2000.0, p.s.peakNits)) / 1000.0);
	p.expGain  = std::pow(2.0, s.exposure);
	p.pHdr     = 1.0 + 32.0 * std::pow(p.s.peakNits / 10000.0, 1.0 / 2.4);
	p.pSdr     = 1.0 + 32.0 * std::pow(100.0 / 10000.0, 1.0 / 2.4);
	p.logPHdr  = std::log(p.pHdr);
	return p;
}

// BT.2020 / BT.709 luma coefficients
constexpr double KR2020 = 0.2627, KG2020 = 0.6780, KB2020 = 0.0593;
constexpr double KR709  = 0.2126, KG709  = 0.7152, KB709  = 0.0722;

inline double hlgInverseOetf(double e)
{
	const double a = 0.17883277, b = 0.28466892, c = 0.55991073;
	e = std::max(0.0, e);
	if (e <= 0.5) return e * e / 3.0;
	return (std::exp((e - c) / a) + b) / 12.0;
}

inline double encodeOutput(double v, int mode)
{
	v = std::max(0.0, std::min(1.0, v));
	switch (mode) {
	case 2: // sRGB
		return v <= 0.0031308 ? 12.92 * v : 1.055 * std::pow(v, 1.0 / 2.4) - 0.055;
	case 3:
		return std::pow(v, 1.0 / 2.2);
	default: // BT.1886 inverse EOTF, black = 0
		return std::pow(v, 1.0 / 2.4);
	}
}

// BT.2446 Method A tone curve on perceptually linearised luma.
inline double bt2446aCurve(double yp)
{
	if (yp <= 0.7399) return 1.0770 * yp;
	if (yp <  0.9909) return -1.1510 * yp * yp + 2.7811 * yp - 0.6302;
	return 0.5 * yp + 0.5;
}

// in/out: R'G'B' in [0..1] nominal. out is SDR display-referred Rec.709.
inline void process(const Prepared &p, const double in[3], double out[3])
{
	double r = in[0], g = in[1], b = in[2];

	// 1. Optional decode-matrix fix: decoder used BT.709 YCbCr->RGB on BT.2020 material.
	if (p.s.matrixFix == 2) {
		const double y  = KR709 * r + KG709 * g + KB709 * b;
		const double cb = (b - y) / (2.0 * (1.0 - KB709));
		const double cr = (r - y) / (2.0 * (1.0 - KR709));
		r = y + 2.0 * (1.0 - KR2020) * cr;
		b = y + 2.0 * (1.0 - KB2020) * cb;
		g = (y - KR2020 * r - KB2020 * b) / KG2020;
	}

	// 2. HLG -> scene linear [0..1]
	double E[3] = { hlgInverseOetf(r), hlgInverseOetf(g), hlgInverseOetf(b) };

	// 3. OOTF -> display light, normalised to Lw (1.0 = peak)
	const double Ys = KR2020 * E[0] + KG2020 * E[1] + KB2020 * E[2];
	const double ootf = (Ys > 0.0) ? std::pow(Ys, p.hlgGamma - 1.0) : 0.0;
	double D[3];
	for (int i = 0; i < 3; ++i) D[i] = E[i] * ootf * p.expGain;  // relative to Lw

	double lin2020[3]; // SDR display linear, 1.0 = 100 nit, BT.2020 primaries

	if (p.s.tonemap == 2) {
		// BT.2408: HDR reference white 203 nit -> SDR 100 %.
		const double k = p.s.peakNits / 203.0;
		for (int i = 0; i < 3; ++i) lin2020[i] = D[i] * k;
	} else {
		// 4. BT.2446 Method A
		double Rp = std::pow(std::max(0.0, D[0]), 1.0 / 2.4);
		double Gp = std::pow(std::max(0.0, D[1]), 1.0 / 2.4);
		double Bp = std::pow(std::max(0.0, D[2]), 1.0 / 2.4);
		const double Yp_in = KR2020 * Rp + KG2020 * Gp + KB2020 * Bp;

		const double Yp  = std::log(1.0 + (p.pHdr - 1.0) * std::min(1.0, Yp_in)) / p.logPHdr;
		const double Yc  = bt2446aCurve(Yp);
		const double Ysdr = (std::pow(p.pSdr, Yc) - 1.0) / (p.pSdr - 1.0);

		const double f  = (Yp_in > 1e-9) ? Ysdr / (1.1 * Yp_in) : 0.0;
		const double cb = f * (Bp - Yp_in) / 1.8814;
		const double cr = f * (Rp - Yp_in) / 1.4746;
		const double Yt = Ysdr - std::max(0.1 * cr, 0.0);

		Rp = Yt + 1.4746 * cr;
		Bp = Yt + 1.8814 * cb;
		Gp = (Yt - KR2020 * Rp - KB2020 * Bp) / KG2020;

		const double pr[3] = { Rp, Gp, Bp };
		for (int i = 0; i < 3; ++i) {
			const double v = pr[i];
			lin2020[i] = (v >= 0.0) ? std::pow(v, 2.4) : -std::pow(-v, 2.4);
		}
	}

	// 5. BT.2020 -> BT.709 primaries (linear)
	double l709[3] = {
		 1.660491 * lin2020[0] - 0.587641 * lin2020[1] - 0.072850 * lin2020[2],
		-0.124550 * lin2020[0] + 1.132900 * lin2020[1] - 0.008349 * lin2020[2],
		-0.018151 * lin2020[0] - 0.100579 * lin2020[1] + 1.118730 * lin2020[2]
	};

	// 6. Saturation around luminance, then hue-preserving fit into [0..1]
	double Y = KR709 * l709[0] + KG709 * l709[1] + KB709 * l709[2];
	Y = std::max(0.0, std::min(1.0, Y));
	for (int i = 0; i < 3; ++i) l709[i] = Y + (l709[i] - Y) * p.s.saturation;

	double mn = std::min(l709[0], std::min(l709[1], l709[2]));
	if (mn < 0.0) { // pull towards grey until no channel is negative
		const double t = (Y > 0.0) ? Y / (Y - mn) : 0.0;
		for (int i = 0; i < 3; ++i) l709[i] = Y + (l709[i] - Y) * t;
	}
	double mx = std::max(l709[0], std::max(l709[1], l709[2]));
	if (mx > 1.0 && Y < 1.0) { // desaturate overs instead of hard per-channel clip
		const double t = (1.0 - Y) / (mx - Y);
		for (int i = 0; i < 3; ++i) l709[i] = Y + (l709[i] - Y) * t;
	}

	for (int i = 0; i < 3; ++i) out[i] = encodeOutput(l709[i], p.s.output);
}

} // namespace hdr2sdr
