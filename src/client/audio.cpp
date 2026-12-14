#include "client/audio.hpp"
#include <cmath>
#include <stdexcept>

namespace lb::gfx
{
namespace
{
Wave synthesizeExplosion()
{
    constexpr int rate = 44100;
    const int n = int(rate * 1.6f);
    auto *pcm = static_cast<short *>(MemAlloc(unsigned(n * 2)));
    float low = 0, lower = 0, phase = 0;
    Random r(911);
    for (int i = 0; i < n; i++)
    {
        float t = float(i) / rate;
        float noise = r.range(-1, 1);
        low += (noise - low) * .08f;
        lower += (low - lower) * .02f;
        phase += (55 * std::exp(-t * 3) + 28) * 2 * kPi / rate;
        float env = std::min(1.f, t * 300) * std::exp(-t * 2.6f);
        float crack = std::exp(-t * 30) * noise * .6f;
        float v = (low * 1.6f + lower * 6 + std::sin(phase) * .55f) * env + crack;
        pcm[i] = short(std::clamp(v, -1.f, 1.f) * 30000);
    }
    Wave w{unsigned(n), rate, 16, 1, pcm};
    return w;
}

Wave synthesizeHit()
{
    constexpr int rate = 44100;
    const int n = rate / 12;
    auto *pcm = static_cast<short *>(MemAlloc(unsigned(n * 2)));
    for (int i = 0; i < n; i++)
    {
        float t = float(i) / rate;
        float v = std::sin(t * 2 * kPi * 1850) * std::exp(-t * 60) * .5f +
                  std::sin(t * 2 * kPi * 3100) * std::exp(-t * 90) * .2f;
        pcm[i] = short(v * 30000);
    }
    Wave w{unsigned(n), rate, 16, 1, pcm};
    return w;
}

Wave synthesizeTransit(bool portal)
{
    constexpr int rate = 44100;
    const int count = int((portal ? .82f : .74f) * rate);
    auto *pcm = static_cast<short *>(MemAlloc(unsigned(count * 2)));
    Random random(941);
    float phase = 0, wind = 0;
    for (int i = 0; i < count; i++)
    {
        float t = float(i) / rate;
        float hz = portal ? 174 + 510 * std::exp(-t * 9) + 130 * t : 66 + 266 * t * t;
        phase += hz * (2 * kPi / rate);
        wind += (random.range(-1, 1) - wind) * (.045f + .24f * std::exp(-t * 9));
        float env = std::min(t * 100, 1.f) * std::exp(-t * 5.f) * (1.f - float(i) / count);
        float signal = portal ? .36f * std::sin(phase) + .28f * std::sin(phase * 1.5f) + wind * .39f
                              : wind * 1.24f + .53f * std::sin(phase) + .27f * std::sin(phase * 2.013f);
        pcm[i] = short(std::clamp(signal * env, -1.f, 1.f) * 30000);
    }
    return Wave{unsigned(count), rate, 16, 1, pcm};
}

// Decode and synthesize the same samples for the live mixer and the offline
// camera reel. The latter must work on a machine without an audio device.
template <class Sink> void sampleBank(const std::filesystem::path &s, Sink sink)
{
    auto emit = [&](Cue cue, Wave w, int polyphony) {
        if (IsWaveValid(w))
        {
            sink(cue, w, polyphony);
        }
        UnloadWave(w);
    };
    auto load = [&](Cue cue, const char *file, int voices) {
        auto path = (s / file).string();
        Wave w = LoadWave(path.c_str());
        if (!IsWaveValid(w))
        {
            TraceLog(LOG_WARNING, "AUDIO: falta %s", path.c_str());
        }
        emit(cue, w, voices);
    };
    load(Cue::ShootPistol, "shootPistola.mp3", 6);
    load(Cue::ShootAssault, "shoot.mp3", 10);
    load(Cue::ShootSniper, "shootSniper.mp3", 4);
    load(Cue::ShootRocket, "shootRocket.mp3", 4);
    load(Cue::ReloadPistol, "reloadPistola.mp3", 3);
    load(Cue::ReloadAssault, "reloadAssault.mp3", 3);
    load(Cue::ReloadSniper, "reloadRifle.mp3", 3);
    load(Cue::ReloadRocket, "rocketReload.mp3", 3);
    load(Cue::Jump, "Jump.mp3", 4);
    for (const char *file : {"death1.wav", "death2.wav", "death3.wav", "death4.wav"})
    {
        load(Cue::Death, file, 2);
    }
    load(Cue::Health, "health.mp3", 2);
    load(Cue::Pickup, "pickup.wav", 2);
    load(Cue::Aim, "Aim.mp3", 2);

    // footsteps.wav is a 15-second walk. A single contact needs a single
    // transient followed by a short decay, not a new loop of the entire walk.
    Wave walk = LoadWave((s / "footsteps.wav").string().c_str());
    if (IsWaveValid(walk))
    {
        WaveFormat(&walk, 44100, 16, 1);
        auto *samples = static_cast<short *>(walk.data);
        constexpr unsigned length = 11025;
        for (float start : {.181f, .535f, 2.638f, 3.713f, 5.121f, 8.314f, 9.392f, 13.269f})
        {
            unsigned first = unsigned(44100 * start);
            if (first + length > walk.frameCount)
            {
                continue;
            }
            std::vector<short> audio(length);
            for (unsigned i = 0; i < length; i++)
            {
                float fade = std::min({1.f, i / 155.f, (length - i) / 2205.f});
                audio[i] = short(samples[first + i] * fade);
            }
            sink(Cue::Footstep, Wave{length, 44100, 16, 1, audio.data()}, 4);
        }
        UnloadWave(walk);
    }
    emit(Cue::Explosion, synthesizeExplosion(), 4);
    emit(Cue::HitMarker, synthesizeHit(), 3);
    emit(Cue::Launch, synthesizeTransit(false), 4);
    emit(Cue::Portal, synthesizeTransit(true), 4);
}
} // namespace

void mixDemo(const std::filesystem::path &assets, const std::filesystem::path &target,
             const std::vector<TimedCue> &events, int frames, int fps, bool vertical)
{
    constexpr int rate = 44100;
    int count = frames * rate / fps;
    std::vector<float> mix(size_t(count) * 2);
    auto sounds = assets / "sounds";
    auto bed = [&](const char *name, int offset, float gain) {
        Wave w = LoadWave((sounds / name).string().c_str());
        if (!IsWaveValid(w))
        {
            throw std::runtime_error(std::string("Audio ausente: ") + name);
        }
        WaveFormat(&w, rate, 16, 2);
        auto *pcm = static_cast<const short *>(w.data);
        for (int i = 0; i < count * 2; ++i)
        {
            mix[i] += pcm[(i + 2 * offset * rate) % (2 * w.frameCount)] * (gain / 32768.f);
        }
        UnloadWave(w);
    };
    bed("MenuSong.mp3", vertical ? 32 : 0, vertical ? .42f : .68f);
    bed("sonidoAmbiente.mp3", 0, .45f);
    std::array<std::vector<std::vector<float>>, size_t(Cue::Count)> bank;
    sampleBank(sounds, [&](Cue cue, Wave w, int) {
        auto *data = LoadWaveSamples(w);
        auto &mono = bank[size_t(cue)].emplace_back();
        size_t length = size_t(w.frameCount) * rate / w.sampleRate;
        mono.resize(length);
        for (size_t i = 0; i < length; i++)
        {
            size_t base = i * w.sampleRate / rate * w.channels;
            for (unsigned c = 0; c < w.channels; c++)
            {
                mono[i] += data[base + c] / w.channels;
            }
        }
        UnloadWaveSamples(data);
    });
    Random random(4242);
    for (const auto &event : events)
    {
        const auto &variants = bank[size_t(event.cue)];
        if (variants.empty())
        {
            throw std::runtime_error("Muestra de audio ausente");
        }
        const auto &src = variants[variants.size() == 1 ? 0 : size_t(random.below(int(variants.size())))];
        float pan = std::clamp(event.pan, 0.f, 1.f);
        float gain = std::clamp(event.volume, 0.f, 1.f) * .69f;
        int offset = event.frame * rate / fps;
        for (int i = 0; i + offset < count; i++)
        {
            double at = double(i) * event.pitch;
            size_t n = size_t(at);
            if (n + 1 >= src.size())
            {
                break;
            }
            float v = std::lerp(src[n], src[n + 1], float(at - n)) * gain;
            mix[2 * (offset + i)] += v * std::sqrt(pan);
            mix[2 * (offset + i) + 1] += v * std::sqrt(1 - pan);
        }
    }
    std::vector<short> pcm(mix.size());
    for (int i = 0; i < count; i++)
    {
        float fade = std::min({1.f, i / (.27f * rate), (count - i) / (.74f * rate)});
        for (int c = 0; c < 2; c++)
        {
            pcm[2 * i + c] = short(30900 * fade * std::tanh(1.45f * mix[2 * i + c]));
        }
    }
    Wave w{unsigned(count), rate, 16, 2, pcm.data()};
    if (!ExportWave(w, target.string().c_str()))
    {
        throw std::runtime_error("No se pudo guardar la mezcla");
    }
}

Audio::Audio(const std::filesystem::path &assets, bool mute)
{
    if (mute)
    {
        return;
    }
    InitAudioDevice();
    enabled = IsAudioDeviceReady();
    if (!enabled)
    {
        return;
    }
    auto s = assets / "sounds";
    sampleBank(s, [&](Cue cue, Wave w, int polyphony) {
        Sound sound = LoadSoundFromWave(w);
        if (!IsSoundValid(sound))
        {
            return;
        }
        auto &v = voices[size_t(cue)];
        if (IsSoundValid(v.base))
        {
            v.variants.push_back(sound);
        }
        else
        {
            v.base = sound;
            for (int i = 0; i < polyphony; i++)
            {
                v.aliases.push_back(LoadSoundAlias(sound));
            }
        }
    });
    menuSong = LoadMusicStream((s / "MenuSong.mp3").string().c_str());
    ambience = LoadMusicStream((s / "sonidoAmbiente.mp3").string().c_str());
    if (IsMusicValid(menuSong))
    {
        PlayMusicStream(menuSong);
    }
    setVolumes(.8f, .5f);
}

Audio::~Audio()
{
    if (!enabled)
    {
        return;
    }
    for (auto &v : voices)
    {
        for (auto &a : v.aliases)
        {
            UnloadSoundAlias(a);
        }
        for (auto &a : v.variants)
        {
            UnloadSound(a);
        }
        if (IsSoundValid(v.base))
        {
            UnloadSound(v.base);
        }
    }
    if (IsMusicValid(menuSong))
    {
        UnloadMusicStream(menuSong);
    }
    if (IsMusicValid(ambience))
    {
        UnloadMusicStream(ambience);
    }
    CloseAudioDevice();
}

void Audio::listen(Vec3 position, float yaw)
{
    listener = position;
    listenerYaw = yaw;
}

void Audio::start(Voice &v, float volume, float pan, float pitch)
{
    if (v.aliases.empty())
    {
        return;
    }
    Sound s = v.aliases[v.next++ % v.aliases.size()];
    if (!v.variants.empty())
    {
        size_t pick = size_t(random.below(int(v.variants.size()) + 1));
        if (pick > 0)
        {
            s = v.variants[pick - 1];
        }
    }
    SetSoundVolume(s, std::clamp(volume, 0.f, 1.f));
    SetSoundPan(s, std::clamp(pan, 0.f, 1.f));
    SetSoundPitch(s, pitch);
    PlaySound(s);
}

void Audio::play(Cue cue, Vec3 at, float volume, float pitch)
{
    if (!enabled && !onCue)
    {
        return;
    }
    Vec3 d = at - listener;
    float dist = d.length();
    float reference = cue == Cue::Explosion ? 14.f : cue == Cue::Footstep ? 4.f : 8.f;
    float gain = reference / std::max(reference, dist);
    gain *= gain;
    if (gain < .01f)
    {
        return;
    }
    // raylib pan: 1 is left, 0 is right.
    float side = dist > .5f ? d.normalized().dot(rightFrom(listenerYaw)) : 0;
    float pan = .5f - side * .4f;
    if (onCue)
    {
        onCue(cue, volume * gain, pan, pitch);
    }
    if (enabled)
    {
        start(voices[size_t(cue)], volume * gain, pan, pitch);
    }
}

void Audio::play2D(Cue cue, float volume, float pitch)
{
    if (onCue)
    {
        onCue(cue, volume, .5f, pitch);
    }
    if (enabled)
    {
        start(voices[size_t(cue)], volume, .5f, pitch);
    }
}

void Audio::setMusic(bool menu)
{
    if (!enabled || menu == menuPlaying)
    {
        return;
    }
    menuPlaying = menu;
    Music &stop = menu ? ambience : menuSong, &play = menu ? menuSong : ambience;
    if (IsMusicValid(stop))
    {
        StopMusicStream(stop);
    }
    if (IsMusicValid(play))
    {
        PlayMusicStream(play);
    }
}

void Audio::update()
{
    if (!enabled)
    {
        return;
    }
    Music &m = menuPlaying ? menuSong : ambience;
    if (IsMusicValid(m))
    {
        UpdateMusicStream(m);
    }
}

void Audio::setVolumes(float master, float music)
{
    if (!enabled)
    {
        return;
    }
    SetMasterVolume(std::clamp(master, 0.f, 1.f));
    musicVolume = music;
    if (IsMusicValid(menuSong))
    {
        SetMusicVolume(menuSong, music * .6f);
    }
    if (IsMusicValid(ambience))
    {
        SetMusicVolume(ambience, music * .45f);
    }
}
} // namespace lb::gfx
