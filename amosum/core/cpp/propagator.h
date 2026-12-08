#pragma once
#include <functional>
#include <limits>
#include <map>
#include <memory>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include "fiore/model/propagatorPBImp.h"
#include "amosum/core/cpp/program.h"

struct AmosumSolvingGroup{
    std::string id;
    std::vector<clingo_literal_t> literals;
    std::vector<clingo_literal_t> movedLiterals;
    bool aux;
};

struct AmosumOptions{
    explicit AmosumOptions(const std::string& reason = "nomin", const std::string& lazy = SETTINGS::FALSE_STR) noexcept;
    bool fullTrueReason;
    bool minimizeOnTheFly;
    bool lazyActive;
    bool lazyThreshold;
    double lazyPerc;
};

struct AmosumSolvingGroups{
    static constexpr size_t NO_GROUP = std::numeric_limits<size_t>::max();

    std::vector<AmosumSolvingGroup> groups;
    std::unique_ptr<fiore::PerfectNHash<clingo_literal_t, size_t>> groupIndex;
    std::unordered_map<clingo_literal_t, std::vector<size_t>> movedInto;
    bool hasMovedLiterals = false;
    size_t N = 2;
    std::map<clingo_literal_t, std::unordered_set<const fiore::Literal*>> elements;

    inline bool isMember(const clingo_literal_t l) const noexcept { return (size_t)std::abs(l) < N && groupIndex->at(l) != NO_GROUP; }
    inline bool isMoved(const clingo_literal_t l) const noexcept { return hasMovedLiterals && movedInto.find(l) != movedInto.end(); }
};

AmosumSolvingGroups buildSolvingGroups(const AmosumConstraint& constraint, const std::function<clingo_literal_t(clingo_literal_t)>& solverLiteral, std::unique_ptr<fiore::PerfectWeightFunction>& weight);
struct AmosumThreadGroup{
    static constexpr size_t NONE_INDEX = std::numeric_limits<size_t>::max();
    
    std::vector<clingo_literal_t> ordL;
    std::unordered_map<clingo_literal_t, size_t> ordI;
    size_t countUndef;
    size_t maxUndI;
    size_t minUndI;
    const std::vector<clingo_literal_t>* movedLiterals;
    size_t movedNotFalse;
    clingo_literal_t trueLiteral;
    bool trueIsMoved;

    explicit AmosumThreadGroup(const AmosumSolvingGroup& g) noexcept;

        inline clingo_literal_t maxUnd() const noexcept { return maxUndI == NONE_INDEX ? SETTINGS::NONE_LITERAL : ordL[maxUndI]; }
    inline clingo_literal_t minUnd() const noexcept { return minUndI == NONE_INDEX ? SETTINGS::NONE_LITERAL : ordL[minUndI]; }
    inline void setMaxMin(const clingo_literal_t l, const bool max) noexcept { (max ? maxUndI : minUndI) = l != SETTINGS::NONE_LITERAL ? ordI.at(l) : NONE_INDEX; }

    std::pair<clingo_literal_t, clingo_literal_t> updateMax(const fiore::PerfectInterpretation& I, bool all, bool update, clingo_literal_t assumingUnd = SETTINGS::NONE_LITERAL) noexcept;
    std::pair<clingo_literal_t, clingo_literal_t> updateMin(const fiore::PerfectInterpretation& I, bool all, bool update, clingo_literal_t assumingUnd = SETTINGS::NONE_LITERAL) noexcept;
    inline std::pair<clingo_literal_t, clingo_literal_t> update(const fiore::PerfectInterpretation& I, bool max, bool all, bool update, clingo_literal_t assumingUnd = SETTINGS::NONE_LITERAL) noexcept {
        return max ? updateMax(I, all, update, assumingUnd) : updateMin(I, all, update, assumingUnd);
    }

    void remove(clingo_literal_t l, const fiore::PerfectInterpretation& I) noexcept;
};

