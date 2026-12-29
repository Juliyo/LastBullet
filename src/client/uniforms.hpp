#pragma once
// Where the uniforms of each shader are. Asking the driver makes it stop and
// wait for its own thread, so it is only asked the first time.
#include <cstdint>
#include <raylib.h>
#include <rlgl.h>
#include <string_view>
#include <unordered_map>

namespace lb::gfx
{
namespace uniforms
{
inline std::unordered_map<uint64_t, int> known;

template <class Ask> int find(unsigned shader, std::string_view name, Ask ask)
{
    uint64_t key = 14695981039346656037ull ^ shader;
    for (const char c : name)
    {
        key = (key ^ static_cast<unsigned char>(c)) * 1099511628211ull;
    }
    const auto [it, fresh] = known.try_emplace(key, -1);
    if (fresh)
    {
        it->second = ask();
    }
    return it->second;
}
// When shaders are released: their numbers are given out again.
inline void forget()
{
    known.clear();
}
} // namespace uniforms

inline int uniformAt(const Shader &shader, const char *name)
{
    return uniforms::find(shader.id, name, [&] { return GetShaderLocation(shader, name); });
}
inline int attributeAt(const Shader &shader, const char *name)
{
    return uniforms::find(~shader.id, name, [&] { return rlGetLocationAttrib(shader.id, name); });
}
} // namespace lb::gfx
