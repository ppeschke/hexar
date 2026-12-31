#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <xaudio2.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <fstream>
#include <future>
#include <random>
#include <string>
#include <vector>
#include "audio.h"
#include "common.h"
using namespace std;

#pragma comment(lib, "xaudio2.lib")

namespace client
{
namespace
{
	// How loud each sound is at its peak, where 1 is as loud as it can get.
	const float BLIP_VOLUME = 0.025f;	// the loudest; each one is somewhat quieter
	const float PAD_VOLUME = 0.02f;	// the chords under the blips
	const float HOVER_VOLUME = 0.02f;
	const float PURCHASE_VOLUME = 0.06f;
	const float DESTROYED_VOLUME = 0.125f;

	// Seconds of silence between the background's blips
	const float SHORTEST_WAIT = 2.5f;
	const float LONGEST_WAIT = 8.0f;

	// Seconds from one chord to the next. Each fades in while the one before it fades out.
	const float SHORTEST_CHORD = 8.0f;
	const float LONGEST_CHORD = 13.0f;
	const float CHORD_FADE_IN = 4.0f;
	const float CHORD_FADE_OUT = 6.0f;

	const char* const VOLUME_FILE = "HexarSound.txt";	// the percentage, then "muted" if it is
	const float SAVE_DELAY = 1.0f;	// so turning the wheel doesn't write the file at every step

	const int SAMPLE_RATE = 48000;
	const int VOICES = 16;	// how many sounds can play at once
	const float TWO_PI = 6.2831853f;

	typedef vector<float> Mono;
	typedef vector<float> Stereo;	// left, right, left, right...

	struct Voice
	{
		IXAudio2SourceVoice* source = nullptr;
		Stereo playing;	// has to stay as it is until the voice is done with it
	};

	IXAudio2* engine = nullptr;
	IXAudio2MasteringVoice* output = nullptr;
	Voice voices[VOICES];
	bool comStarted = false;

	Stereo hoverSound, purchaseSound, destroyedSound;
	struct Chord
	{
		Stereo sound;
		float seconds = 0.0f;	// until the next one starts
	};
	future<Chord> nextChord;	// made on another thread, because it takes too long to do between two frames
	float untilChord = 0.0f;
	int lastChord = -1;
	float untilBlip = 0.0f;
	int volume = 100;
	bool muted = false;
	float untilSave = 0.0f;	// 0 when there's nothing to save
	mt19937 dice{ random_device{}() };

	float Random(float low, float high)
	{
		return uniform_real_distribution<float>(low, high)(dice);
	}

	// Fades the last hundredth of a second, so a sound never ends in a click.
	void FadeEnd(Mono& sound)
	{
		size_t fade = min(sound.size(), static_cast<size_t>(SAMPLE_RATE / 100));
		for (size_t i = 0; i < fade; ++i)
			sound[sound.size() - 1 - i] *= static_cast<float>(i) / fade;
	}

	// A soft tone that slides from one pitch to another and dies away. The times are in seconds:
	// `slide` and `decay` are how long it takes to get about two thirds of the way.
	Mono Tone(float fromHz, float toHz, float slide, float attack, float decay)
	{
		Mono sound(static_cast<size_t>((attack + decay * 6) * SAMPLE_RATE));
		float phase = 0.0f;
		for (size_t i = 0; i < sound.size(); ++i)
		{
			float t = static_cast<float>(i) / SAMPLE_RATE;
			float loudness = min(t / attack, 1.0f) * exp(-t / decay);
			sound[i] = loudness * (sin(phase) + 0.12f * sin(2 * phase));
			phase += TWO_PI * (toHz + (fromHz - toHz) * exp(-t / slide)) / SAMPLE_RATE;
			if (phase > TWO_PI)
				phase -= TWO_PI;
		}
		FadeEnd(sound);
		return sound;
	}

	// Makes it duller: higher pitches than this get quieter.
	void Soften(Mono& sound, float hz)
	{
		float amount = 1.0f - exp(-TWO_PI * hz / SAMPLE_RATE);
		float last = 0.0f;
		for (float& sample : sound)
			sample = last += amount * (sample - last);
	}

