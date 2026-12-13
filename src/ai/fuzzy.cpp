#include "ai/fuzzy.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace lb::ai
{
namespace
{
bool same(double a, double b)
{
    return std::abs(a - b) < 1e-12;
}
} // namespace

double TriangleSet::membership(double v) const
{
    // Offsets of zero would divide by zero below.
    if ((same(right, 0) && same(peak, v)) || (same(left, 0) && same(peak, v)))
    {
        return 1;
    }
    if (v <= peak && v >= peak - left)
    {
        return (v - (peak - left)) / left;
    }
    if (v > peak && v < peak + right)
    {
        return 1 - (v - peak) / right;
    }
    return 0;
}

double LeftShoulderSet::membership(double v) const
{
    if ((same(right, 0) && same(peak, v)) || (same(left, 0) && same(peak, v)))
    {
        return 1;
    }
    if (v >= peak && v < peak + right)
    {
        return 1 - (v - peak) / right;
    }
    if (v < peak && v >= peak - left)
    {
        return 1;
    }
    return 0;
}

double RightShoulderSet::membership(double v) const
{
    if ((same(right, 0) && same(peak, v)) || (same(left, 0) && same(peak, v)))
    {
        return 1;
    }
    if (v <= peak && v > peak - left)
    {
        return (v - (peak - left)) / left;
    }
    if (v > peak && v <= peak + right)
    {
        return 1;
    }
    return 0;
}

double FzAND::dom() const
{
    double smallest = 1e30;
    for (const auto &t : terms)
    {
        smallest = std::min(smallest, t->dom());
    }
    return terms.empty() ? 0 : smallest;
}
double FzOR::dom() const
{
    double largest = 0;
    for (const auto &t : terms)
    {
        largest = std::max(largest, t->dom());
    }
    return largest;
}
double FzFairly::dom() const
{
    return std::sqrt(term->dom());
}
void FzFairly::orWithDom(double v)
{
    term->orWithDom(std::sqrt(v));
}

void FuzzyVariable::adjustRange(double lo, double hi)
{
    if (sets.size() == 1)
    {
        minRange = lo;
        maxRange = hi;
    }
    minRange = std::min(minRange, lo);
    maxRange = std::max(maxRange, hi);
}
FzSet FuzzyVariable::addTriangularSet(const std::string &name, double lo, double peak, double hi)
{
    auto &s = sets[name] = std::make_unique<TriangleSet>(peak, peak - lo, hi - peak);
    adjustRange(lo, hi);
    return FzSet(*s);
}
FzSet FuzzyVariable::addLeftShoulderSet(const std::string &name, double lo, double peak, double hi)
{
    auto &s = sets[name] = std::make_unique<LeftShoulderSet>(peak, peak - lo, hi - peak);
    adjustRange(lo, hi);
    return FzSet(*s);
}
FzSet FuzzyVariable::addRightShoulderSet(const std::string &name, double lo, double peak, double hi)
{
    auto &s = sets[name] = std::make_unique<RightShoulderSet>(peak, peak - lo, hi - peak);
    adjustRange(lo, hi);
    return FzSet(*s);
}
FzSet FuzzyVariable::addSingletonSet(const std::string &name, double lo, double peak, double hi)
{
    auto &s = sets[name] = std::make_unique<SingletonSet>(peak, peak - lo, hi - peak);
    adjustRange(lo, hi);
    return FzSet(*s);
}
void FuzzyVariable::fuzzify(double value)
{
    // The original asserted the range; bots now clamp instead of crashing.
    value = std::clamp(value, minRange, maxRange);
    for (auto &[name, set] : sets)
    {
        set->setDom(set->membership(value));
    }
}
double FuzzyVariable::defuzzifyMaxAv() const
{
    double bottom = 0, top = 0;
    for (const auto &[name, set] : sets)
    {
        bottom += set->dom();
        top += set->representative() * set->dom();
    }
    return same(bottom, 0) ? 0 : top / bottom;
}
double FuzzyVariable::defuzzifyCentroid(int samples) const
{
    double step = (maxRange - minRange) / samples, area = 0, moments = 0;
    for (int i = 1; i <= samples; i++)
    {
        double x = minRange + i * step;
        for (const auto &[name, set] : sets)
        {
            double contribution = std::min(set->membership(x), set->dom());
            area += contribution;
            moments += x * contribution;
        }
    }
    return same(area, 0) ? 0 : moments / area;
}
double FuzzyVariable::dom(const std::string &set) const
{
    auto it = sets.find(set);
    return it == sets.end() ? 0 : it->second->dom();
}
void FuzzyVariable::clearDoms()
{
    for (auto &[name, set] : sets)
    {
        set->clearDom();
    }
}

FuzzyVariable &FuzzyModule::createVariable(const std::string &name)
{
    auto &v = variables[name];
    v = std::make_unique<FuzzyVariable>();
    return *v;
}
void FuzzyModule::addRule(const FuzzyTerm &antecedent, const FuzzyTerm &consequence)
{
    rules.push_back({antecedent.clone(), consequence.clone()});
}
void FuzzyModule::fuzzify(const std::string &name, double value)
{
    auto it = variables.find(name);
    if (it == variables.end())
    {
        throw std::logic_error("FuzzyModule: unknown variable " + name);
    }
    it->second->fuzzify(value);
}
double FuzzyModule::defuzzify(const std::string &name, Method method)
{
    auto it = variables.find(name);
    if (it == variables.end())
    {
        throw std::logic_error("FuzzyModule: unknown variable " + name);
    }
    for (auto &r : rules)
    {
        r.consequence->clearDom();
    }
    for (auto &r : rules)
    {
        r.consequence->orWithDom(r.antecedent->dom());
    }
    return method == Method::Centroid ? it->second->defuzzifyCentroid(15) : it->second->defuzzifyMaxAv();
}
const FuzzyVariable &FuzzyModule::variable(const std::string &name) const
{
    return *variables.at(name);
}
} // namespace lb::ai
