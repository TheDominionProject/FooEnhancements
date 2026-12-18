#pragma once
// WSOLA (waveform-similarity overlap-add) time stretcher.
// Changes playback speed without changing pitch. Streaming, interleaved float audio.

#include <vector>
#include <cmath>
#include <algorithm>

class Wsola {
public:
	void setup(unsigned channels, unsigned rate) {
		m_ch = channels; m_rate = rate;
		m_n = (size_t)(rate * 0.040);          // 40 ms frames
		if (m_n % 2) ++m_n;
		m_hs = m_n / 2;                         // 50% overlap on output
		m_search = (size_t)(rate * 0.012);      // +/- 12 ms search
		m_step = rate > 32000 ? 4 : 2;          // correlation decimation
		m_win.resize(m_n);
		for (size_t i = 0; i < m_n; ++i) m_win[i] = (float)(0.5 - 0.5 * cos(2.0 * 3.14159265358979 * i / m_n));
		reset();
	}
	void reset() {
		m_in.clear(); m_inStart = 0; m_ana = 0; m_prev = -1;
		m_acc.assign(m_n * m_ch, 0.f); m_started = false;
	}
	unsigned channels() const { return m_ch; }
	unsigned rate() const { return m_rate; }
	bool started() const { return m_started; }

	// Feed input; appends stretched output to out.
	void process(const float* in, size_t frames, double speed, std::vector<float>& out) {
		m_started = true;
		m_in.insert(m_in.end(), in, in + frames * m_ch);
		const double ha = m_hs * speed;
		for (;;) {
			long long ideal = (long long)m_ana;
			long long lo = (std::max<long long>)(m_inStart, ideal - (long long)m_search);
			long long need = (std::max<long long>)(ideal + (long long)m_search + (long long)m_n,
				m_prev >= 0 ? m_prev + (long long)m_hs + (long long)m_n : 0);
			if (need > inEnd()) break;

			long long pos = ideal;
			if (m_prev >= 0) pos = bestMatch(m_prev + (long long)m_hs, lo, ideal + (long long)m_search);
			if (pos < m_inStart) pos = m_inStart;

			const float* src = &m_in[(size_t)(pos - m_inStart) * m_ch];
			for (size_t i = 0; i < m_n; ++i) {
				float w = m_win[i];
				for (unsigned c = 0; c < m_ch; ++c) m_acc[i * m_ch + c] += src[i * m_ch + c] * w;
			}
			out.insert(out.end(), m_acc.begin(), m_acc.begin() + m_hs * m_ch);
			std::copy(m_acc.begin() + m_hs * m_ch, m_acc.end(), m_acc.begin());
			std::fill(m_acc.end() - m_hs * m_ch, m_acc.end(), 0.f);

			m_prev = pos; m_ana += ha;
			trim();
		}
	}

	// Emit what's left at the end of playback.
	void drain(std::vector<float>& out) {
		if (!m_started) return;
		out.insert(out.end(), m_acc.begin(), m_acc.begin() + m_hs * m_ch);
		reset();
	}

	double latencySeconds() const {
		if (!m_rate) return 0;
		double frames = (double)(inEnd() - (long long)m_ana) + m_hs;
		return frames > 0 ? frames / m_rate : 0;
	}

private:
	long long inEnd() const { return m_inStart + (long long)(m_in.size() / (m_ch ? m_ch : 1)); }

	float mono(long long frame) const {
		const float* p = &m_in[(size_t)(frame - m_inStart) * m_ch];
		float s = 0; for (unsigned c = 0; c < m_ch; ++c) s += p[c];
		return s;
	}

	// Finds the start in [lo, hi] whose first half best matches the natural continuation at target.
	long long bestMatch(long long target, long long lo, long long hi) {
		const size_t len = m_hs;
		m_tmpl.resize(len / m_step + 1);
		size_t k = 0; double te = 0;
		for (size_t i = 0; i < len; i += m_step, ++k) { m_tmpl[k] = mono(target + (long long)i); te += m_tmpl[k] * m_tmpl[k]; }
		if (te < 1e-9) return std::clamp(target, lo, hi);
		long long best = std::clamp(target, lo, hi); double bestScore = -1e30;
		for (long long cand = lo; cand <= hi; cand += m_step) {
			double cc = 0, ce = 0; k = 0;
			for (size_t i = 0; i < len; i += m_step, ++k) {
				float v = mono(cand + (long long)i);
				cc += v * m_tmpl[k]; ce += v * v;
			}
			double score = cc / sqrt(ce + 1e-9);
			if (score > bestScore) { bestScore = score; best = cand; }
		}
		// Refine around the coarse best at full resolution.
		long long rlo = (std::max)(lo, best - (long long)m_step + 1), rhi = (std::min)(hi, best + (long long)m_step - 1);
		for (long long cand = rlo; cand <= rhi; ++cand) {
			if (cand == best) continue;
			double cc = 0, ce = 0; k = 0;
			for (size_t i = 0; i < len; i += m_step, ++k) {
				float v = mono(cand + (long long)i);
				cc += v * m_tmpl[k]; ce += v * v;
			}
			double score = cc / sqrt(ce + 1e-9);
			if (score > bestScore) { bestScore = score; best = cand; }
		}
		return best;
	}

	void trim() {
		long long keep = (std::min<long long>)((long long)m_ana - (long long)m_search, m_prev + (long long)m_hs) - 16;
		if (keep > m_inStart) {
			size_t drop = (size_t)(keep - m_inStart);
			if (drop > 8192) {
				m_in.erase(m_in.begin(), m_in.begin() + drop * m_ch);
				m_inStart = keep;
			}
		}
	}

	unsigned m_ch = 0, m_rate = 0;
	size_t m_n = 0, m_hs = 0, m_search = 0, m_step = 2;
	std::vector<float> m_win, m_in, m_acc, m_tmpl;
	long long m_inStart = 0, m_prev = -1;
	double m_ana = 0;
	bool m_started = false;
};
