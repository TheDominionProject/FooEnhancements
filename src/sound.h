#pragma once
// Surround upmixing, virtual (headphone) surround, cinema mode and a simple EQ.
// Works on interleaved float frames. Not thread-safe per instance; settings are read once per block.

#include <vector>
#include <cmath>
#include <array>
#include <algorithm>

namespace snd {

constexpr double PI = 3.14159265358979323846;

struct Biquad {
	double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
	void reset() { z1 = z2 = 0; }
	float run(float x) { double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return (float)y; }
	void set(double B0, double B1, double B2, double A0, double A1, double A2) { b0 = B0 / A0; b1 = B1 / A0; b2 = B2 / A0; a1 = A1 / A0; a2 = A2 / A0; }
	// RBJ cookbook filters
	void lowpass(double fs, double f, double q = 0.7071) { double w = 2 * PI * f / fs, c = cos(w), a = sin(w) / (2 * q); set((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + a, -2 * c, 1 - a); }
	void highpass(double fs, double f, double q = 0.7071) { double w = 2 * PI * f / fs, c = cos(w), a = sin(w) / (2 * q); set((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + a, -2 * c, 1 - a); }
	void peak(double fs, double f, double q, double db) { double A = pow(10, db / 40), w = 2 * PI * f / fs, c = cos(w), a = sin(w) / (2 * q); set(1 + a * A, -2 * c, 1 - a * A, 1 + a / A, -2 * c, 1 - a / A); }
	void lowshelf(double fs, double f, double db) { double A = pow(10, db / 40), w = 2 * PI * f / fs, c = cos(w), s = sin(w), a = s / 2 * sqrt(2.0), k = 2 * sqrt(A) * a;
		set(A * ((A + 1) - (A - 1) * c + k), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - k), (A + 1) + (A - 1) * c + k, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - k); }
	void highshelf(double fs, double f, double db) { double A = pow(10, db / 40), w = 2 * PI * f / fs, c = cos(w), s = sin(w), a = s / 2 * sqrt(2.0), k = 2 * sqrt(A) * a;
		set(A * ((A + 1) + (A - 1) * c + k), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - k), (A + 1) - (A - 1) * c + k, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - k); }
	void allpass(double fs, double f, double q = 0.7071) { double w = 2 * PI * f / fs, c = cos(w), a = sin(w) / (2 * q); set(1 - a, -2 * c, 1 + a, 1 + a, -2 * c, 1 - a); }
};

struct Delay {
	std::vector<float> buf; size_t pos = 0;
	void init(size_t n) { buf.assign((std::max)(n, (size_t)1), 0.f); pos = 0; }
	float run(float x) { float y = buf[pos]; buf[pos] = x; if (++pos == buf.size()) pos = 0; return y; }
	void reset() { std::fill(buf.begin(), buf.end(), 0.f); pos = 0; }
};

// The "bed": every speaker position we know about.
enum Spk { FL, FR, C, LFE, SL, SR, BL, BR, TFL, TFR, TBL, TBR, NSPK };

enum Mode { ModeOff = 0, ModeHeadphones, ModeCinema, Mode51, Mode71, Mode714, ModeCount };

struct Settings {
	int mode = ModeOff;
	double bass = 0, mid = 0, treble = 0, voice = 0; // dB
	double amount = 0.6;                               // surround / width, 0..1
	bool bassManagement = true; double crossover = 80;
	// Speaker placement: angle (degrees, 0 = ahead, negative = left), height (degrees), extra delay (ms), level (dB).
	std::array<double, NSPK> angle{ -30, 30, 0, 0, -90, 90, -140, 140, -35, 35, -135, 135 };
	std::array<double, NSPK> height{ 0, 0, 0, 0, 0, 0, 0, 0, 40, 40, 40, 40 };
	std::array<double, NSPK> delayMs{}, levelDb{};
};

// Which bed speakers each output layout has, in foobar2000's channel order.
inline std::vector<int> layoutFor(int mode) {
	switch (mode) {
	case Mode51: return { FL, FR, C, LFE, BL, BR };
	case Mode71: return { FL, FR, C, LFE, BL, BR, SL, SR };
	case Mode714: return { FL, FR, C, LFE, BL, BR, SL, SR, TFL, TFR, TBL, TBR };
	default: return { FL, FR };
	}
}

class Processor {
public:
	// inCh: channel count; inMap[i] = bed speaker for input channel i (or -1 to drop).
	void configure(const Settings& s, unsigned rate, const std::vector<int>& inMap) {
		m_s = s; m_rate = rate; m_inMap = inMap;
		m_out = layoutFor(s.mode);
		const double fs = rate;
		bool stereoIn = inMap.size() <= 2;
		m_upmix = stereoIn && s.mode != ModeOff;
		// Upmix filters
		m_cHP.highpass(fs, 180); m_cLP.lowpass(fs, 7000);
		m_lfe1.lowpass(fs, 120); m_lfe2.lowpass(fs, 120);
		for (int i = 0; i < 4; ++i) { m_ap[i].allpass(fs, 300 + 450 * i, 0.5); m_ap[i].reset(); }
		m_topHP[0].highpass(fs, 1800); m_topHP[1].highpass(fs, 1800);
		m_dSurr[0].init((size_t)(fs * 0.012)); m_dSurr[1].init((size_t)(fs * 0.017));
		m_dBack[0].init((size_t)(fs * 0.023)); m_dBack[1].init((size_t)(fs * 0.029));
		m_dTop[0].init((size_t)(fs * 0.008)); m_dTop[1].init((size_t)(fs * 0.011));
		// Bass management
		for (int i = 0; i < NSPK; ++i) { m_bmHP[i][0].highpass(fs, s.crossover); m_bmHP[i][1].highpass(fs, s.crossover); }
		m_bmLP[0].lowpass(fs, s.crossover); m_bmLP[1].lowpass(fs, s.crossover);
		// Headphone virtualisation: per speaker, near/far ear delay and head shadow.
		const double* az = s.angle.data(); const double* el = s.height.data();
		for (int k = 0; k < NSPK; ++k) { m_spkDelay[k].init((size_t)(s.delayMs[k] * fs / 1000.0) + 1); m_spkGain[k] = (float)pow(10, s.levelDb[k] / 20); m_spkDelayOn[k] = s.delayMs[k] > 0.05; }
		for (int k = 0; k < NSPK; ++k) {
			double a = az[k] * PI / 180, sa = sin(a);
			double itd = 0.00068 * fabs(sa) * cos(el[k] * PI / 180);
			m_vNear[k] = 1.0; m_vFar[k] = 0.35 + 0.65 * (1 - fabs(sa));
			m_vLeft[k] = sa <= 0; // speaker on the left: left ear is near
			m_vDelayFar[k].init((size_t)(itd * fs) + 1); m_vDelayNear[k].init(1);
			m_vShadow[k].lowpass(fs, 1200 + 7000 * (1 - fabs(sa)));
			bool back = fabs(az[k]) > 100;
			m_vShadow[k].lowpass(fs, 1200 + 7000 * (1 - fabs(sa)) + (back ? -400 : 0));
			if (back) m_vPinna[k].peak(fs, 4000, 1.0, -4); else if (el[k] > 0) m_vPinna[k].peak(fs, 7500, 1.2, 4); else m_vPinna[k].peak(fs, 3000, 1.0, 1.5);
			m_vRefl[k].init((size_t)(fs * (0.006 + 0.0015 * k)));
		}
		m_roomL.init((size_t)(fs * 0.019)); m_roomR.init((size_t)(fs * 0.023));
		m_roomL2.init((size_t)(fs * 0.031)); m_roomR2.init((size_t)(fs * 0.037));
		m_roomLP[0].lowpass(fs, 5000); m_roomLP[1].lowpass(fs, 5000);
		// EQ on every output channel
		size_t n = outChannels();
		m_eq.assign(n, {}); for (auto& e : m_eq) { e[0].lowshelf(fs, 110, s.bass); e[1].peak(fs, 1000, 0.8, s.mid); e[2].highshelf(fs, 7000, s.treble); }
		m_voice.peak(fs, 2500, 1.1, s.voice); m_voiceR.peak(fs, 2500, 1.1, s.voice);
		m_bed.fill(0);
	}
	size_t outChannels() const { return m_s.mode == ModeOff ? m_inMap.size() : (m_s.mode == ModeHeadphones || m_s.mode == ModeCinema) ? 2 : m_out.size(); }
	const std::vector<int>& outLayout() const { return m_out; }
	const Settings& settings() const { return m_s; }

