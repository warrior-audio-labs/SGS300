#include "plugin.hpp"
#include "WavetableBank.hpp"
#include <algorithm>
#include <cmath>

static inline float clampf(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }
static inline float sanitizef(float v) { return std::isfinite(v) ? v : 0.f; }

static const char* NOTE_NAMES[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
static const char* TABLE_LABELS[24] = {
	"Buchla table 1", "Buchla table 2", "Buchla table 3", "Buchla table 4", "Buchla table 5",
	"Buchla memory A", "Buchla memory B", "Buchla memory C",
	"PPG table 1", "PPG table 2", "PPG table 3", "PPG table 4", "PPG table 5", "PPG table 6", "PPG table 7", "PPG table 8",
	"Modern table 1", "Modern table 2", "Modern table 3", "Modern table 4", "Modern table 5", "Modern table 6", "Modern table 7", "Modern table 8"
};

static float discreteWave(float phase, int shape) {
	switch (shape) {
		case 0: return 2.f * phase - 1.f;                    // Sawtooth
		case 1: return phase < 0.5f ? 1.f : -1.f;            // Square
		default: return phase < 0.5f ? (4.f * phase - 1.f) : (3.f - 4.f * phase); // Triangle
	}
}

struct SGS300 : Module {
	enum ParamId {
		P_FREQ, P_FINE, P_AUDIO_AMT, P_PITCH_ATTEN,
		GREEN_SEL, RED_SEL, MORPH_AMT, MORPH_ATTEN, WARP_AMT, WARP_ATTEN, SKEW_G, SKEW_R,
		M_FREQ, M_FINE, M_RANGE, M_SHAPE, M_AUDIO_AMT, M_PITCH_ATTEN,
		MOD_PITCH, MOD_WARP, MOD_MORPH, MOD_INDEX_AMT, MOD_INDEX_ATTEN, SYNC_MODE,
		PARAMS_LEN
	};
	enum InputId {
		P_PITCH_CV, P_AUDIO_FM, GREEN_CV, RED_CV, MORPH_CV, WARP_CV,
		M_PITCH_CV, M_AUDIO_FM, INDEX_CV, SYNC_TRIG,
		INPUTS_LEN
	};
	enum OutputId { P_OUT, M_OUT, OUTPUTS_LEN };
	enum LightId { LIGHTS_LEN };

	float principalPhase = 0.f;
	float modPhase = 0.f;
	bool prevSyncTrig = false;
	float principalDisplaySemi = -24.f;
	float trackHzSnapshot = 110.f;
	int greenTableEff = 0;
	int redTableEff = 0;
	float principalScanEff = 0.f;
	float redScanEff = 0.f;

	int intParam(int id, int lo, int hi) {
		return clamp((int)std::round(sanitizef(params[id].getValue())), lo, hi);
	}
	float bipolarParam(int id) { return clampf(sanitizef(params[id].getValue()), -1.f, 1.f); }

	struct PrincipalFreqQuantity : ParamQuantity {
		float baseHz() {
			float v = clampf(sanitizef(getValue()), 0.f, 1.f);
			return 27.f * std::pow(7040.f / 27.f, v);
		}
		float displaySemi() {
			auto* m = dynamic_cast<SGS300*>(module);
			return m ? m->principalDisplaySemi : 12.f * std::log2(baseHz() / 440.f);
		}
		std::string getDisplayValueString() override {
			float semi = sanitizef(displaySemi());
			float midiF = 69.f + semi;
			int nearest = (int)std::floor(midiF + 0.5f);
			int cents = (int)std::round((midiF - (float)nearest) * 100.f);
			int nn = ((nearest % 12) + 12) % 12;
			int oct = (int)std::floor((float)nearest / 12.f) - 1;
			float hz = 440.f * std::pow(2.f, semi / 12.f);
			if (cents == 0)
				return string::f("%s%d %.3g Hz", NOTE_NAMES[nn], oct, (double)hz);
			return string::f("%s%d %+d cents %.3g Hz", NOTE_NAMES[nn], oct, cents, (double)hz);
		}
		float getDisplayValue() override {
			return 440.f * std::pow(2.f, sanitizef(displaySemi()) / 12.f);
		}
		void setDisplayValue(float hz) override {
			float h = clampf(sanitizef(hz), 27.f, 7040.f);
			setValue(clampf(std::log(h / 27.f) / std::log(7040.f / 27.f), 0.f, 1.f));
		}
	};

	struct ModFreqQuantity : ParamQuantity {
		float norm() { return clampf(sanitizef(getValue()), 0.f, 1.f); }
		int range() {
			auto* m = dynamic_cast<SGS300*>(module);
			return m ? m->intParam(M_RANGE, 0, 2) : 0;
		}
		float fineCents() {
			auto* m = dynamic_cast<SGS300*>(module);
			return m ? clampf(sanitizef(m->params[M_FINE].getValue()), -100.f, 100.f) : 0.f;
		}
		float pitchCvSemi() {
			auto* m = dynamic_cast<SGS300*>(module);
			if (!m || !m->inputs[M_PITCH_CV].isConnected())
				return 0.f;
			float att = clampf(sanitizef(m->params[M_PITCH_ATTEN].getValue()), -1.f, 1.f);
			return att * clampf(sanitizef(m->inputs[M_PITCH_CV].getVoltage()), -10.f, 10.f) * 12.f;
		}
		float displayHzOrSemi() {
			float v = norm();
			int r = range();
			if (r == 2)
				return (v - 0.5f) * 48.f + fineCents() / 100.f + pitchCvSemi();
			float hz = (r == 0) ? 0.25f * std::pow(256.f, v) : 27.f * std::pow(7040.f / 27.f, v);
			hz *= std::pow(2.f, fineCents() / 1200.f);
			float semi = 12.f * std::log2(hz / 440.f) + pitchCvSemi();
			return 440.f * std::pow(2.f, semi / 12.f);
		}
		std::string getDisplayValueString() override {
			if (range() == 2) {
				int totalCents = (int)std::round(sanitizef(displayHzOrSemi()) * 100.f);
				int semis = totalCents / 100;
				int cents = totalCents - semis * 100;
				if (cents == 0)
					return string::f("%+d semitones", semis);
				return string::f("%+d semitones %+d cents", semis, cents);
			}
			return string::f("%.3g Hz", (double)displayHzOrSemi());
		}
		float getDisplayValue() override { return displayHzOrSemi(); }
		void setDisplayValue(float v) override {
			if (range() == 2) {
				setValue(clampf(sanitizef(v) / 48.f + 0.5f, 0.f, 1.f));
			} else {
				float hz = clampf(sanitizef(v), range() == 0 ? 0.25f : 27.f, range() == 0 ? 64.f : 7040.f);
				float ratio = (range() == 0) ? (hz / 0.25f) : (hz / 27.f);
				float span = (range() == 0) ? 256.f : (7040.f / 27.f);
				setValue(clampf(std::log(ratio) / std::log(span), 0.f, 1.f));
			}
		}
	};

	struct TableSelectQuantity : ParamQuantity {
		int effIndex() {
			auto* m = dynamic_cast<SGS300*>(module);
			if (!m)
				return clamp((int)std::round(sanitizef(getValue())), 0, 23);
			return (paramId == GREEN_SEL) ? m->greenTableEff : m->redTableEff;
		}
		std::string getDisplayValueString() override {
			return TABLE_LABELS[clamp(effIndex(), 0, 23)];
		}
		float getDisplayValue() override { return (float)effIndex(); }
		void setDisplayValue(float v) override {
			setValue(clampf(std::round(sanitizef(v)), 0.f, 23.f));
		}
	};

	struct AudioAmtQuantity : ParamQuantity {
		std::string getDisplayValueString() override {
			auto* m = dynamic_cast<SGS300*>(module);
			if (m) {
				if (paramId == P_AUDIO_AMT && m->greenTableEff >= 5 && m->greenTableEff <= 7)
					return string::f("Table scan %d%%", (int)std::round(m->principalScanEff * 100.f));
				if (paramId == M_AUDIO_AMT && m->redTableEff >= 5 && m->redTableEff <= 7)
					return string::f("Table scan %d%%", (int)std::round(m->redScanEff * 100.f));
			}
			return string::f("%d%%", (int)std::round(clampf(sanitizef(getValue()), -1.f, 1.f) * 100.f));
		}
	};

	static const WavetableBank& sharedBank() {
		static const WavetableBank b;
		return b;
	}

	SGS300() {
		(void)sharedBank(); // generate once on the UI thread, never on the audio thread
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
		configParam<PrincipalFreqQuantity>(P_FREQ, 0.f, 1.f, 0.2523f, "Principal frequency");
		configParam(P_FINE, -100.f, 100.f, 0.f, "Principal fine tune", " cents");
		configParam<AudioAmtQuantity>(P_AUDIO_AMT, -1.f, 1.f, 0.f, "Principal audio FM amount", "%", -100.f, 100.f);
		configParam(P_PITCH_ATTEN, -1.f, 1.f, 1.f, "Principal pitch CV attenuverter", "%", -100.f, 100.f);

		configParam<TableSelectQuantity>(GREEN_SEL, 0.f, 23.f, 0.f, "Green table selector");
		configParam<TableSelectQuantity>(RED_SEL, 0.f, 23.f, 0.f, "Red table selector");
		getParamQuantity(GREEN_SEL)->snapEnabled = true;
		getParamQuantity(RED_SEL)->snapEnabled = true;
		configParam(MORPH_AMT, -1.f, 1.f, 0.f, "Morph amount", "%", -100.f, 100.f);
		configParam(MORPH_ATTEN, -1.f, 1.f, 1.f, "Morph CV attenuverter", "%", -100.f, 100.f);
		configParam(WARP_AMT, 0.f, 1.f, 0.5f, "Warp amount", "%", 0.f, 100.f);
		configParam(WARP_ATTEN, -1.f, 1.f, 1.f, "Warp CV attenuverter", "%", -100.f, 100.f);
		configSwitch(SKEW_G, 0.f, 1.f, 0.f, "Memory Skew Green", {"Off", "On"});
		configSwitch(SKEW_R, 0.f, 1.f, 0.f, "Memory Skew Red", {"Off", "On"});
		paramQuantities[SKEW_G]->randomizeEnabled = false;
		paramQuantities[SKEW_R]->randomizeEnabled = false;

		configParam<ModFreqQuantity>(M_FREQ, 0.f, 1.f, 0.5f, "Modulation frequency");
		configParam(M_FINE, -100.f, 100.f, 0.f, "Modulation fine tune", " cents");
		configSwitch(M_RANGE, 0.f, 2.f, 0.f, "Modulation range", {"Low", "High", "Track"});
		configSwitch(M_SHAPE, 0.f, 2.f, 2.f, "Modulation waveshape", {"Sawtooth", "Square", "Triangle"});
		configParam<AudioAmtQuantity>(M_AUDIO_AMT, -1.f, 1.f, 0.f, "Modulation audio FM amount", "%", -100.f, 100.f);
		configParam(M_PITCH_ATTEN, -1.f, 1.f, 1.f, "Modulation pitch CV attenuverter", "%", -100.f, 100.f);
		paramQuantities[M_RANGE]->randomizeEnabled = false;
		paramQuantities[M_SHAPE]->randomizeEnabled = false;

		configSwitch(MOD_PITCH, 0.f, 1.f, 0.f, "Mod pitch", {"Off", "On"});
		configSwitch(MOD_WARP, 0.f, 1.f, 0.f, "Mod warp", {"Off", "On"});
		configSwitch(MOD_MORPH, 0.f, 1.f, 0.f, "Mod morph", {"Off", "On"});
		configSwitch(SYNC_MODE, 0.f, 2.f, 0.f, "Sync mode", {"Off", "Soft", "Hard"});
		configParam(MOD_INDEX_AMT, 0.f, 1.f, 0.f, "Mod index amount", "%", 0.f, 100.f);
		configParam(MOD_INDEX_ATTEN, -1.f, 1.f, 1.f, "Mod index CV attenuverter", "%", -100.f, 100.f);
		paramQuantities[MOD_PITCH]->randomizeEnabled = false;
		paramQuantities[MOD_WARP]->randomizeEnabled = false;
		paramQuantities[MOD_MORPH]->randomizeEnabled = false;
		paramQuantities[SYNC_MODE]->randomizeEnabled = false;

		configInput(P_PITCH_CV, "Principal pitch CV input, 1 volt per octave");
		configInput(P_AUDIO_FM, "Principal audio FM input");
		configInput(GREEN_CV, "Green table CV input");
		configInput(RED_CV, "Red table CV input");
		configInput(MORPH_CV, "Morph CV input");
		configInput(WARP_CV, "Warp CV input");
		configInput(M_PITCH_CV, "Modulation pitch CV input, 1 volt per octave");
		configInput(M_AUDIO_FM, "Modulation audio FM input");
		configInput(INDEX_CV, "Mod index CV input");
		configInput(SYNC_TRIG, "Sync trigger input");

		configOutput(P_OUT, "Principal output");
		configOutput(M_OUT, "Modulation oscillator output");
	}

	void onReset(const Module::ResetEvent& e) override {
		Module::onReset(e);
		principalPhase = 0.f;
		modPhase = 0.f;
		prevSyncTrig = false;
		principalDisplaySemi = -24.f;
		trackHzSnapshot = 110.f;
		greenTableEff = 0;
		redTableEff = 0;
		principalScanEff = 0.f;
		redScanEff = 0.f;
		params[SKEW_G].setValue(0.f);
		params[SKEW_R].setValue(0.f);
	}

	int tableIndexFromCv(int baseParam, int cvInput) {
		if (!inputs[cvInput].isConnected())
			return intParam(baseParam, 0, 23);
		float v = clampf(sanitizef(inputs[cvInput].getVoltage()), 0.f, 10.f);
		return clamp((int)std::floor(v / 10.f * 24.f), 0, 23);
	}

	void process(const ProcessArgs& args) override {
		const WavetableBank& bank = sharedBank();

		float dt = sanitizef(args.sampleTime);
		if (dt < 0.f)
			dt = 0.f;

		greenTableEff = tableIndexFromCv(GREEN_SEL, GREEN_CV);
		redTableEff = tableIndexFromCv(RED_SEL, RED_CV);
		bool greenMem = bank.isMemory(greenTableEff);
		bool redMem = bank.isMemory(redTableEff);
		params[SKEW_G].setValue(greenMem ? 1.f : 0.f);
		params[SKEW_R].setValue(redMem ? 1.f : 0.f);

		float indexEff = clampf(sanitizef(params[MOD_INDEX_AMT].getValue()) +
			(inputs[INDEX_CV].isConnected() ? bipolarParam(MOD_INDEX_ATTEN) * clampf(sanitizef(inputs[INDEX_CV].getVoltage()), -10.f, 10.f) / 10.f : 0.f), 0.f, 1.f);
		int modShape = intParam(M_SHAPE, 0, 2);
		float modNormPrev = discreteWave(modPhase, modShape);

		// Principal pitch.
		float pFreqV = clampf(sanitizef(params[P_FREQ].getValue()), 0.f, 1.f);
		float pBaseSemi = 12.f * std::log2((27.f * std::pow(7040.f / 27.f, pFreqV)) / 440.f);
		float pFineSemi = clampf(sanitizef(params[P_FINE].getValue()), -100.f, 100.f) / 100.f;
		float pPitchSemi = inputs[P_PITCH_CV].isConnected()
			? bipolarParam(P_PITCH_ATTEN) * clampf(sanitizef(inputs[P_PITCH_CV].getVoltage()), -10.f, 10.f) * 12.f : 0.f;
		float pAudioSemi = greenMem ? 0.f : bipolarParam(P_AUDIO_AMT) * clampf(sanitizef(inputs[P_AUDIO_FM].getVoltage()) / 10.f, -1.f, 1.f) * 24.f;
		principalDisplaySemi = pBaseSemi + pFineSemi + pPitchSemi;
		float internalPitchSemi = (sanitizef(params[MOD_PITCH].getValue()) > 0.5f) ? indexEff * modNormPrev * 12.f : 0.f;
		float pTotalSemi = principalDisplaySemi + pAudioSemi + internalPitchSemi;
		float pFreq = 440.f * std::pow(2.f, pTotalSemi / 12.f);
		if (!std::isfinite(pFreq) || pFreq < 0.f)
			pFreq = 0.f;
		float prevPrincipalPhase = principalPhase;
		principalPhase += pFreq * dt;
		bool principalWrapped = principalPhase >= 1.f;
		principalPhase -= std::floor(principalPhase);

		// Modulation pitch.
		float mFreqV = clampf(sanitizef(params[M_FREQ].getValue()), 0.f, 1.f);
		float mFineSemi = clampf(sanitizef(params[M_FINE].getValue()), -100.f, 100.f) / 100.f;
		int mRange = intParam(M_RANGE, 0, 2);
		float mSemi;
		if (mRange == 2) {
			mSemi = 12.f * std::log2(trackHzSnapshot / 440.f) + (mFreqV - 0.5f) * 48.f + mFineSemi;
		} else {
			float baseHz = (mRange == 0) ? 0.25f * std::pow(256.f, mFreqV) : 27.f * std::pow(7040.f / 27.f, mFreqV);
			mSemi = 12.f * std::log2(baseHz / 440.f) + mFineSemi;
		}
		if (inputs[M_PITCH_CV].isConnected())
			mSemi += bipolarParam(M_PITCH_ATTEN) * clampf(sanitizef(inputs[M_PITCH_CV].getVoltage()), -10.f, 10.f) * 12.f;
		if (!redMem)
			mSemi += bipolarParam(M_AUDIO_AMT) * clampf(sanitizef(inputs[M_AUDIO_FM].getVoltage()) / 10.f, -1.f, 1.f) * 24.f;
		float mFreq = 440.f * std::pow(2.f, mSemi / 12.f);
		if (!std::isfinite(mFreq) || mFreq < 0.f)
			mFreq = 0.f;

		int syncMode = intParam(SYNC_MODE, 0, 2);
		bool syncTrigGate = sanitizef(inputs[SYNC_TRIG].getVoltage()) >= 1.f;
		bool syncTrigEdge = syncTrigGate && !prevSyncTrig;
		prevSyncTrig = syncTrigGate;

		if (syncMode == 1) {
			float err = prevPrincipalPhase - modPhase;
			err -= std::floor(err + 0.5f);
			float k = 1.f - std::exp(-dt / 0.02f);
			modPhase += err * k;
			modPhase -= std::floor(modPhase);
		}
		modPhase += mFreq * dt;
		modPhase -= std::floor(modPhase);
		if (syncMode == 2 && (principalWrapped || syncTrigEdge))
			modPhase = 0.f;
		float modNorm = discreteWave(modPhase, modShape);

		// Memory scan positions.
		principalScanEff = greenMem ? clampf((bipolarParam(P_AUDIO_AMT) + 1.f) * 0.5f +
			(inputs[P_AUDIO_FM].isConnected() ? clampf(sanitizef(inputs[P_AUDIO_FM].getVoltage()) / 10.f, -1.f, 1.f) * 0.5f : 0.f), 0.f, 1.f) : 0.f;
		redScanEff = redMem ? clampf((bipolarParam(M_AUDIO_AMT) + 1.f) * 0.5f +
			(inputs[M_AUDIO_FM].isConnected() ? clampf(sanitizef(inputs[M_AUDIO_FM].getVoltage()) / 10.f, -1.f, 1.f) * 0.5f : 0.f), 0.f, 1.f) : 0.f;

		// Morph and Warp effective values.
		float morph = clampf(sanitizef(params[MORPH_AMT].getValue()) +
			(inputs[MORPH_CV].isConnected() ? bipolarParam(MORPH_ATTEN) * clampf(sanitizef(inputs[MORPH_CV].getVoltage()), -10.f, 10.f) / 10.f : 0.f) +
			(sanitizef(params[MOD_MORPH].getValue()) > 0.5f ? indexEff * modNormPrev : 0.f), -1.f, 1.f);
		float warp = clampf(sanitizef(params[WARP_AMT].getValue()) +
			(inputs[WARP_CV].isConnected() ? bipolarParam(WARP_ATTEN) * clampf(sanitizef(inputs[WARP_CV].getVoltage()), -10.f, 10.f) / 10.f : 0.f) +
			(sanitizef(params[MOD_WARP].getValue()) > 0.5f ? indexEff * modNormPrev : 0.f), 0.f, 1.5f);

		float sine = std::sin(2.f * (float)M_PI * principalPhase);
		float pos = clampf((sine * warp + 1.f) * 0.5f, 0.f, 1.f);
		float greenSample = greenMem ? bank.sampleMemory(greenTableEff, principalScanEff, pos) : bank.sampleNormal(greenTableEff, pos);
		float redSample = redMem ? bank.sampleMemory(redTableEff, redScanEff, pos) : bank.sampleNormal(redTableEff, pos);
		float gw = (1.f - morph) * 0.5f;
		float rw = (1.f + morph) * 0.5f;
		float principal = greenSample * gw + redSample * rw;
		outputs[P_OUT].setVoltage(clampf(principal * 5.f, -10.f, 10.f));
		outputs[M_OUT].setVoltage(clampf(modNorm * 5.f, -10.f, 10.f));

		trackHzSnapshot = 440.f * std::pow(2.f, principalDisplaySemi / 12.f);
		if (!std::isfinite(trackHzSnapshot) || trackHzSnapshot <= 0.f)
			trackHzSnapshot = 110.f;
	}
};

struct SGS300Widget : ModuleWidget {
	SGS300Widget(SGS300* module) {
		setModule(module);
		setPanel(createPanel(asset::plugin(pluginInstance, "res/SGS300.svg")));

		addChild(createWidget<ScrewSilver>(Vec(RACK_GRID_WIDTH, 0)));
		addChild(createWidget<ScrewSilver>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, 0)));
		addChild(createWidget<ScrewSilver>(Vec(RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));
		addChild(createWidget<ScrewSilver>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));

		// Panel redesign (2026-12-12, Chunk 9): slot order reordered so each
		// CV trio starts at column 1 and pitch attenuverters sit immediately
		// after their CV inputs; Skew switches beside their Green/Red selectors.
		// Creation order = panel order within each half.
		auto LP = [](int slot) { return Vec(35.f + (float)(slot % 3) * 70.f, 48.f + (float)(slot / 3) * 52.f); };
		auto RP = [](int slot) { return Vec(245.f + (float)(slot % 3) * 70.f, 48.f + (float)(slot / 3) * 52.f); };
		int L = 0, R = 0;
		addParam(createParamCentered<RoundBlackKnob>(LP(L++), module, SGS300::P_FREQ));
		addParam(createParamCentered<RoundBlackKnob>(LP(L++), module, SGS300::P_FINE));
		addInput(createInputCentered<PJ301MPort>(LP(L++), module, SGS300::P_PITCH_CV));
		addParam(createParamCentered<RoundBlackKnob>(LP(L++), module, SGS300::P_PITCH_ATTEN));
		addInput(createInputCentered<PJ301MPort>(LP(L++), module, SGS300::P_AUDIO_FM));
		addParam(createParamCentered<RoundBlackKnob>(LP(L++), module, SGS300::P_AUDIO_AMT));
		addParam(createParamCentered<RoundBlackSnapKnob>(LP(L++), module, SGS300::GREEN_SEL));
		addInput(createInputCentered<PJ301MPort>(LP(L++), module, SGS300::GREEN_CV));
		addParam(createParamCentered<CKSS>(LP(L++), module, SGS300::SKEW_G));
		addParam(createParamCentered<RoundBlackSnapKnob>(LP(L++), module, SGS300::RED_SEL));
		addInput(createInputCentered<PJ301MPort>(LP(L++), module, SGS300::RED_CV));
		addParam(createParamCentered<CKSS>(LP(L++), module, SGS300::SKEW_R));
		addParam(createParamCentered<RoundBlackKnob>(LP(L++), module, SGS300::MORPH_AMT));
		addInput(createInputCentered<PJ301MPort>(LP(L++), module, SGS300::MORPH_CV));
		addParam(createParamCentered<RoundBlackKnob>(LP(L++), module, SGS300::MORPH_ATTEN));
		addParam(createParamCentered<RoundBlackKnob>(LP(L++), module, SGS300::WARP_AMT));
		addInput(createInputCentered<PJ301MPort>(LP(L++), module, SGS300::WARP_CV));
		addParam(createParamCentered<RoundBlackKnob>(LP(L++), module, SGS300::WARP_ATTEN));

		addParam(createParamCentered<RoundBlackKnob>(RP(R++), module, SGS300::M_FREQ));
		addParam(createParamCentered<RoundBlackKnob>(RP(R++), module, SGS300::M_FINE));
		addParam(createParamCentered<CKSS>(RP(R++), module, SGS300::M_RANGE));
		addParam(createParamCentered<CKSS>(RP(R++), module, SGS300::M_SHAPE));
		addInput(createInputCentered<PJ301MPort>(RP(R++), module, SGS300::M_PITCH_CV));
		addParam(createParamCentered<RoundBlackKnob>(RP(R++), module, SGS300::M_PITCH_ATTEN));
		addInput(createInputCentered<PJ301MPort>(RP(R++), module, SGS300::M_AUDIO_FM));
		addParam(createParamCentered<RoundBlackKnob>(RP(R++), module, SGS300::M_AUDIO_AMT));
		addParam(createParamCentered<CKSS>(RP(R++), module, SGS300::MOD_PITCH));
		addParam(createParamCentered<CKSS>(RP(R++), module, SGS300::MOD_WARP));
		addParam(createParamCentered<CKSS>(RP(R++), module, SGS300::MOD_MORPH));
		addParam(createParamCentered<RoundBlackKnob>(RP(R++), module, SGS300::MOD_INDEX_AMT));
		addInput(createInputCentered<PJ301MPort>(RP(R++), module, SGS300::INDEX_CV));
		addParam(createParamCentered<RoundBlackKnob>(RP(R++), module, SGS300::MOD_INDEX_ATTEN));
		addParam(createParamCentered<CKSS>(RP(R++), module, SGS300::SYNC_MODE));
		addInput(createInputCentered<PJ301MPort>(RP(R++), module, SGS300::SYNC_TRIG));

		addOutput(createOutputCentered<PJ301MPort>(Vec(105.f, 352.f), module, SGS300::P_OUT));
		addOutput(createOutputCentered<PJ301MPort>(Vec(315.f, 352.f), module, SGS300::M_OUT));
	}
};

Model* modelSGS300 = createModel<SGS300, SGS300Widget>("SGS300");
