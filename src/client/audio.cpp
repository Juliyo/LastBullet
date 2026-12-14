#include "client/audio.hpp"
#include <cmath>

namespace lb::gfx
{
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
    load(Cue::ShootPistol, s / "shootPistola.mp3", 6);
    load(Cue::ShootAssault, s / "shoot.mp3", 10);
    load(Cue::ShootSniper, s / "shootSniper.mp3", 4);
    load(Cue::ShootRocket, s / "shootRocket.mp3", 4);
    load(Cue::ReloadPistol, s / "reloadPistola.mp3", 3);
    load(Cue::ReloadAssault, s / "reloadAssault.mp3", 3);
    load(Cue::ReloadSniper, s / "reloadRifle.mp3", 3);
    load(Cue::ReloadRocket, s / "rocketReload.mp3", 3);
    load(Cue::Jump, s / "Jump.mp3", 4);
    load(Cue::Death, s / "death1.wav", 2);
    for (const char *extra : {"death2.wav", "death3.wav", "death4.wav"})
    {
        Sound v = LoadSound((s / extra).string().c_str());
        if (IsSoundValid(v))
        {
            voices[size_t(Cue::Death)].variants.push_back(v);
        }
    }
    load(Cue::Health, s / "health.mp3", 2);
    load(Cue::Pickup, s / "pickup.wav", 2);
    load(Cue::Footstep, s / "footsteps.wav", 8);
    load(Cue::Aim, s / "Aim.mp3", 2);
    for (auto type : {Cue::Launch, Cue::Portal})
    {
        auto &v = voices[size_t(type)];
        v.base = synthesizeTransit(type == Cue::Portal);
        for (int i = 0; i < 4; i++)
        {
            v.aliases.push_back(LoadSoundAlias(v.base));
        }
    }
    auto &explosion = voices[size_t(Cue::Explosion)];
    explosion.base = synthesizeExplosion();
    for (int i = 0; i < 4; i++)
    {
        explosion.aliases.push_back(LoadSoundAlias(explosion.base));
    }
    auto &hit = voices[size_t(Cue::HitMarker)];
    hit.base = synthesizeHit();
    for (int i = 0; i < 3; i++)
    {
        hit.aliases.push_back(LoadSoundAlias(hit.base));
    }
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

void Audio::load(Cue cue, const std::filesystem::path &file, int polyphony)
{
    auto &v = voices[size_t(cue)];
    v.base = LoadSound(file.string().c_str());
    if (!IsSoundValid(v.base))
    {
        TraceLog(LOG_WARNING, "AUDIO: falta %s", file.string().c_str());
        return;
    }
    for (int i = 0; i < polyphony; i++)
    {
        v.aliases.push_back(LoadSoundAlias(v.base));
    }
}

Sound Audio::synthesizeExplosion()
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
    Sound s = LoadSoundFromWave(w);
    UnloadWave(w);
    return s;
}

Sound Audio::synthesizeHit()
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
    Sound s = LoadSoundFromWave(w);
    UnloadWave(w);
    return s;
}

Sound Audio::synthesizeTransit(bool portal)
{
    constexpr int rate = 44100;
    const int count = int((portal ? .82f : .74f) * rate);
    std::vector<short> pcm(count);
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
    return LoadSoundFromWave(Wave{unsigned(count), rate, 16, 1, pcm.data()});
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
