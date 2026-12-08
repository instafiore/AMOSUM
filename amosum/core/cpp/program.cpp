#include "amosum/core/cpp/program.h"
#include <algorithm>
#include <map>
#include "fiore/model/program.h"
#include "fiore/model/assigment.h"
#include "fiore/utils/argparse.h"
#include <iostream>

namespace {
    struct GroupElement{
        const fiore::Literal* literal;
        int64_t weight;
        std::string groupId;
        std::string tuple;
        bool aux;
    };

    struct AggregateData{
        std::vector<GroupElement> elements;
        std::vector<clingo_literal_t> groupsAtoms;
        int64_t bound = 0;
        bool ge = true;
        std::string type;
    };
}

fiore::Program* AmosumProgram::AmosumGrounder::createProgram() const{
    return new AmosumProgram();
}



namespace {

    struct NormalizeResult{
        std::vector<ProgramGroup> groups;
        fiore::UMNWeightFunction* w;
    };

    struct WeightedGroup{
        std::string id;
        std::vector<std::pair<const fiore::Literal*, int64_t>> members;
        bool aux = false;
    };

    NormalizeResult normalize(AmosumProgram* p, const std::string& aggregateId, const bool eo, const std::vector<GroupElement>& elements){
        std::map<std::string, WeightedGroup> byId;
        std::map<std::string, std::vector<const GroupElement*>> byTuple;

        for(const GroupElement& e: elements){
            WeightedGroup& g = byId[e.groupId];
            g.id = e.groupId;
            g.aux = g.aux || e.aux;
            g.members.emplace_back(e.literal, e.weight);
            if(!e.tuple.empty()) byTuple[e.tuple].push_back(&e);
        }

        std::vector<WeightedGroup> extra;
        for(const auto& [tuple, es]: byTuple){
            if(es.size() < 2) continue;
            std::vector<const fiore::Literal*> lits;
            for(const GroupElement* e: es){
                lits.push_back(e->literal);
                WeightedGroup& g = byId[e->groupId];
                std::find_if(g.members.begin(), g.members.end(), [e](const auto& m){ return m.first == e->literal; })->second = 0;
            }
            const fiore::Literal* x = p->addDisjunction(lits, "__tuple__(" + aggregateId + "," + tuple + ")");
            WeightedGroup g{"__tuple__" + tuple, {{x, es.front()->weight}}};
            if(eo) g.members.emplace_back(p->mapLiteralId2Literal->literal(fiore::not_(x->id)), 0);
            extra.push_back(std::move(g));
            p->maxLiteralId = std::max(p->maxLiteralId, static_cast<uint32_t>(std::abs(x->id)));
        }

        for(auto& [id, g]: byId){
            std::map<int64_t, std::vector<const fiore::Literal*>> byWeight;
            for(const auto& [l, w]: g.members) byWeight[w].push_back(l);
            std::vector<std::pair<const fiore::Literal*, int64_t>> members;
            for(const auto& [w, ls]: byWeight){
                if(ls.size() == 1){ members.emplace_back(ls.front(), w); continue; }
                members.emplace_back(p->addDisjunction(ls, "__same__(" + aggregateId + "," + id + "," + std::to_string(w) + ")"), w);
            }
            g.members = std::move(members);
        }

        fiore::UMNWeightFunction* w = new fiore::UMNWeightFunction(p->maxLiteralId + 1);
        std::vector<ProgramGroup> groups;
        auto add = [&](WeightedGroup& g){
            ProgramGroup pg{g.id, {}, g.aux};
            for(const auto& [l, weight]: g.members){ pg.members.push_back(l); w->set(l->id, weight); }
            groups.push_back(std::move(pg));
        };
        for(auto& [id, g]: byId) add(g);
        for(WeightedGroup& g: extra) add(g);
        return {std::move(groups), w};
    }
}

AmosumPrintMode amosumPrintMode() noexcept{
    static const AmosumPrintMode mode = [](){
        const std::string v = fiore::ArgParse::getInstance()->get(fiore::CONSTANTS::verboseKey);
        if(v == fiore::CONSTANTS::verboseLastModel) return AmosumPrintMode::LastModel;
        if(v == fiore::CONSTANTS::verboseCostOnly) return AmosumPrintMode::CostOnly;
        if(v == fiore::CONSTANTS::verboseProgressionLastModel) return AmosumPrintMode::ProgressionLastModel;
        return AmosumPrintMode::EachModel;
    }();
    return mode;
}

