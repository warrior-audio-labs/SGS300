#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

// Deterministic generated wavetable bank for SGS 300 (design §6):
// indices 0-4 Buchla tables 1-5, 5-7 Buchla memory A-C,
// 8-15 PPG-style tables 1-8, 16-23 Modern tables 1-8.
// No external data; every table is generated from fixed recipes/seeds
// with peak normalised to 0.89.

struct WavetableBank {
	static constexpr int TABLE_COUNT = 24;
	static constexpr int SAMPLES = 2048;

	float tables[TABLE_COUNT][SAMPLES];

	WavetableBank() {
		generate();
	}

	static uint32_t xorshift(uint32_t& s) {
		s ^= s << 13;
		s ^= s >> 17;
		s ^= s << 5;
		return s;
	}
	static float rand01(uint32_t& s) {
		return (float)(xorshift(s) >> 8) * (1.f / 16777216.f);
	}

	void normalize(int idx) {
		float peak = 0.f;
		for (int i = 0; i < SAMPLES; i++)
			peak = std::max(peak, std::fabs(tables[idx][i]));
		if (peak > 1e-9f) {
			float scale = 0.89f / peak;
			for (int i = 0; i < SAMPLES; i++)
				tables[idx][i] *= scale;
		}
	}

	void generate() {
		std::memset(tables, 0, sizeof(tables));
		const float twoPi = 2.f * (float)M_PI;
		// Buchla 1-5: additive sine series, decreasing harmonic richness.
		const float pows[5] = {2.2f, 1.6f, 1.2f, 0.9f, 0.65f};
		for (int t = 0; t < 5; t++) {
			for (int i = 0; i < SAMPLES; i++) {
				float phase = (float)i / (float)SAMPLES;
				float sum = 0.f;
				for (int n = 1; n <= 32; n++)
					sum += std::pow((float)n, -pows[t]) * std::sin(twoPi * (float)n * phase);
				tables[t][i] = sum;
			}
			normalize(t);
		}
		// Buchla memory A-C: seeded pseudo-random, smoothed, silent blocks.
		const float smoothAlpha[3] = {0.35f, 0.20f, 0.50f};
		const float silentStart[3] = {0.0f, 0.5f, 0.78f};
		const float silentLen[3] = {0.20f, 0.12f, 0.22f};
		for (int b = 0; b < 3; b++) {
			int idx = 5 + b;
			uint32_t seed = 0x9E3779B9u ^ (uint32_t)(0x1234567u * (uint32_t)(b + 1) * 2654435761u);
			if (seed == 0)
				seed = 1;
			float state = 0.f;
			for (int i = 0; i < SAMPLES; i++) {
				float r = rand01(seed) * 2.f - 1.f;
				state += smoothAlpha[b] * (r - state);
				tables[idx][i] = state;
			}
			int s0 = (int)(silentStart[b] * SAMPLES);
			int s1 = s0 + (int)(silentLen[b] * SAMPLES);
			for (int i = s0; i < s1 && i < SAMPLES; i++)
				tables[idx][i] = 0.f;
			normalize(idx);
		}
		// PPG-style 1-8: formant-emphasis additive tables.
		const float centres[8] = {1.f, 2.f, 3.f, 4.f, 6.f, 8.f, 12.f, 16.f};
		for (int t = 0; t < 8; t++) {
			int idx = 8 + t;
			for (int i = 0; i < SAMPLES; i++) {
				float phase = (float)i / (float)SAMPLES;
				float sum = 0.f;
				for (int n = 1; n <= 64; n++) {
					float oct = std::log2((float)n / centres[t]);
					float amp = std::exp(-0.5f * (oct / 0.7f) * (oct / 0.7f));
					if (n == 1)
						amp += 0.25f;
					sum += amp * std::sin(twoPi * (float)n * phase);
				}
				tables[idx][i] = sum;
			}
			normalize(idx);
		}
		// Modern 1: evolving harmonic decay, rotated phases.
		for (int i = 0; i < SAMPLES; i++) {
			float phase = (float)i / (float)SAMPLES;
			float sum = 0.f;
			for (int n = 1; n <= 48; n++)
				sum += std::pow((float)n, -0.8f) * std::sin(twoPi * (float)n * phase + 0.7f * (float)n);
			tables[16][i] = sum;
		}
		normalize(16);
		// Modern 2: high formant Gaussian centred at harmonic 24.
		for (int i = 0; i < SAMPLES; i++) {
			float phase = (float)i / (float)SAMPLES;
			float sum = 0.f;
			for (int n = 1; n <= 64; n++) {
				float oct = std::log2((float)n / 24.f);
				float amp = std::exp(-0.5f * (oct / 0.7f) * (oct / 0.7f)) + 0.1f / (float)n;
				sum += amp * std::sin(twoPi * (float)n * phase);
			}
			tables[17][i] = sum;
		}
		normalize(17);
		// Modern 3: smoothed pulse train, width 0.18.
		for (int i = 0; i < SAMPLES; i++) {
			float phase = (float)i / (float)SAMPLES;
			tables[18][i] = (phase < 0.18f) ? 1.f : -1.f;
		}
		for (int pass = 0; pass < 3; pass++) {
			float prev = tables[18][SAMPLES - 1];
			for (int i = 0; i < SAMPLES; i++) {
				float cur = tables[18][i];
				tables[18][i] = 0.25f * prev + 0.5f * cur + 0.25f * tables[18][(i + 1) % SAMPLES];
				prev = cur;
			}
		}
		normalize(18);
		// Modern 4: seeded noise cluster, harmonics 8-32.
		{
			uint32_t seed = 0x51F7A312u;
			float amps[33], phases[33];
			for (int n = 8; n <= 32; n++) {
				amps[n] = rand01(seed);
				phases[n] = rand01(seed) * twoPi;
			}
			for (int i = 0; i < SAMPLES; i++) {
				float phase = (float)i / (float)SAMPLES;
				float sum = 0.f;
				for (int n = 8; n <= 32; n++)
					sum += amps[n] * std::sin(twoPi * (float)n * phase + phases[n]);
				tables[19][i] = sum;
			}
			normalize(19);
		}
		// Modern 5: metallic bright, seeded phases.
		{
			uint32_t seed = 0xB5297A4Du;
			float phases[49];
			for (int n = 1; n <= 48; n++)
				phases[n] = rand01(seed) * twoPi;
			for (int i = 0; i < SAMPLES; i++) {
				float phase = (float)i / (float)SAMPLES;
				float sum = 0.f;
				for (int n = 1; n <= 48; n++)
					sum += std::pow((float)n, -0.5f) * std::sin(twoPi * (float)n * phase + phases[n]);
				tables[20][i] = sum;
			}
			normalize(20);
		}
		// Modern 6: soft analog, slight even harmonics.
		for (int i = 0; i < SAMPLES; i++) {
			float phase = (float)i / (float)SAMPLES;
			float sum = 0.f;
			for (int n = 1; n <= 32; n++) {
				float amp = std::pow((float)n, -2.f) * ((n % 2 == 0) ? 0.6f : 1.f);
				sum += amp * std::sin(twoPi * (float)n * phase);
			}
			tables[21][i] = sum;
		}
		normalize(21);
		// Modern 7: frozen tanh-distorted sine.
		for (int i = 0; i < SAMPLES; i++) {
			float phase = (float)i / (float)SAMPLES;
			tables[22][i] = std::tanh(3.f * std::sin(twoPi * phase));
		}
		normalize(22);
		// Modern 8: quadratic phase dispersion.
		for (int i = 0; i < SAMPLES; i++) {
			float phase = (float)i / (float)SAMPLES;
			float sum = 0.f;
			for (int n = 1; n <= 32; n++)
				sum += std::pow((float)n, -1.1f) * std::sin(twoPi * (float)n * phase + 0.15f * (float)(n * n));
			tables[23][i] = sum;
		}
		normalize(23);
	}

	bool isMemory(int idx) const { return idx >= 5 && idx <= 7; }

	// Normal lookup with wraparound interpolation. pos is 0..1.
	float sampleNormal(int idx, float pos) const {
		float x = pos * (float)SAMPLES;
		int i0 = (int)std::floor(x);
		float frac = x - (float)i0;
		int i1 = (i0 + 1) % SAMPLES;
		i0 = ((i0 % SAMPLES) + SAMPLES) % SAMPLES;
		return tables[idx][i0] * (1.f - frac) + tables[idx][i1] * frac;
	}

	// Memory lookup: 256-sample window whose start follows scan (0..1).
	float sampleMemory(int idx, float scan, float pos) const {
		float s = scan < 0.f ? 0.f : (scan > 1.f ? 1.f : scan);
		float start = s * (float)(SAMPLES - 256);
		float x = start + pos * 255.f;
		if (x < 0.f)
			x = 0.f;
		if (x > (float)(SAMPLES - 1))
			x = (float)(SAMPLES - 1);
		int i0 = (int)std::floor(x);
		float frac = x - (float)i0;
		int i1 = std::min(i0 + 1, SAMPLES - 1);
		return tables[idx][i0] * (1.f - frac) + tables[idx][i1] * frac;
	}
};
