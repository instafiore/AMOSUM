#pragma once
#include <iostream>
#include <clingo.h>
#include <vector>
#include <memory>
#include <unordered_set>
#include "amosum/core/cpp/utility.h"
#include "fiore/utils/logger.h"
#include "fiore/model/program.h"
#include "fiore/model/assigment.h"

enum class AmosumPrintMode{ EachModel, LastModel, CostOnly, ProgressionLastModel };
AmosumPrintMode amosumPrintMode() noexcept;         

struct ProgramGroup{
    std::string id;
    std::vector<const fiore::Literal*> members;
    bool aux = false;
};

struct AmosumConstraint: public fiore::PBConstraint{
    std::string id;
    std::string type;
    bool ge;
    std::vector<ProgramGroup> groups;
    std::vector<clingo_literal_t> groupsAtoms;

    AmosumConstraint(const fiore::Program* program, int64_t bound, fiore::Vector<const fiore::Literal*>* literals, fiore::UMNWeightFunction* weightFunction) noexcept
        : fiore::PBConstraint(program, bound, literals, weightFunction), ge(true){}

    inline std::string toString() const noexcept override{ std::ostringstream out; out<<"AmosumConstraint("<<id<<", "<<type<<", "<<groups.size()<<" groups, "<<(ge ? ">= " : "<= ")<<bound<< ")"; return out.str();};
};



class AmosumProgram: public fiore::Program{
public:
    std::vector<AmosumConstraint*> amosumConstraints;
    AmosumConstraint* amomaximizeConstraint;
    std::vector<std::unique_ptr<fiore::Vector<const fiore::Literal*>>> pbLiterals;
    std::vector<std::unique_ptr<fiore::UMNWeightFunction>> pbWeightFunctions;
    struct AmosumGrounder: fiore::Program::ProgramGrounder{
        fiore::Program* ground(const std::vector<std::string>& ASPInputs) override;
    protected:
        fiore::Program* createProgram() const override;
    };

    AmosumProgram() = default;
};

struct AmosumClingoAssignment: public fiore::ClingoAssignment{
    int64_t amosumCost = 0;
    AmosumClingoAssignment(AmosumProgram* program, const size_t number, const clingo_model_t* model, const fiore::AssignmentType type = fiore::AssignmentType::StableModel):
        fiore::ClingoAssignment(program, number, model, type, &SETTINGS::auxRegex){ initAmosum(model); }
    AmosumClingoAssignment(AmosumProgram* program, const clingo_model_t* model, const fiore::AssignmentType type = fiore::AssignmentType::StableModel):
        fiore::ClingoAssignment(program, model, type, &SETTINGS::auxRegex){ initAmosum(model); }
    void initAmosum(const clingo_model_t* model);
    void printAssignment(std::string prefix = "") noexcept override;
    std::string costLine() const noexcept;
};