	// Mixes a sound in, starting at `seconds`. side goes from 0, all the way left, to 1, all the way right.
	void Mix(Stereo& into, const Mono& sound, float seconds, float volume, float side)
	{
		size_t start = static_cast<size_t>(seconds * SAMPLE_RATE);
		if (into.size() < (start + sound.size()) * 2)
			into.resize((start + sound.size()) * 2);
		float left = volume * cos(side * TWO_PI / 4), right = volume * sin(side * TWO_PI / 4);
		for (size_t i = 0; i < sound.size(); ++i)
		{
			into[(start + i) * 2] += left * sound[i];
			into[(start + i) * 2 + 1] += right * sound[i];
		}
	}

	void SetPeak(Stereo& sound, float peak)
	{
		float loudest = 0.0f;
		for (float sample : sound)
			loudest = max(loudest, fabs(sample));
		if (loudest > 0.0f)
			for (float& sample : sound)
				sample *= peak / loudest;
	}

	// One blip of the background: like a drop falling in a cave, but electronic, sometimes with a few
	// faint echoes. No two are the same.
	Stereo MakeBlip()
	{
		// C, D, E, G and A: any two of them sound fine together, and with every chord in PrepareChord
		static const float scale[] = { 0.0f, 2.0f, 4.0f, 7.0f, 9.0f };
		float note = scale[uniform_int_distribution<int>(0, 4)(dice)] + 12.0f * uniform_int_distribution<int>(0, 1)(dice);
		float hz = 523.25f * pow(2.0f, note / 12.0f);

		Mono sound;
		float kind = Random(0.0f, 1.0f);
		if (kind < 0.5f)		// a drop: the pitch jumps up
			sound = Tone(hz * 0.55f, hz, 0.025f, 0.004f, Random(0.05f, 0.09f));
		else if (kind < 0.8f)	// a beep
			sound = Tone(hz, hz, 1.0f, 0.012f, Random(0.08f, 0.16f));
		else					// a boop: low, and the pitch sinks
			sound = Tone(hz * 0.375f, hz * 0.25f, 0.06f, 0.01f, Random(0.12f, 0.2f));

		Stereo blip;
		float side = Random(0.2f, 0.8f), gap = Random(0.18f, 0.3f), volume = 1.0f;
		static const int echoCounts[] = { 0, 2, 3 };	// equally likely
		const int echoes = echoCounts[uniform_int_distribution<int>(0, 2)(dice)];
		for (int echo = 0; echo <= echoes; ++echo)	// the first is the blip itself
		{
			Mix(blip, sound, echo * gap, volume, side);
			Soften(sound, 2200.0f);
			volume *= 0.35f;
			side = 1.0f - side;
		}
		SetPeak(blip, BLIP_VOLUME * Random(0.4f, 1.0f));
		return blip;
	}

	// A soft keyboard pad holding a few notes, in semitones from the C below middle C.
	Chord MakeChord(const vector<int>& notes, float seconds)
	{
		static const float harmonics[] = { 1.0f, 0.3f, 0.1f };
		static const float detune[] = { 0.9978f, 1.0f, 1.0023f };	// three of each, slightly apart, make it wide and warm
		static const float sides[] = { 0.15f, 0.5f, 0.85f };
		Chord chord;
		chord.seconds = seconds;
		const size_t length = static_cast<size_t>((seconds + CHORD_FADE_OUT) * SAMPLE_RATE);
		chord.sound.resize(length * 2);
		for (size_t n = 0; n < notes.size(); ++n)
		{
			const float hz = 130.8128f * pow(2.0f, notes[n] / 12.0f);
			for (int h = 0; h < 3; ++h)
			{
				for (int d = 0; d < 3; ++d)
				{
					const float left = harmonics[h] * cos(sides[d] * TWO_PI / 4), right = harmonics[h] * sin(sides[d] * TWO_PI / 4);
					// A point going around a circle, which is much quicker than working out every sine.
					const double step = 6.283185307179586 * hz * (h + 1) * detune[d] / SAMPLE_RATE;
					const double turnX = cos(step), turnY = sin(step), start = 2.4 * (n * 9 + h * 3 + d);
					double x = cos(start), y = sin(start);
					for (size_t i = 0; i < length; ++i)
					{
						chord.sound[i * 2] += left * static_cast<float>(y);
						chord.sound[i * 2 + 1] += right * static_cast<float>(y);
						const double nextX = x * turnX - y * turnY;
						y = x * turnY + y * turnX;
						x = nextX;
					}
				}
			}
		}
		SetPeak(chord.sound, PAD_VOLUME);
		for (size_t i = 0; i < length; ++i)
		{
			const float t = static_cast<float>(i) / SAMPLE_RATE;
			const float in = sin(min(t / CHORD_FADE_IN, 1.0f) * TWO_PI / 4);
			const float out = sin(clamp((seconds + CHORD_FADE_OUT - t) / CHORD_FADE_OUT, 0.0f, 1.0f) * TWO_PI / 4);
			chord.sound[i * 2] *= in * in * out * out;
			chord.sound[i * 2 + 1] *= in * in * out * out;
		}
		return chord;
	}

