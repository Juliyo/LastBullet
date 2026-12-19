#include "client/audio.hpp"
#include "client/soundforge.hpp"
#include <array>
#include <cmath>
#include <iterator>
#include <string>
#include <stdexcept>

namespace lb::gfx
{
namespace
{
// The same synthesized samples feed the live mixer and the offline camera
// reel. The latter must work on a machine without an audio device.
template <class Sink> void sampleBank(Sink sink)
{
    forgeSounds([&](Forged &&f) {
        std::vector<short> pcm(f.samples.size());
        for (size_t i = 0; i < pcm.size(); i++)
        {
            pcm[i] = short(std::clamp(f.samples[i], -1.f, 1.f) * 32000);
        }
        sink(f.cue, Wave{unsigned(pcm.size()), unsigned(kForgeRate), 16, 1, pcm.data()}, f.voices, f.far);
    });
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
    sampleBank([&](Cue cue, Wave w, int, bool far) {
        if (far)
        {
            return;
        }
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
    sampleBank([&](Cue cue, Wave w, int polyphony, bool far) {
        Sound sound = LoadSoundFromWave(w);
        if (!IsSoundValid(sound))
        {
            return;
        }
        auto &v = voices[size_t(cue)];
        v.owned.push_back(sound);
        auto &pool = far ? v.far : v.near;
        for (int i = 0; i < polyphony; i++)
        {
            pool.push_back(LoadSoundAlias(sound));
        }
    });
    menuSong = LoadMusicStream((s / "MenuSong.mp3").string().c_str());
    ambience = LoadMusicStream((s / "sonidoAmbiente.mp3").string().c_str());
    if (IsMusicValid(menuSong))
    {
        PlayMusicStream(menuSong);
    }
    // The hosts, recorded by tools/make_announcer.ps1, through the stadium speakers.
    constexpr const char *files[] = {"start",   "vault",  "opened", "taken",  "dropped", "deposit",  "stolen",
                                     "paid",    "wiped0", "wiped1", "wiped2", "show1",   "show2",    "show3",
                                     "show4",   "show5",  "overtime", "minute", "win0",  "win1",     "win2",
                                     "double",  "triple", "rampage", "revived"};
    static_assert(std::size(files) == size_t(Line::Count));
    const auto booth = assets.parent_path() / "art" / "sounds" / "announcer";
    for (size_t i = 0; i < std::size(files) * 3; i++)
    {
        const size_t take = i / std::size(files);
        const std::string name = std::string(files[i % std::size(files)]) + (take ? "-" + std::to_string(take + 1) : "");
        Wave w = LoadWave((booth / (name + ".wav")).string().c_str());
        if (!IsWaveValid(w))
        {
            continue;
        }
        WaveFormat(&w, kForgeRate, 32, 1);
        const auto *data = static_cast<const float *>(w.data);
        auto voice = publicAddress(std::vector<float>(data, data + w.frameCount));
        UnloadWave(w);
        std::vector<short> pcm(voice.size());
        for (size_t k = 0; k < pcm.size(); k++)
        {
            pcm[k] = short(std::clamp(voice[k], -1.f, 1.f) * 32000);
        }
        lines[i % std::size(files)].push_back(
            LoadSoundFromWave(Wave{unsigned(pcm.size()), unsigned(kForgeRate), 16, 1, pcm.data()}));
    }
    // The stands, recorded (tools/make_crowd.py).
    const auto stands = assets.parent_path() / "art" / "sounds" / "crowd";
    murmur = LoadSound((stands / "murmur.wav").string().c_str());
    if (IsSoundValid(murmur))
    {
        for (auto &copy : bed)
        {
            copy = LoadSoundAlias(murmur);
        }
    }
    for (const char *name : {"cheer0", "cheer1", "applause"})
    {
        Sound s = LoadSound((stands / (std::string(name) + ".wav")).string().c_str());
        if (IsSoundValid(s))
        {
            roars.push_back(s);
        }
    }
    setVolumes(.8f, .5f);
}

void Audio::roar(float volume, float pitch)
{
    if (!enabled || roars.empty())
    {
        return;
    }
    // The applause is the quieter one: kept for the smaller moments.
    const size_t pick = volume < .45f && roars.size() > 2 ? 2 : size_t(random.range(0, 1.999f));
    Sound &s = roars[std::min(pick, roars.size() - 1)];
    SetSoundVolume(s, std::clamp(volume, 0.f, 1.f));
    SetSoundPitch(s, pitch);
    PlaySound(s);
}

void Audio::announce(Line line)
{
    if (!enabled || lines[size_t(line)].empty())
    {
        return;
    }
    // One waiting line is enough: a newer one replaces it.
    if (!pending.empty())
    {
        pending.clear();
    }
    pending.push_back(line);
    pendingAge = 0;
}

void Audio::crowd(bool on, float excitement, float nearness)
{
    bedOn = on;
    const float near = std::clamp(nearness, 0.f, 1.f);
    bedTarget = on ? .035f + .4f * near * near + .08f * std::clamp(excitement, 0.f, 1.f) : 0.f;
}

Audio::~Audio()
{
    if (!enabled)
    {
        return;
    }
    for (auto &v : voices)
    {
        for (auto *pool : {&v.near, &v.far})
        {
            for (auto &a : *pool)
            {
                UnloadSoundAlias(a);
            }
        }
        for (auto &a : v.owned)
        {
            UnloadSound(a);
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
    for (auto &takes : lines)
    {
        for (auto &line : takes)
        {
            UnloadSound(line);
        }
    }
    for (auto &copy : bed)
    {
        if (IsSoundValid(copy))
        {
            UnloadSoundAlias(copy);
        }
    }
    if (IsSoundValid(murmur))
    {
        UnloadSound(murmur);
    }
    for (auto &s : roars)
    {
        UnloadSound(s);
    }
    CloseAudioDevice();
}

void Audio::listen(Vec3 position, float yaw)
{
    listener = position;
    listenerYaw = yaw;
}

void Audio::start(Cue cue, bool far, float volume, float pan, float pitch)
{
    auto &v = voices[size_t(cue)];
    auto &pool = far && !v.far.empty() ? v.far : v.near;
    if (pool.empty())
    {
        return;
    }
    // A random variant that is not already sounding, so repeats never phase.
    size_t pick = size_t(random.below(int(pool.size())));
    for (size_t k = 0; k < pool.size() && IsSoundPlaying(pool[pick]); k++)
    {
        pick = (pick + 1) % pool.size();
    }
    Sound s = pool[pick];
    // Nothing in the world sounds twice the same; the interface does.
    const bool ui = cue == Cue::Ping || cue == Cue::Alert || cue == Cue::Aid || cue == Cue::Cancel ||
                    cue == Cue::Ready || cue == Cue::Fanfare;
    if (!ui)
    {
        pitch *= random.range(cue == Cue::Footstep ? .92f : .97f, cue == Cue::Footstep ? 1.08f : 1.03f);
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
    const bool loud = cue == Cue::Explosion || cue == Cue::Crumble || cue == Cue::VaultOpen || cue == Cue::Payout;
    const bool gun =
        cue <= Cue::ShootRocket || cue == Cue::ShootShotgun || cue == Cue::ShootMachine || cue == Cue::ShootBurst;
    float reference = loud ? 14.f : gun ? 10.f : cue == Cue::Footstep ? 5.f : 8.f;
    float gain = reference / std::max(reference, dist);
    // Gunfire and blasts carry across the district: their distant versions
    // are darker and echoed, and fade more slowly than the rest.
    const bool far = (gun || cue == Cue::Explosion) && dist > 32;
    gain = far ? std::pow(gain, 1.25f) * 1.6f : gain * gain;
    if (gain < .01f)
    {
        return;
    }
    if (loud && dist < 30)
    {
        duck = std::max(duck, .55f * (1 - dist / 30));
    }
    else if (gun && dist < 4)
    {
        duck = std::max(duck, .22f); // your own gunfire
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
        start(cue, far, volume * std::min(1.f, gain), pan, pitch);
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
        start(cue, false, volume, .5f, pitch);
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
    const float dt = GetFrameTime();
    // The host speaks over everything: the music and the stands step aside.
    speaking = std::max(0.f, speaking - dt);
    if (!pending.empty())
    {
        pendingAge += dt;
        if (speaking <= 0)
        {
            // Another take than the last time.
            const size_t index = size_t(pending.front());
            auto &takes = lines[index];
            int take = int(random.range(0, float(takes.size()) - .001f));
            if (takes.size() > 1 && take == lastTake[index])
            {
                take = (take + 1) % int(takes.size());
            }
            lastTake[index] = take;
            auto &sound = takes[size_t(take)];
            SetSoundVolume(sound, 1.f);
            PlaySound(sound);
            speaking = float(sound.frameCount) / float(sound.stream.sampleRate) - .9f; // the echo may overlap
            duck = std::max(duck, .55f);
            updateMusicVolume();
            pending.clear();
        }
        else if (pendingAge > 2.5f)
        {
            pending.clear(); // old news
        }
    }
    // The stands: two copies of the loop take turns, a hair overlapped.
    if (IsSoundValid(murmur))
    {
        const float rate = bedTarget > bedLevel ? 1.6f : .5f;
        bedLevel += std::clamp(bedTarget - bedLevel, -rate * dt, rate * dt);
        const float level = bedLevel * (speaking > 0 ? .55f : 1.f);
        const float length = float(bed[0].frameCount) / float(bed[0].stream.sampleRate);
        bedClock += dt;
        if (bedOn && bedClock >= length - .06f)
        {
            bedVoice = (bedVoice + 1) % int(bed.size());
            PlaySound(bed[size_t(bedVoice)]);
            bedClock = 0;
        }
        else if (!bedOn && bedLevel <= .001f)
        {
            for (auto &s : bed)
            {
                StopSound(s);
            }
            bedClock = 1e9f;
        }
        for (auto &s : bed)
        {
            SetSoundVolume(s, level);
        }
    }
    if (duck > 0)
    {
        duck = std::max(0.f, duck - dt * .35f);
        updateMusicVolume();
    }
}

void Audio::updateMusicVolume()
{
    const float music = musicVolume * (1 - duck);
    if (IsMusicValid(menuSong))
    {
        SetMusicVolume(menuSong, music * .6f);
    }
    if (IsMusicValid(ambience))
    {
        SetMusicVolume(ambience, music * .45f);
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
    updateMusicVolume();
}
} // namespace lb::gfx
