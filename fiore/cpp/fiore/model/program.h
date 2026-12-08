#pragma once
#include "../utils/utility.h"
#include "../clingo/utilityClingo.h"
#include "../clingo/stop.h"
#include "../utils/logger.h"


namespace fiore {

struct Program;
struct ClingoSolver;
struct Assignment;

struct Rule{
    bool choice;
    std::vector<uint32_t> head;
    std::vector<clingo_literal_t> body;

    virtual std::string toString(MapLiteralId2Literal* mapLiteralId2Literal = nullptr) const;
    Rule(bool choice, std::vector<uint32_t>&& head, std::vector<clingo_literal_t>&& body)noexcept: choice(choice), head(head), body(body){}
    virtual ~Rule() = default;
};

struct WeightRule: public Rule{
    int64_t lowerBound;
    WeightRule(bool choice, std::vector<uint32_t>&& head, std::vector<clingo_literal_t>&& body, const int64_t& lower_bound) noexcept: Rule(choice, std::move(head), std::move(body)), lowerBound(lower_bound){}
    std::string toString(MapLiteralId2Literal* mapLiteralId2Literal = nullptr) const override{ mapLiteralId2Literal->literal(CONSTANTS::NONE32); throw Args::BaseException("Aggregates not supported in this version"); return ""; };
};

struct PBConstraint{

    const Program* program;
    int64_t bound;
    UMNWeightFunction*  weightFunction;
    Vector<const Literal*>* ownedLiterals;
    int64_t preprocessedSum;

    PBConstraint(const Program* program, const int64_t bound = 0, Vector<const Literal*>* literals = nullptr, UMNWeightFunction*  weightFunction = nullptr) noexcept;
    
    inline int64_t weight(const fiore::Literal* l) const noexcept { return weightFunction->at(l->id); }
    inline void updateBound(const int64_t& bound)noexcept{ this->bound = bound; }
    inline virtual std::string toString() const noexcept{ std::ostringstream out; out<<"PBConstraint("<<ownedLiterals<<", "<<preprocessedSum<<", "<<bound<< ")"; return out.str();};

   virtual ~PBConstraint() = default;
} ;

std::ostream& operator<<(std::ostream& out, const PBConstraint& pb);

typedef std::vector<const Literal*>::iterator indexesLiterals;

struct Program{

    std::vector<std::unique_ptr<PBConstraint>> pBConstraints;
    std::vector<std::unique_ptr<Rule>> rules;
    std::unique_ptr<MapLiteralId2Literal> mapLiteralId2Literal;
    std::unique_ptr<UMNWeightFunction> weightFunction;
    std::unique_ptr<Vector<const Literal*>> softLiterals;
    std::unique_ptr<Vector<const Literal*>> restLiterals;
    std::unordered_map<std::string, const Literal*> mapLiteralName2Literal;
    std::unordered_map<clingo_symbol_t, const Literal*> mapLiteralSymbol2Literal;
    std::unordered_set<clingo_atom_t> softAtomIds;
    bool readRestLiterals = false;
    uint32_t maxSoftLiteralId;
    uint32_t maxOriginLiteralId;
    uint32_t maxLiteralId;
    std::unordered_set<int64_t> weights;
    std::unique_ptr<PerfectNHash<clingo_literal_t, clingo_literal_t>> mapTarget2External;
    const int64_t ZEROCOST = 0;
    inline bool orderSoftLiterals(const Literal* a, const Literal* b) const noexcept{ return byDescendingWeight(a,b); }
    bool byDescendingWeight(const Literal* a, const Literal* b) const noexcept;
    inline bool isWeighted() const noexcept{ return weights.size() > 1; }
    inline bool isUnWeighted() const noexcept{ return weights.size() == 1; }
    inline const Literal* literalBySymbol(clingo_symbol_t symbol) const noexcept{ auto it = mapLiteralSymbol2Literal.find(symbol); return it != mapLiteralSymbol2Literal.end() ? it->second : nullptr; }
    inline bool isSoft(clingo_literal_t literalId) const noexcept{ return softAtomIds.count(std::abs(literalId)) > 0; }

    clingo_control* ctl;
    clingo_backend_t * bk;
        
    static int64_t preprocessCost(Vector<const Literal*>&  softLiterals, UMNWeightFunction& weightFunction, MapLiteralId2Literal* mapLiteralId2Literal)noexcept;
    static std::vector<std::pair<const Literal*, const Literal*>> bothPolarityLiterals(Vector<const Literal*>& softLiterals, MapLiteralId2Literal* mapLiteralId2Literal)noexcept;
    static std::unordered_map<clingo_atom_t, std::vector<const Literal*>> groupById(Vector<const Literal*>& literals)noexcept;

