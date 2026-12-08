#pragma once
#include "../utils/utility.h"
#include "../clingo/utilityClingo.h"
#include "../utils/logger.h"



namespace fiore {

struct ClingoPropagator;
struct ClingoSolver;

struct ClingoPropagatorInitializer{

    void init(clingo_propagate_init* _init, ClingoSolver* propagator) noexcept;
    ClingoPropagatorInitializer(): nt(0), first(true){}

    std::vector<const SolvingLiteral*> globalSoftSolvingLiterals;
    std::unique_ptr<MapLiteralId2Literal> mapSoftSlitId2SoftSlit;
    size_t nt;
    size_t maxSoftSolverLiteralId;

    inline void initiliazeAgain(){ first = true; }
    Vector<const Literal*> programAtomRestNoFact;
    Vector<const Literal*> factsVectorProgramLiterals;
    std::unordered_map<clingo_literal_t, clingo_literal_t> mapSoftPlit2SoftSlit;
    inline bool isFact(clingo_literal_t plit) noexcept { return factsSetProgramLiterals.find(plit) != factsSetProgramLiterals.end(); }
private:
    std::unordered_set<clingo_literal_t> factsSetProgramLiterals;
    bool first;
};

bool initImplementation(clingo_propagate_init_t *init, ClingoPropagator* propagator);

struct ClingoPropagator{

    ClingoPropagator(std::string name, ClingoSolver* const solver, const bool watchOppositePolarityLiterals = false, const clingo_clause_type_t clauseType = clingo_clause_type_learnt):solver(solver), firstTime(true), name(name), enabled(true), watchOppositePolarityLiterals(watchOppositePolarityLiterals), clauseTypeGlobal(clauseType){}

    bool (*init)(clingo_propagate_init_t *init, ClingoPropagator* propagator) = nullptr;

    bool (*propagate)(clingo_propagate_control_t *control, clingo_literal_t const *changes, size_t size, ClingoPropagator* propagator) = nullptr;

    void (*undo)(clingo_propagate_control_t const *control, clingo_literal_t const *changes, size_t size, ClingoPropagator* propagator) = nullptr;

    bool (*check)(clingo_propagate_control_t *control, ClingoPropagator* propagator) = nullptr;

    bool (*decide)(clingo_id_t thread_id, clingo_assignment_t const *assignment, clingo_literal_t fallback, ClingoPropagator* propagator, clingo_literal_t *decision) = nullptr;

    virtual const Vector<const Literal*>& programLiterals() = 0;


    ClingoSolver* const  solver;
    std::vector<const SolvingLiteral*> ownedSolvingLiterals;
    


    friend bool initImplementation(clingo_propagate_init_t *init, ClingoPropagator* propagator);

    #ifdef __debug__
        inline std::unordered_map<std::string, double> getStatistics() const { return stats; }
        inline void resetTimes(){ for(auto&[key, value]: this->stats) value = 0; }
        inline void increaseStat(std::string key, double increase){ 
            auto it = this->stats.find(key); 
            it == this->stats.end() ? this->stats[key] = increase : it->second += increase;
        }
    #endif
    inline void setName(std::string name){ this->name = name; };
    inline std::string getName() const { return this->name; };
    virtual ~ClingoPropagator() = default;
    inline void enable() noexcept{ enabled = true;}
    inline void disable() noexcept{ enabled = false;}
    virtual inline bool isEnabled() const noexcept{ return enabled;}
    
    bool clearIfNotEnabledInInit(clingo_propagate_init* init);
    std::vector<const Literal*> solvingLiteralIdsToSolvingLiterals(clingo_literal_t const *changes, size_t size)noexcept;
    inline std::vector<const Literal*> solvingLiteralIdsToSolvingLiterals(const std::vector<clingo_literal_t>& changes)noexcept{ return solvingLiteralIdsToSolvingLiterals(changes.data(), changes.size()); }
    std::vector<const Literal*> solvingLiteralIdsToSolvingLiterals(const std::unordered_set<clingo_literal_t>& changes)noexcept;
    inline const Literal* solvingLiteralIdToSolvingLiteral(const clingo_literal_t& lit)noexcept{ return solvingLiteralIdsToSolvingLiterals(&lit, 1)[0]; }
    void removeWatchAll(clingo_propagate_init* init);

    inline bool addClause(const clingo_propagate_init* control, const std::vector<clingo_literal_t>& clause) noexcept{ return _addClause(control, clause, true);}
    inline bool addClause(const clingo_propagate_control* control, const std::vector<clingo_literal_t>& clause, const clingo_clause_type_t clauseType = CONSTANTS::NONE32) noexcept{ return _addClause(control, clause, false, clauseType);}
    inline void updateClauseTypeGlobal(clingo_clause_type_t clauseTypeGlobal) noexcept{ this->clauseTypeGlobal = clauseTypeGlobal; }
    inline bool isVolatileClauseType() const noexcept{ return clauseTypeGlobal == clingo_clause_type_volatile || clauseTypeGlobal == clingo_clause_type_volatile_static; }

protected: 
    virtual void initFirstTime(clingo_propagate_init* _init);
    #ifdef __debug__
        std::unordered_map<std::string, double> stats;
    #endif
    bool firstTime;
    std::string name;
    bool enabled;
    const bool watchOppositePolarityLiterals;
    std::vector<clingo_literal_t> watchedLiterals;
    clingo_clause_type_t clauseTypeGlobal;

    bool _addClause(const void *control, const std::vector<clingo_literal_t>& clause, const bool isInitControl, const clingo_clause_type_t clauseType = CONSTANTS::NONE32) noexcept;
};
        
std::ostream& operator<<(std::ostream& out, const ClingoPropagator& p);

}