fiore::Program* AmosumProgram::AmosumGrounder::ground(const std::vector<std::string>& ASPInputs){
    AmosumProgram* p = static_cast<AmosumProgram*>(fiore::Program::ProgramGrounder::ground(ASPInputs));
    p->amomaximizeConstraint = nullptr;
    std::map<std::string, AggregateData> aggregates;

    for(const fiore::Literal* plit: *p->restLiterals.get()){
        LOG(fiore::LogLevel::DEBUG, "Literal: ", plit);

        clingo_symbol_t symbol;
        handle_error(clingo_parse_term(plit->name.c_str(), nullptr, nullptr, 0, &symbol));
        if(clingo_symbol_type(symbol) != clingo_symbol_type_function) continue;

        char const* name;
        handle_error(clingo_symbol_name(symbol, &name));
        clingo_symbol_t const* args;
        size_t n;
        handle_error(clingo_symbol_arguments(symbol, &args, &n));
        const std::string predicate(name);

        if(predicate == SETTINGS::PREDICATE_GROUP && n == 5){
            AggregateData& a = aggregates[from_symbol_to_string(args[4])];
            const fiore::Literal* lit = p->literalByName(from_symbol_to_string(args[0]));
            if(lit == nullptr) continue;
            const bool plus = from_symbol_to_string(args[1]) == "\"+\"";
            if(!plus) lit = p->mapLiteralId2Literal->literal(not_(lit->id));
            
            int w;
            handle_error(clingo_symbol_number(args[2], &w));
            std::string tuple = "";
            char const* elementName;
            handle_error(clingo_symbol_name(args[0], &elementName));
            clingo_symbol_t const* elementArgs;
            size_t elementN;
            handle_error(clingo_symbol_arguments(args[0], &elementArgs, &elementN));
            if(std::string(elementName) == "__element__" && elementN == 3) tuple = from_symbol_to_string(elementArgs[1]);
            a.elements.push_back({lit, w, from_symbol_to_string(args[3]), tuple, !plus});
            a.groupsAtoms.push_back(plit->id);
        }
        else if((predicate == SETTINGS::PREDICATE_LB || predicate == SETTINGS::PREDICATE_UB) && n == 2){
            AggregateData& a = aggregates[from_symbol_to_string(args[1])];
            int b;
            handle_error(clingo_symbol_number(args[0], &b));
            a.bound = b;
            a.ge = predicate == SETTINGS::PREDICATE_LB;
        }
        else if(predicate == SETTINGS::PREDICATE_AUX && n == 2){
            aggregates[from_symbol_to_string(args[0])].type = from_symbol_to_string(args[1]);
        }
    }

    for(auto& [id, a]: aggregates){
        if(a.elements.empty()) continue;

        const bool eo = a.type == "ge_eo" || a.type == "le_eo";
        NormalizeResult normalizeResult = normalize(p, id, eo, a.elements);
        fiore::Vector<const fiore::Literal*>* v = new fiore::Vector<const fiore::Literal*>();
        fiore::UMNWeightFunction* w = normalizeResult.w;
        p->pbWeightFunctions.emplace_back(w);
        p->pbLiterals.emplace_back(v);
        AmosumConstraint* c = new AmosumConstraint(p, a.bound, v, w);
        c->id = id;
        c->type = a.type;
        c->ge = a.ge;
        c->groupsAtoms = std::move(a.groupsAtoms);
        c->groups = std::move(normalizeResult.groups);
        if(c->type == "amomaximize"){
            if(p->amomaximizeConstraint != nullptr) fiore::setExitCode(fiore::CONSTANTS::ERROR_CODE, true, "At most one amomaximize statement can be declared!");

            p->amomaximizeConstraint = c;
        }

        LOG(fiore::LogLevel::DEBUG, "AmosumConstraint: ", c->toString());
        p->pBConstraints.emplace_back(c);
        p->amosumConstraints.emplace_back(c);
    }

    return p;
}

void AmosumClingoAssignment::initAmosum(const clingo_model_t* model) {
    amosumCost = 0;
    const AmosumProgram* p = static_cast<const AmosumProgram*>(this->program);
    const AmosumConstraint* amomaximize = p->amomaximizeConstraint;
    if(amomaximize == nullptr) return;

    for(const ProgramGroup& g: amomaximize->groups){
        for(const fiore::Literal* literal: g.members){
            bool isTrue;
            handleError(clingo_model_is_true(model, literal->id, &isTrue));
            if(isTrue){ amosumCost += amomaximize->weight(literal); break; }
        }
    }
}

void AmosumClingoAssignment::printAssignment(std::string prefix) noexcept{
    const AmosumProgram* p = static_cast<const AmosumProgram*>(this->program);
    if(p->amomaximizeConstraint == nullptr){ fiore::ClingoAssignment::printAssignment(prefix); return; }
    prefix += "Amomaximize Cost: " + std::to_string(this->amosumCost) + " ";
    const AmosumPrintMode mode = amosumPrintMode();
    if(mode == AmosumPrintMode::CostOnly || mode == AmosumPrintMode::ProgressionLastModel){
        std::cout << prefix << "Wall Time: " << std::to_string(fiore::getWallTime()) << "s" << std::endl;
        return;
    }
    fiore::ClingoAssignment::printAssignment(prefix);
}

std::string AmosumClingoAssignment::costLine() const noexcept{
    const std::string status = result.isOptimum() ? " Optimum" : (result.isOptimumUnkownSat() ? " Unkown" : "");
    return "Amomaximize Cost: " + std::to_string(amosumCost) + status;
}