    int64_t preprocessedCost;
    void addRule(Rule* &&rule, bool adding2Backend = false) noexcept;
    Literal* freshLiteral() noexcept;
    Literal* externalLiteral(clingo_external_type_e type = clingo_external_type_false) noexcept;
    void openBackend() noexcept { if(bk != nullptr) return; handleError(clingo_control_backend(ctl, &bk)); handleError(clingo_backend_begin(bk)); }
    void closeBackend() noexcept { if(bk == nullptr) return; handleError(clingo_backend_end(bk)); bk = nullptr; }
    PBConstraint* addPBConstraint(int64_t bound = 0, Vector<const Literal*>* &&literals = nullptr, UMNWeightFunction* weightFunction = nullptr)noexcept;
    std::string literalIdsToString(const std::vector<clingo_literal_t> literalIds) noexcept;
    inline const int64_t& weight(const clingo_literal_t& literalId) const {return (uint32_t)std::abs(literalId) > maxSoftLiteralId ? ZEROCOST : weightFunction->at(literalId);}
    inline std::string weightsToString(bool useLiteralIds = false) noexcept{ return weightFunction->toString(!useLiteralIds ? mapLiteralId2Literal.get() : nullptr); }
    inline std::string toString() noexcept{ std::vector<std::string> res; for(const std::unique_ptr<Rule>& r: rules) res.push_back(r->toString(mapLiteralId2Literal.get())); return join("\n", std::move(std::move(res)));}
    std::vector<Cluster> partition(size_t minSize = CONSTANTS::INFPlus32, size_t m = CONSTANTS::NONE64, Vector<const Literal*>* targetLiterals = nullptr)noexcept;
    std::pair<Vector<const Literal*>, std::vector<size_t>>  flatPartition(size_t minSize = CONSTANTS::INFPlus32, size_t m = CONSTANTS::NONE64, Vector<const Literal*>* targetLiterals = nullptr)noexcept;
    UMNWeightFunction* createWeightsPartitioned(const std::vector<Cluster>& clusters, int64_t (*functionRepresentativeWeight)(const Cluster&, UMNWeightFunction*))noexcept;
    inline const Literal* literalByName(std::string name) const noexcept{ auto it = mapLiteralName2Literal.find(name); return it != mapLiteralName2Literal.end() ? it->second : nullptr;}
    bool isOptimizationProblem;

    virtual ~Program(){
        if(ctl != nullptr){
            clingo_control_t* own = ctl;
            clingo::controlToInterrupt.compare_exchange_strong(own, nullptr);
            clingo_control_free(ctl);
        }
    }

    friend ClingoSolver;
    void setPolaritiesLocalSearch(const Assignment* ass = nullptr, Vector<const Literal *>* literals = nullptr) noexcept;
    void setPolarityLocalSearch(const Literal* l, bool polarity) noexcept { setPolarityLocalSearch(l->id, polarity); }
    void setPolarityLocalSearch(const clingo_literal_t l, bool polarity) noexcept;
    void pinLocalSearch(const clingo_literal_t l) noexcept;
    void unpinLocalSearch(const clingo_literal_t l) noexcept;
    const fiore::Literal* addDisjunction(const std::vector<const fiore::Literal*>& literals, const std::string& name) noexcept;
    inline clingo_literal_t TOP() const noexcept { return top; }
    inline clingo_literal_t BOTTOM() const noexcept { return bottom; }
protected:
    size_t priorityPolarity;
    bool negativeWeights;
    
    struct ProgramGrounder{

        ProgramGrounder();

        void addArgControl(std::string key, std::string value = std::string()) noexcept;

        static inline bool minimize(clingo_weight_t priority, clingo_weighted_literal_t const *literals, size_t size, void *data){
            Program::ProgramGrounder* g = (Program::ProgramGrounder*)data;
            if(!g->first) return true;
            #ifdef __debug__
                LOG(LogLevel::INFO_1," Minimize Callback size soft: ",size);
            #endif 
            g->program->maxSoftLiteralId = 0;
            g->program->negativeWeights = false;
            for(size_t i = 0; i < size; ++i){
                const clingo_literal_t &literalId = literals[i].literal;
                const clingo_atom_t &atomId = std::abs(literals[i].literal);
                #ifdef __debug__
                    LOG(LogLevel::DEBUG,"Adding soft literal: ",literalId, " with weight: ",literals[i].weight);
                #endif
                if(g->program->maxSoftLiteralId < atomId) g->program->maxSoftLiteralId = atomId;
                const clingo_weight_t &w =  literals[i].weight;
                g->program->weights.emplace(w);
                g->program->negativeWeights |= w < 0;
                g->weightDict[literalId] += w;
            }
            #ifdef __debug__
                LOG(LogLevel::DEBUG," weightDictSize: ",g->weightDict.size());
                LOG(LogLevel::DEBUG," weightDict: ",g->weightDict);
            #endif
            g->program->isOptimizationProblem = size > 0;
            return true;
        }
        virtual Program* ground(const std::vector<std::string>& ASPInputs);
        virtual ~ProgramGrounder() = default;
        
    protected:
        virtual Program* createProgram() const { return new Program(); }
        
       
    private: 
        Program* program;
        std::vector<std::string> arguments;
        std::unordered_map<clingo_literal_t, clingo_weight_t> weightDict;
        bool first;
    };
    Program();
    void backendAddRule(const Rule* rule) noexcept;
    clingo_literal_t top;
    clingo_literal_t bottom;
};


std::ostream& operator<<(std::ostream& out, Program& prog);

}