struct AmosumPropagator: public fiore::PropagatorPBConstraintImplementation{

    AmosumPropagator(fiore::PropagatorPBConstraint* abs, const AmosumSolvingGroups& groups, const AmosumOptions& options, bool ge, bool eo, size_t threads) noexcept;

    void onLiteralsUndefined(clingo_propagate_control_t const *control, clingo_literal_t const *literalIds, size_t size, size_t dl = 0) noexcept override;
    const std::vector<clingo_literal_t>& getReasonForLiteral(const clingo_literal_t& literalId) const noexcept override;
    inline int64_t currentValue() const noexcept { return currentSum; }

protected:
    std::pair<bool, bool> updatePhase(clingo_literal_t const *literalIds, size_t size, size_t dl = 0) noexcept override;
    std::vector<clingo_literal_t>& propagatePhase(clingo_propagate_control_t* control = nullptr) noexcept override;

private:
    const AmosumSolvingGroups& sg;
    const AmosumOptions& options;
    const bool ge;
    const bool amo;
    std::unique_ptr<fiore::PerfectNHash<clingo_literal_t, size_t>> ownedGroupIndex;
    fiore::PerfectNHash<clingo_literal_t, size_t>* groupIndex;
    std::vector<AmosumThreadGroup> groups;
    std::unique_ptr<fiore::PerfectInterpretation> I;
    int64_t currentSum;
    int64_t mpsValue;
    int64_t maxDiff;
    size_t decisionLevel;
    bool nextPhase;
    int64_t lastBound;
    std::vector<clingo_literal_t> watchesToRemove;
    std::unique_ptr<fiore::PerfectNHash<clingo_literal_t, std::vector<clingo_literal_t>>> reasons;
    std::unique_ptr<fiore::PerfectNHash<clingo_literal_t, int64_t>> slack;

    inline int64_t bound() const noexcept { return abs->pbConstraint->bound; }
    inline bool amoLe() const noexcept { return amo && !ge; }
    inline int64_t mps() const noexcept { return amoLe() ? currentSum : mpsValue; }
    inline bool isMemberHere(const clingo_literal_t l) const noexcept { return (size_t)std::abs(l) < sg.N && groupIndex->at(l) != AmosumSolvingGroups::NO_GROUP; }
    inline size_t groupOf(const clingo_literal_t l) const noexcept {
        if(isMemberHere(l)) return groupIndex->at(l);
        if(isMemberHere(fiore::not_(l))) return groupIndex->at(fiore::not_(l));
        return AmosumSolvingGroups::NO_GROUP;
    }
    int64_t contribution(const AmosumThreadGroup& g) const noexcept;
    bool lazyCondition() const noexcept;
    std::vector<clingo_literal_t> initPropagation() noexcept override;

    bool onMemberTrue(clingo_literal_t l) noexcept;
    bool onMemberFalse(clingo_literal_t l) noexcept;
    bool onMovedTrue(size_t gi, clingo_literal_t l) noexcept;
    bool onMovedFalse(size_t gi) noexcept;
    void onMemberUndefined(clingo_literal_t l) noexcept;
    void simplify(clingo_literal_t l) noexcept;
    void decide(AmosumThreadGroup& g, clingo_literal_t c) noexcept;

    void derive(clingo_literal_t l, int64_t mpsH = 0) noexcept;
    void propagateGeAmo() noexcept;
    void propagateGeEo() noexcept;
    void propagateLeAmo(const clingo_assignment_t* assignment) noexcept;
    void propagateLeEo() noexcept;
    void explainMaxOfGroups(clingo_literal_t derived, size_t excluded) noexcept;
    void explainMaxWithout(clingo_literal_t derived, clingo_literal_t second, const AmosumThreadGroup& g) noexcept;
    void explainMinOfGroups(clingo_literal_t derived, size_t excluded) noexcept;
    void explainTrueOfGroups(clingo_literal_t derived, size_t excluded) noexcept;

    
};