	// Picks the next chord at random, never the same one twice in a row, and starts making it.
	void PrepareChord()
	{
		// All in C major. None of them has a B, which would grate against the blips' C.
		static const vector<int> chords[] = {
			{ 0, 7, 16, 19, 26 },	// C with a D on top
			{ -3, 4, 12, 16, 19 },	// A minor 7
			{ -7, 5, 9, 16, 19 },	// F major 9
			{ 2, 9, 12, 17, 21 },	// D minor 7
			{ -5, 7, 12, 14, 21 },	// G, with C and A instead of the B
		};
		const int count = static_cast<int>(size(chords));
		int pick = uniform_int_distribution<int>(0, count - 1)(dice);
		if (pick == lastChord)
			pick = (pick + uniform_int_distribution<int>(1, count - 1)(dice)) % count;
		lastChord = pick;
		nextChord = async(launch::async, MakeChord, chords[pick], Random(SHORTEST_CHORD, LONGEST_CHORD));
	}

	// A tiny tick
	Stereo MakeHover()
	{
		Stereo sound;
		Mix(sound, Tone(900.0f, 1250.0f, 0.008f, 0.003f, 0.012f), 0.0f, 1.0f, 0.5f);
		SetPeak(sound, HOVER_VOLUME);
		return sound;
	}

	// Two notes going up
	Stereo MakePurchase()
	{
		Stereo sound;
		Mix(sound, Tone(659.25f, 659.25f, 1.0f, 0.005f, 0.07f), 0.0f, 0.8f, 0.45f);
		Mix(sound, Tone(987.77f, 987.77f, 1.0f, 0.005f, 0.13f), 0.085f, 1.0f, 0.55f);
		SetPeak(sound, PURCHASE_VOLUME);
		return sound;
	}

	// A muffled crash over a sinking rumble
	Stereo MakeDestroyed()
	{
		Mono crash(SAMPLE_RATE);
		for (size_t i = 0; i < crash.size(); ++i)
		{
			float t = static_cast<float>(i) / SAMPLE_RATE;
			crash[i] = Random(-1.0f, 1.0f) * min(t / 0.003f, 1.0f) * exp(-t / 0.16f);
		}
		Soften(crash, 900.0f);
		Soften(crash, 1800.0f);
		FadeEnd(crash);
		Stereo sound;
		Mix(sound, crash, 0.0f, 2.0f, 0.5f);
		Mix(sound, Tone(190.0f, 45.0f, 0.12f, 0.004f, 0.2f), 0.0f, 0.8f, 0.5f);
		SetPeak(sound, DESTROYED_VOLUME);
		return sound;
	}

	void ApplyVolume()
	{
		// Squared, because that's closer to how loud each step sounds.
		const float v = volume / 100.0f;
		if (output)
			output->SetVolume(muted ? 0.0f : v * v);
	}

	void LoadVolume()
	{
		ifstream file(VOLUME_FILE);
		int saved;
		if (!(file >> saved))
			return;	// never changed
		volume = clamp(saved, 0, 100);
		string word;
		muted = (file >> word) && word == "muted";
	}

	void SaveVolume()
	{
		untilSave = 0.0f;
		ofstream file(VOLUME_FILE);
		if (!(file << volume << (muted ? " muted" : "") << endl))
			FileLog(lWARN, "Couldn't save the volume to %s.", VOLUME_FILE);
	}