	void process(const float* in, size_t frames, std::vector<float>& out) {
		const size_t inCh = m_inMap.size(), oc = outChannels();
		out.resize(frames * oc);
		for (size_t f = 0; f < frames; ++f) {
			const float* x = in + f * inCh; float* y = out.data() + f * oc;
			if (m_s.mode == ModeOff) { // EQ only
				for (size_t c = 0; c < inCh; ++c) { float v = x[c]; if (inCh <= 2) v = (c == 0 ? m_voice : m_voiceR).run(v); y[c] = eq(c, v); }
				continue;
			}
			buildBed(x, inCh);
			for (int k = 0; k < NSPK; ++k) { float v = m_spkDelayOn[k] ? m_spkDelay[k].run(m_bed[k]) : m_bed[k]; m_bed[k] = v * m_spkGain[k]; }
			if (m_s.mode == ModeHeadphones) binaural(y[0], y[1]);
			else if (m_s.mode == ModeCinema) cinema(y[0], y[1]);
			else {
				if (m_s.bassManagement) bassManage();
				for (size_t c = 0; c < oc; ++c) y[c] = m_bed[m_out[c]];
				// Fold speakers this layout lacks into the nearest ones.
				if (m_s.mode == Mode51) { y[4] += 0.8f * m_bed[SL] + 0.6f * (m_bed[TBL]); y[5] += 0.8f * m_bed[SR] + 0.6f * m_bed[TBR]; y[0] += 0.5f * m_bed[TFL]; y[1] += 0.5f * m_bed[TFR]; }
				if (m_s.mode == Mode71) { y[0] += 0.5f * m_bed[TFL]; y[1] += 0.5f * m_bed[TFR]; y[4] += 0.5f * m_bed[TBL]; y[5] += 0.5f * m_bed[TBR]; }
			}
			for (size_t c = 0; c < oc; ++c) y[c] = eq(c, y[c]);
		}
	}

private:
	float eq(size_t c, float v) { auto& e = m_eq[c]; return e[2].run(e[1].run(e[0].run(v))); }

