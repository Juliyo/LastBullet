#pragma once
// Fuzzy logic engine ported from the 2017 IA/FuzzyLogic folder (FuzzyModule,
// FuzzyVariable, FuzzySet*, FzAND/FzOR/FzVery/FzFairly). The design and the
// defuzzification methods are the same; ownership now uses unique_ptr.
#include <algorithm>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace lb::ai
{

class FuzzySet
{
  public:
    explicit FuzzySet(double representative) : representative_(representative)
    {
    }
    virtual ~FuzzySet() = default;
    virtual double membership(double value) const = 0;
    double dom() const
    {
        return dom_;
    }
    void setDom(double v)
    {
        dom_ = v;
    }
    void clearDom()
    {
        dom_ = 0;
    }
    void orWithDom(double v)
    {
        dom_ = std::max(dom_, v);
    }
    double representative() const
    {
        return representative_;
    }

  private:
    double dom_ = 0;
    double representative_;
};

class TriangleSet final : public FuzzySet
{
    double peak, left, right;

  public:
    TriangleSet(double peak, double leftOffset, double rightOffset)
        : FuzzySet(peak), peak(peak), left(leftOffset), right(rightOffset)
    {
    }
    double membership(double v) const override;
};
class LeftShoulderSet final : public FuzzySet
{
    double peak, left, right;

  public:
    LeftShoulderSet(double peak, double leftOffset, double rightOffset)
        : FuzzySet(((peak - leftOffset) + peak) / 2), peak(peak), left(leftOffset), right(rightOffset)
    {
    }
    double membership(double v) const override;
};
class RightShoulderSet final : public FuzzySet
{
    double peak, left, right;

  public:
    RightShoulderSet(double peak, double leftOffset, double rightOffset)
        : FuzzySet(((peak + rightOffset) + peak) / 2), peak(peak), left(leftOffset), right(rightOffset)
    {
    }
    double membership(double v) const override;
};
class SingletonSet final : public FuzzySet
{
    double peak, left, right;

  public:
    SingletonSet(double peak, double leftOffset, double rightOffset)
        : FuzzySet(peak), peak(peak), left(leftOffset), right(rightOffset)
    {
    }
    double membership(double v) const override
    {
        return v >= peak - left && v <= peak + right ? 1 : 0;
    }
};

// Terms build rule antecedents and consequents.
class FuzzyTerm
{
  public:
    virtual ~FuzzyTerm() = default;
    virtual std::unique_ptr<FuzzyTerm> clone() const = 0;
    virtual double dom() const = 0;
    virtual void clearDom() = 0;
    virtual void orWithDom(double v) = 0;
};

class FzSet final : public FuzzyTerm
{
    FuzzySet *set;

  public:
    explicit FzSet(FuzzySet &s) : set(&s)
    {
    }
    std::unique_ptr<FuzzyTerm> clone() const override
    {
        return std::make_unique<FzSet>(*this);
    }
    double dom() const override
    {
        return set->dom();
    }
    void clearDom() override
    {
        set->clearDom();
    }
    void orWithDom(double v) override
    {
        set->orWithDom(v);
    }
};

class FzCompound : public FuzzyTerm
{
  protected:
    std::vector<std::unique_ptr<FuzzyTerm>> terms;
    FzCompound() = default;
    FzCompound(const FzCompound &o)
    {
        for (const auto &t : o.terms)
        {
            terms.push_back(t->clone());
        }
    }

  public:
    void clearDom() override
    {
        for (auto &t : terms)
        {
            t->clearDom();
        }
    }
    void orWithDom(double v) override
    {
        for (auto &t : terms)
        {
            t->orWithDom(v);
        }
    }
};
class FzAND final : public FzCompound
{
  public:
    template <class... T> explicit FzAND(const T &...t)
    {
        (terms.push_back(t.clone()), ...);
    }
    std::unique_ptr<FuzzyTerm> clone() const override
    {
        return std::make_unique<FzAND>(*this);
    }
    double dom() const override;
};
class FzOR final : public FzCompound
{
  public:
    template <class... T> explicit FzOR(const T &...t)
    {
        (terms.push_back(t.clone()), ...);
    }
    std::unique_ptr<FuzzyTerm> clone() const override
    {
        return std::make_unique<FzOR>(*this);
    }
    double dom() const override;
};
// Hedges.
class FzVery final : public FuzzyTerm
{
    std::unique_ptr<FuzzyTerm> term;

  public:
    explicit FzVery(const FuzzyTerm &t) : term(t.clone())
    {
    }
    FzVery(const FzVery &o) : term(o.term->clone())
    {
    }
    std::unique_ptr<FuzzyTerm> clone() const override
    {
        return std::make_unique<FzVery>(*this);
    }
    double dom() const override
    {
        return term->dom() * term->dom();
    }
    void clearDom() override
    {
        term->clearDom();
    }
    void orWithDom(double v) override
    {
        term->orWithDom(v * v);
    }
};
class FzFairly final : public FuzzyTerm
{
    std::unique_ptr<FuzzyTerm> term;

  public:
    explicit FzFairly(const FuzzyTerm &t) : term(t.clone())
    {
    }
    FzFairly(const FzFairly &o) : term(o.term->clone())
    {
    }
    std::unique_ptr<FuzzyTerm> clone() const override
    {
        return std::make_unique<FzFairly>(*this);
    }
    double dom() const override;
    void clearDom() override
    {
        term->clearDom();
    }
    void orWithDom(double v) override;
};

class FuzzyVariable
{
    std::map<std::string, std::unique_ptr<FuzzySet>> sets;
    double minRange = 0, maxRange = 0;
    void adjustRange(double lo, double hi);

  public:
    FzSet addTriangularSet(const std::string &name, double minBound, double peak, double maxBound);
    FzSet addLeftShoulderSet(const std::string &name, double minBound, double peak, double maxBound);
    FzSet addRightShoulderSet(const std::string &name, double minBound, double peak, double maxBound);
    FzSet addSingletonSet(const std::string &name, double minBound, double peak, double maxBound);
    void fuzzify(double value);
    double defuzzifyMaxAv() const;
    double defuzzifyCentroid(int samples) const;
    double dom(const std::string &set) const;
    void clearDoms();
};

class FuzzyModule
{
  public:
    enum class Method
    {
        MaxAv,
        Centroid
    };
    FuzzyVariable &createVariable(const std::string &name);
    void addRule(const FuzzyTerm &antecedent, const FuzzyTerm &consequence);
    void fuzzify(const std::string &variable, double value);
    double defuzzify(const std::string &variable, Method method = Method::MaxAv);
    const FuzzyVariable &variable(const std::string &name) const;

  private:
    struct Rule
    {
        std::unique_ptr<FuzzyTerm> antecedent, consequence;
    };
    std::map<std::string, std::unique_ptr<FuzzyVariable>> variables;
    std::vector<Rule> rules;
};
} // namespace lb::ai
