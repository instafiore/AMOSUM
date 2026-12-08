#pragma once
#include <algorithm>
#include <cstdint>
#include <memory>
#include <string>
#include "fiore/clingo/utilityClingo.h"
#include "fiore/model/assigment.h"
#include "fiore/model/core.h"
#include "amosum/core/cpp/program.h"

class Progression{
public:
    explicit Progression(const std::string& expression);
    int64_t at(size_t n) const noexcept;
    bool isLinear() const noexcept { return linear; }
    const std::string expression;

    struct Node;
private:
    std::shared_ptr<const Node> root;
    bool linear;
};


struct AmosumSearchBackend{
    virtual ~AmosumSearchBackend() = default;
    virtual AmosumConstraint* amomaximize() noexcept = 0;
    virtual std::pair<AmosumClingoAssignment*, fiore::clingo::ClingoResult> solve(const std::vector<const fiore::Literal*>& assumptions = std::vector<const fiore::Literal*>()) noexcept = 0;
    virtual void setBound(int64_t bound) noexcept = 0;
    virtual void useVolatileClauses() noexcept = 0;
    virtual const fiore::Core* getCore()  noexcept = 0;
};


fiore::clingo::ClingoResult satUnsat(AmosumSearchBackend& backend, const Progression& progression) noexcept;

fiore::clingo::ClingoResult unsatSat(AmosumSearchBackend& backend, const Progression& progression) noexcept;

fiore::clingo::ClingoResult binarySearch(AmosumSearchBackend& backend) noexcept;


fiore::clingo::ClingoResult usc(AmosumSearchBackend& backend) noexcept;


namespace amosumSearch {

    inline int64_t maxPossibleValue(const AmosumConstraint* constraint) noexcept{
        int64_t value = 0;
        for(const ProgramGroup& g: constraint->groups){
            if(g.aux) continue;
            int64_t best = 0;
            for(const fiore::Literal* literal: g.members) best = std::max(best, constraint->weight(literal));
            value += best;
        }
        return value;
    }
    inline int64_t minPossibleValue(const AmosumConstraint* constraint) noexcept{
        int64_t value = 0;
        for(const ProgramGroup& g: constraint->groups){
            if(g.aux) continue;
            int64_t worst = 0;
            for(const fiore::Literal* literal: g.members) worst = std::min(worst, constraint->weight(literal));
            value += worst;
        }
        return value;
    }

    inline AmosumClingoAssignment* acceptModel(fiore::ClingoAssignment* answerset, const fiore::clingo::ClingoResult& result, AmosumClingoAssignment* best) noexcept{
        AmosumClingoAssignment* a = static_cast<AmosumClingoAssignment*>(answerset);
        a->result = result;
        if(best != nullptr) fiore::AnswersetsPool::getInstance()->deleteAnswerset(best);
        a->setAsBestKnown();
        a->result.unkown();
        if(amosumPrintMode() != AmosumPrintMode::LastModel) a->printAssignment();
        return a;
    }

    inline fiore::clingo::ClingoResult optimum(AmosumClingoAssignment* best) noexcept{
        best->result.optimum();
        return best->result;
    }

    inline fiore::clingo::ClingoResult solveOnce(AmosumSearchBackend& backend) noexcept{
        auto [a, result] = backend.solve();
        if(!result.isSat()) return result;
        a->result = result;
        a->setAsBestKnown();
        return a->result;
    }
}