	void buildBed(const float* x, size_t inCh) {
		m_bed.fill(0);
		if (!m_upmix) { for (size_t i = 0; i < inCh; ++i) if (m_inMap[i] >= 0) m_bed[m_inMap[i]] += x[i]; if (m_s.voice != 0) m_bed[C] = m_voice.run(m_bed[C]); return; }
		float L = x[0], R = inCh > 1 ? x[1] : x[0];
		float M = 0.5f * (L + R), S = 0.5f * (L - R);
		float amt = (float)m_s.amount;
		float centre = m_cLP.run(m_cHP.run(M));          // voice band goes to the centre
		centre = m_voice.run(centre);
		m_bed[C] = 0.75f * centre;
		m_bed[FL] = L - 0.55f * centre; m_bed[FR] = R - 0.55f * centre;
		m_bed[LFE] = 0.7f * m_lfe2.run(m_lfe1.run(M));
		// Ambience: the difference signal, delayed and decorrelated, feeds sides, backs and heights.
		float a1 = m_ap[0].run(m_ap[1].run(S)), a2 = m_ap[2].run(m_ap[3].run(-S));
		float sl = m_dSurr[0].run(a1), sr = m_dSurr[1].run(a2);
		m_bed[SL] = amt * 0.75f * sl; m_bed[SR] = amt * 0.75f * sr;
		m_bed[BL] = amt * 0.6f * m_dBack[0].run(sl); m_bed[BR] = amt * 0.6f * m_dBack[1].run(sr);
		float th = m_topHP[0].run(S), th2 = m_topHP[1].run(-S);
		m_bed[TFL] = amt * 0.4f * m_dTop[0].run(th + 0.2f * M); m_bed[TFR] = amt * 0.4f * m_dTop[1].run(th2 + 0.2f * M);
		m_bed[TBL] = 0.7f * m_bed[TFR]; m_bed[TBR] = 0.7f * m_bed[TFL];
	}

