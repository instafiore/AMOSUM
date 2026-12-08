#pragma once
#include <iostream>
#include <clingo.h>
#include <vector>
#include <memory>
#include <unordered_set>
#include "fiore/utils/logger.h"
#include "fiore/model/program.h"
#include "fiore/model/solver.h"
#include "amosum/core/cpp/utility.h"
#include "amosum/core/cpp/program.h"
#include "amosum/core/cpp/search/algorithms.h"
#include "amosum/amoclingo/cpp/propagator.h"

class AmosumClingoSolver: public fiore::ClingoSolver{
protected:
    fiore::Program* groundProgram(const std::vector<std::string>& ASPInputs) noexcept override;
public:
    AmosumClingoSolver(std::string reason = "nomin", std::string lazy = SETTINGS::FALSE_STR): ClingoSolver(),  maximizer(nullptr), reason(std::move(reason)), lazy(std::move(lazy)){}

    void init(const std::vector<std::string>& ASPInputs) noexcept;
    fiore::ClingoAssignment* createAssignment(const clingo_model_t* model) override{ return new AmosumClingoAssignment(static_cast<AmosumProgram*>(program.get()), model);}
    std::vector<AmoclingoPropagator*> amosumPropagators;
    AmoclingoPropagator* maximizer;
private:
    const std::string reason;
    const std::string lazy;
};

struct AmosumClingoBackend: public AmosumSearchBackend{
    explicit AmosumClingoBackend(AmosumClingoSolver& solver) noexcept;
    AmosumConstraint* amomaximize() noexcept override;
    std::pair<AmosumClingoAssignment*, fiore::clingo::ClingoResult> solve(const std::vector<const fiore::Literal*>& assumptions = std::vector<const fiore::Literal*>()) noexcept override;
    void setBound(int64_t bound) noexcept override;
    void useVolatileClauses() noexcept override;
    const fiore::Core* getCore()  noexcept override;
private:
    AmosumClingoSolver& solver;
};