	void Start(Stereo sound, const char* name)
	{
		for (Voice& voice : voices)
		{
			if (nullptr == voice.source)
				return;
			XAUDIO2_VOICE_STATE state;
			voice.source->GetState(&state, XAUDIO2_VOICE_NOSAMPLESPLAYED);
			if (state.BuffersQueued > 0)
				continue;
			voice.playing = move(sound);
			XAUDIO2_BUFFER buffer = {};
			buffer.Flags = XAUDIO2_END_OF_STREAM;
			buffer.AudioBytes = static_cast<UINT32>(voice.playing.size() * sizeof(float));
			buffer.pAudioData = reinterpret_cast<const BYTE*>(voice.playing.data());
			HRESULT result = voice.source->SubmitSourceBuffer(&buffer);
			FileLog(lDEBUG, "Playing the %s sound (%08lX).", name, result);
			return;
		}
		// Everything's busy: nobody will miss one more.
	}

	void Play(const Stereo& sound, const char* name)
	{
		if (!muted)
			Start(sound, name);
	}
}

void OpenAudio()
{
	LoadVolume();
	comStarted = SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
	HRESULT result = XAudio2Create(&engine);
	if (SUCCEEDED(result))
		result = engine->CreateMasteringVoice(&output);

	WAVEFORMATEX format = {};
	format.wFormatTag = WAVE_FORMAT_IEEE_FLOAT;
	format.nChannels = 2;
	format.nSamplesPerSec = SAMPLE_RATE;
	format.wBitsPerSample = 32;
	format.nBlockAlign = format.nChannels * format.wBitsPerSample / 8;
	format.nAvgBytesPerSec = format.nSamplesPerSec * format.nBlockAlign;
	for (Voice& voice : voices)
	{
		if (SUCCEEDED(result))
			result = engine->CreateSourceVoice(&voice.source, &format);
		if (SUCCEEDED(result))
			result = voice.source->Start();
	}
	if (FAILED(result))
	{
		FileLog(lWARN, "There's no sound: it couldn't be started (%08lX).", result);
		CloseAudio();
		return;
	}

	hoverSound = MakeHover();
	purchaseSound = MakePurchase();
	destroyedSound = MakeDestroyed();
	untilBlip = SHORTEST_WAIT;
	untilChord = 0.0f;
	PrepareChord();
	ApplyVolume();
}

void CloseAudio()
{
	if (untilSave > 0.0f)
		SaveVolume();
	nextChord = {};	// waits for it, if it's still being made
	for (Voice& voice : voices)
	{
		if (voice.source)
			voice.source->DestroyVoice();	// waits until it's no longer using the sound
		voice.source = nullptr;
		voice.playing.clear();
	}
	if (output)
		output->DestroyVoice();
	output = nullptr;
	if (engine)
		engine->Release();
	engine = nullptr;
	if (comStarted)
		CoUninitialize();
	comStarted = false;
}

void RunAudio(float seconds)
{
	if (untilSave > 0.0f && (untilSave -= seconds) <= 0.0f)
		SaveVolume();

	if (nullptr == engine)
		return;
	untilChord -= seconds;
	if (untilChord <= 0.0f && nextChord.valid() && future_status::ready == nextChord.wait_for(chrono::seconds(0)))
	{
		Chord chord = nextChord.get();
		untilChord = chord.seconds;
		Start(move(chord.sound), "chord");	// even when muted, so it's there again as soon as the sound is
		PrepareChord();
	}

	untilBlip -= seconds;
	if (untilBlip > 0.0f)
		return;
	Play(MakeBlip(), "background");
	// Now and then a second one follows close behind.
	untilBlip = Random(0.0f, 1.0f) < 0.2f ? Random(0.3f, 0.9f) : Random(SHORTEST_WAIT, LONGEST_WAIT);
}

void PlayHover()
{
	Play(hoverSound, "hover");
}

void PlayPurchase()
{
	Play(purchaseSound, "purchase");
}

void PlayDestroyed()
{
	Play(destroyedSound, "destroyed");
}

int Volume()
{
	return volume;
}

bool Muted()
{
	return muted;
}

void ToggleMute()
{
	muted = !muted;
	untilSave = SAVE_DELAY;
	ApplyVolume();
}

void ChangeVolume(int percent)
{
	volume = clamp(volume + percent, 0, 100);
	if (percent > 0)
		muted = false;
	untilSave = SAVE_DELAY;
	ApplyVolume();
}
}