	void bassManage() {
		float lows = 0;
		for (int k = 0; k < NSPK; ++k) {
			if (k == LFE) continue;
			float hp = m_bmHP[k][1].run(m_bmHP[k][0].run(m_bed[k]));
			lows += m_bed[k] - hp; m_bed[k] = hp;
		}
		m_bed[LFE] = m_bed[LFE] + 0.5f * m_bmLP[1].run(m_bmLP[0].run(lows));
	}

	void binaural(float& L, float& R) {
		L = R = 0;
		for (int k = 0; k < NSPK; ++k) {
			float v = m_bed[k]; if (v == 0 && k != LFE) { m_vDelayFar[k].run(0); m_vRefl[k].run(0); continue; }
			if (k == LFE) { L += 0.5f * v; R += 0.5f * v; continue; }
			v = m_vPinna[k].run(v);
			float nearS = (float)m_vNear[k] * v;
			float farS = (float)m_vFar[k] * m_vShadow[k].run(m_vDelayFar[k].run(v));
			float refl = 0.18f * (float)m_s.amount * m_vRefl[k].run(v);
			if (m_vLeft[k]) { L += nearS + refl; R += farS + refl * 0.7f; } else { R += nearS + refl; L += farS + refl * 0.7f; }
		}
		L *= 0.55f; R *= 0.55f;
	}

	void cinema(float& L, float& R) {
		float l = m_bed[FL] + 0.8f * m_bed[C] + m_bed[LFE] * 0.6f, r = m_bed[FR] + 0.8f * m_bed[C] + m_bed[LFE] * 0.6f;
		float sl = m_bed[SL] + m_bed[BL] + 0.5f * (m_bed[TFL] + m_bed[TBL]), sr = m_bed[SR] + m_bed[BR] + 0.5f * (m_bed[TFR] + m_bed[TBR]);
		l += 0.8f * sl - 0.35f * sr; r += 0.8f * sr - 0.35f * sl; // widen past the speakers
		float amt = (float)m_s.amount;
		float rl = m_roomLP[0].run(m_roomL.run(l) + 0.6f * m_roomL2.run(r)), rr = m_roomLP[1].run(m_roomR.run(r) + 0.6f * m_roomR2.run(l));
		L = 0.7f * (l + 0.3f * amt * rl); R = 0.7f * (r + 0.3f * amt * rr);
	}

	Settings m_s; unsigned m_rate = 0; std::vector<int> m_inMap, m_out; bool m_upmix = false;
	std::array<float, NSPK> m_bed{};
	Biquad m_cHP, m_cLP, m_lfe1, m_lfe2, m_ap[4], m_topHP[2], m_bmHP[NSPK][2], m_bmLP[2], m_voice, m_voiceR, m_roomLP[2];
	Delay m_dSurr[2], m_dBack[2], m_dTop[2], m_roomL, m_roomR, m_roomL2, m_roomR2;
	double m_vNear[NSPK] = {}, m_vFar[NSPK] = {}; bool m_vLeft[NSPK] = {};
	Delay m_vDelayFar[NSPK], m_vDelayNear[NSPK], m_vRefl[NSPK]; Biquad m_vShadow[NSPK], m_vPinna[NSPK];
	std::vector<std::array<Biquad, 3>> m_eq;
	Delay m_spkDelay[NSPK]; float m_spkGain[NSPK] = {}; bool m_spkDelayOn[NSPK] = {};
};

} // namespace snd
