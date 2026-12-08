#pragma once
#include "fiore/model/propagatorPBConstraint.h"
#include "amosum/core/cpp/program.h"
#include "amosum/core/cpp/propagator.h"

struct AmoclingoPropagator: public fiore::PropagatorPBConstraint{

    AmoclingoPropagator(std::string name, fiore::ClingoSolver* solver, AmosumConstraint* constraint, const std::string& reason = "nomin", const std::string& lazy = SETTINGS::FALSE_STR, const clingo_clause_type_t clauseType = clingo_clause_type_learnt) noexcept;

    AmosumConstraint* const constraint;
    const bool ge;
    const bool eo;
    const AmosumOptions options;
    AmosumSolvingGroups solvingGroups;

protected:
    fiore::PropagatorPBConstraintImplementation* createImplementation() noexcept override;
    void initFirstTime(clingo_propagate_init* _init) noexcept override;

private:
    std::vector<std::unique_ptr<fiore::SolvingLiteral>> memberSolvingLiterals;
};
