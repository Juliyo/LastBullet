#pragma once
// Conjugate gradients over 6x6 blocks: the displacement and turn of a set of
// chunks held together by springs. Each chunk takes eight floats, the last two
// unused, so that a block is six vector operations.
#include <algorithm>
#include <cstddef>
#include <cstring>
#include <vector>

namespace lb::solver
{
inline constexpr int kWide = 8, kBlock = 6 * kWide; // a block goes by columns
typedef float Lane __attribute__((vector_size(32), aligned(4)));

struct System
{
    int size = 0;
    std::vector<int> row, col;       // the neighbours of each chunk
    std::vector<const float *> block; // and how their movement pushes it
    std::vector<float> diagonal, inverse;
    std::vector<float> x, r, z, p, q;
    std::vector<float> weight; // what an error in each chunk counts
    float rz = 0, scale = 1, residual = 1;

    void resize(int n)
    {
        size = n;
        row.assign(1, 0);
        col.clear();
        block.clear();
        diagonal.assign(size_t(n) * kBlock, 0.f);
        inverse.resize(diagonal.size());
        weight.assign(size_t(n), 1.f);
        for (auto *v : {&x, &r, &z, &p, &q})
        {
            v->assign(size_t(n) * kWide, 0.f);
        }
    }
};

[[gnu::always_inline]] inline Lane &lane(std::vector<float> &v, int i)
{
    return *reinterpret_cast<Lane *>(v.data() + size_t(i) * kWide);
}
[[gnu::always_inline]] inline Lane times(const float *block, const float *v)
{
    const Lane *k = reinterpret_cast<const Lane *>(block);
    return k[0] * v[0] + k[1] * v[1] + k[2] * v[2] + k[3] * v[3] + k[4] * v[4] + k[5] * v[5];
}
[[gnu::always_inline]] inline float sum(Lane v)
{
    return v[0] + v[1] + v[2] + v[3] + v[4] + v[5];
}
[[gnu::always_inline]] inline void multiply(System &s, std::vector<float> &in, std::vector<float> &out)
{
    const float *v = in.data();
    for (int i = 0; i < s.size; i++)
    {
        Lane y = times(&s.diagonal[size_t(i) * kBlock], v + size_t(i) * kWide);
        for (int k = s.row[size_t(i)]; k < s.row[size_t(i) + 1]; k++)
        {
            y += times(s.block[size_t(k)], v + size_t(s.col[size_t(k)]) * kWide);
        }
        lane(out, i) = y;
    }
}
[[gnu::always_inline]] inline float precondition(System &s)
{
    Lane total{};
    for (int i = 0; i < s.size; i++)
    {
        const Lane z = times(&s.inverse[size_t(i) * kBlock], s.r.data() + size_t(i) * kWide);
        lane(s.z, i) = z;
        total += z * lane(s.r, i);
    }
    return sum(total);
}
// From x and the load, which comes in r.
[[gnu::always_inline]] inline void begin(System &s, bool blank)
{
    Lane whole{};
    for (int i = 0; i < s.size; i++)
    {
        const Lane f = lane(s.r, i) * s.weight[size_t(i)];
        whole += f * f;
    }
    s.scale = std::max(1e-9f, sum(whole));
    if (!blank)
    {
        multiply(s, s.x, s.q);
        for (int i = 0; i < s.size; i++)
        {
            lane(s.r, i) -= lane(s.q, i);
        }
    }
    s.rz = precondition(s);
    s.p = s.z;
}
// True once what is left is below that share of the load.
[[gnu::always_inline]] inline bool iterate(System &s, int steps, float goal)
{
    for (int step = 0; step < steps; step++)
    {
        multiply(s, s.p, s.q);
        Lane pull{};
        for (int i = 0; i < s.size; i++)
        {
            pull += lane(s.p, i) * lane(s.q, i);
        }
        const float pq = sum(pull);
        if (!(pq > 0))
        {
            return false;
        }
        const float alpha = s.rz / pq;
        Lane left{};
        for (int i = 0; i < s.size; i++)
        {
            lane(s.x, i) += lane(s.p, i) * alpha;
            const Lane r = lane(s.r, i) - lane(s.q, i) * alpha;
            lane(s.r, i) = r;
            const Lane e = r * s.weight[size_t(i)];
            left += e * e;
        }
        s.residual = __builtin_sqrtf(sum(left) / s.scale);
        if (s.residual < goal)
        {
            return true;
        }
        const float next = precondition(s), beta = next / s.rz;
        s.rz = next;
        for (int i = 0; i < s.size; i++)
        {
            lane(s.p, i) = lane(s.z, i) + lane(s.p, i) * beta;
        }
    }
    return false;
}

void start(System &s, bool blank);                 // blank: x is all zeros
bool advance(System &s, int steps, float goal);
} // namespace lb::solver
