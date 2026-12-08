#include "amosum/core/cpp/propagator.h"
#include <algorithm>

AmosumThreadGroup::AmosumThreadGroup(const AmosumSolvingGroup& g) noexcept:
    ordL(g.literals), countUndef(g.literals.size()),
    maxUndI(g.literals.empty() ? NONE_INDEX : g.literals.size() - 1), minUndI(g.literals.empty() ? NONE_INDEX : 0),
    movedLiterals(&g.movedLiterals), movedNotFalse(g.movedLiterals.size()), trueLiteral(SETTINGS::NONE_LITERAL), trueIsMoved(false){
    for(size_t i = 0; i < ordL.size(); ++i) ordI[ordL[i]] = i;
}

std::pair<clingo_literal_t, clingo_literal_t> AmosumThreadGroup::updateMax(const fiore::PerfectInterpretation& I, bool all, bool update, clingo_literal_t assumingUnd) noexcept{
    const clingo_literal_t prev = maxUnd();
    const int64_t start = all ? (int64_t)ordL.size() - 1 : (maxUndI != NONE_INDEX ? (int64_t)maxUndI - 1 : -1);
    for(int64_t i = start; i >= 0; --i){
        const clingo_literal_t l = ordL[i];
        if(I.isUndef(l) || (assumingUnd != SETTINGS::NONE_LITERAL && std::abs(l) == std::abs(assumingUnd))){
            if(update) maxUndI = i;
            return {l, prev};
        }
    }
    if(update) maxUndI = NONE_INDEX;
    return {SETTINGS::NONE_LITERAL, prev};
}

std::pair<clingo_literal_t, clingo_literal_t> AmosumThreadGroup::updateMin(const fiore::PerfectInterpretation& I, bool all, bool update, clingo_literal_t assumingUnd) noexcept{
    const clingo_literal_t prev = minUnd();
    const size_t start = all ? 0 : (minUndI != NONE_INDEX ? minUndI + 1 : ordL.size());
    for(size_t i = start; i < ordL.size(); ++i){
        const clingo_literal_t l = ordL[i];
        if(I.isUndef(l) || (assumingUnd != SETTINGS::NONE_LITERAL && std::abs(l) == std::abs(assumingUnd))){
            if(update) minUndI = i;
            return {l, prev};
        }
    }
    if(update) minUndI = NONE_INDEX;
    return {SETTINGS::NONE_LITERAL, prev};
}

void AmosumThreadGroup::remove(const clingo_literal_t l, const fiore::PerfectInterpretation& I) noexcept{
    auto it = ordI.find(l);
    if(it == ordI.end()) return;
    const size_t li = it->second;
    ordI.erase(it);
    for(size_t k = li + 1; k < ordL.size(); ++k) ordI[ordL[k]] -= 1;
    ordL.erase(ordL.begin() + li);
    updateMax(I, true, true);
    updateMin(I, true, true);
}

AmosumOptions::AmosumOptions(const std::string& reason, const std::string& lazy) noexcept:
    fullTrueReason(reason == "ijcai"),
    minimizeOnTheFly(reason == "minfly" || reason == "min"),
    lazyActive(lazy != SETTINGS::FALSE_STR),
    lazyThreshold(lazy == SETTINGS::FALSE_STR || lazy == SETTINGS::LAZY_HYBRID),
    lazyPerc(lazy == SETTINGS::TRUE_STR ? 1.0 : (lazyThreshold ? 0.0 : std::stod(lazy))){}

AmosumSolvingGroups buildSolvingGroups(const AmosumConstraint& constraint, const std::function<clingo_literal_t(clingo_literal_t)>& solverLiteral, std::unique_ptr<fiore::PerfectWeightFunction>& weight){
    AmosumSolvingGroups out;
    int64_t constant = 0;
    const size_t nGroups = constraint.groups.size();
    std::vector<std::vector<clingo_literal_t>> members(nGroups);
    std::vector<std::vector<clingo_literal_t>> moved(nGroups);
    std::vector<std::unordered_set<clingo_literal_t>> movedSet(nGroups);
    std::map<clingo_literal_t, size_t> owner;
    std::map<clingo_literal_t, int64_t> merged;
    std::vector<bool> decided(nGroups, false);

    for(size_t gi = 0; gi < nGroups; ++gi){
        for(const fiore::Literal* plitLiteral: constraint.groups[gi].members){
            const clingo_literal_t plit = plitLiteral->id;
            const int64_t w = constraint.weight(plitLiteral);
            const clingo_literal_t slit = solverLiteral(plit);
            if(slit == fiore::CONSTANTS::BOTTOM) continue;
            if(slit == fiore::CONSTANTS::TOP){ decided[gi] = true; constant += w; continue; }
            auto [it, inserted] = owner.emplace(slit, gi);
            if(inserted) members[gi].push_back(slit);
            else if(it->second != gi && movedSet[gi].insert(slit).second) moved[gi].push_back(slit);
            merged[slit] += w;
            out.elements[slit].insert(constraint.program->mapLiteralId2Literal->literal(plit));
        }
    }

    std::vector<std::string> ids;
    std::vector<bool> aux;
    for(const ProgramGroup& g: constraint.groups){ ids.push_back(g.id); aux.push_back(g.aux); }
    std::vector<clingo_literal_t> negatives;
    std::map<clingo_literal_t, size_t> movedFrom;
    for(const auto& [slit, w]: merged) if(w < 0) negatives.push_back(slit);
    while(!negatives.empty()){
        const clingo_literal_t s = negatives.back();
        negatives.pop_back();
        auto itw = merged.find(s);
        if(itw == merged.end() || itw->second >= 0) continue;
        const int64_t w = itw->second;
        const size_t gi = owner.at(s);
        if(movedSet[gi].insert(s).second) moved[gi].push_back(s);
        movedFrom.emplace(s, gi);
        owner.erase(s);
        merged.erase(itw);
        constant -= std::abs(w);
        const clingo_literal_t ns = fiore::not_(s);
        if(owner.find(ns) == owner.end()){
            if(auto mf = movedFrom.find(ns); mf != movedFrom.end()){
                const size_t gk = mf->second;
                owner.emplace(ns, gk);
                movedSet[gk].erase(ns);
                movedFrom.erase(mf);
            }else{
                owner.emplace(ns, members.size());
                members.push_back({ns});
                moved.emplace_back();
                movedSet.emplace_back();
                decided.push_back(false);
                ids.push_back(ids[gi] + "/not");
                aux.push_back(false);
            }
        }
        merged[ns] += std::abs(w);
        for(const fiore::Literal* l: out.elements[s]) out.elements[ns].insert(constraint.program->mapLiteralId2Literal->literal(fiore::not_(l->id)));
    }

    for(size_t gi = 0; gi < members.size(); ++gi) if(decided[gi]){ members[gi].clear(); moved[gi].clear(); }

    clingo_atom_t maxAtom = 1;
    for(const auto& [slit, gi]: owner) maxAtom = std::max<clingo_atom_t>(maxAtom, std::abs(slit));
    out.N = maxAtom + 1;
    weight.reset(new fiore::PerfectWeightFunction(out.N, 0));
    weight->set(fiore::CONSTANTS::TOP, constant);
    out.groupIndex.reset(new fiore::PerfectNHash<clingo_literal_t, size_t>(out.N, AmosumSolvingGroups::NO_GROUP));
    for(size_t gi = 0; gi < members.size(); ++gi){
        const std::unordered_set<clingo_literal_t>& ms = movedSet[gi];
        if(!ms.empty()) members[gi].erase(std::remove_if(members[gi].begin(), members[gi].end(), [&ms](const clingo_literal_t l){ return ms.count(l) > 0; }), members[gi].end());
        if(moved[gi].size() != ms.size()) moved[gi].erase(std::remove_if(moved[gi].begin(), moved[gi].end(), [&ms](const clingo_literal_t l){ return ms.count(l) == 0; }), moved[gi].end());
        if(members[gi].empty()) continue;

        AmosumSolvingGroup g{ids[gi], std::move(members[gi]), std::move(moved[gi]), aux[gi]};
        for(const clingo_literal_t slit: g.literals) weight->set(slit, merged[slit]);
        std::sort(g.literals.begin(), g.literals.end(), [&weight](const clingo_literal_t a, const clingo_literal_t b){
            return weight->at(a) != weight->at(b) ? weight->at(a) < weight->at(b) : a < b;
        });
        const size_t index = out.groups.size();
        for(const clingo_literal_t slit: g.literals) out.groupIndex->set(slit, index);
        for(const clingo_literal_t slit: g.movedLiterals) out.movedInto[slit].push_back(index);
        out.groups.push_back(std::move(g));
    }
    out.hasMovedLiterals = !out.movedInto.empty();
    return out;
}

AmosumPropagator::AmosumPropagator(fiore::PropagatorPBConstraint* abs, const AmosumSolvingGroups& groups_, const AmosumOptions& options, bool ge, bool eo, size_t threads) noexcept:
    fiore::PropagatorPBConstraintImplementation(abs), sg(groups_), options(options), ge(ge), amo(!eo),
    ownedGroupIndex(threads > 1 ? new fiore::PerfectNHash<clingo_literal_t, size_t>(groups_.N, AmosumSolvingGroups::NO_GROUP) : nullptr),
    groupIndex(ownedGroupIndex ? ownedGroupIndex.get() : groups_.groupIndex.get()),
    I(new fiore::PerfectInterpretation(groups_.N, fiore::TruthValue(fiore::TruthValue::U))),
    currentSum(constant()), mpsValue(constant()), maxDiff(0), decisionLevel(0), nextPhase(false), lastBound(abs->pbConstraint->bound),
    reasons(new fiore::PerfectNHash<clingo_literal_t, std::vector<clingo_literal_t>>(groups_.N)),
    slack(options.minimizeOnTheFly && ge ? new fiore::PerfectNHash<clingo_literal_t, int64_t>(groups_.N, 0) : nullptr){

    groups.reserve(sg.groups.size());
    for(size_t gi = 0; gi < sg.groups.size(); ++gi){
        const AmosumSolvingGroup& g = sg.groups[gi];
        groups.emplace_back(g);
        if(ownedGroupIndex) for(const clingo_literal_t l: g.literals) ownedGroupIndex->set(l, gi);
    }
    
    for(const AmosumThreadGroup& g: groups) mpsValue += contribution(g);
        for(const AmosumSolvingGroup& g: sg.groups){
        if(g.aux) continue;
        const int64_t maxW = weightOf(g.literals.back());
        const int64_t minW = (options.lazyActive || !amo) && g.movedLiterals.empty() ? weightOf(g.literals.front()) : 0;
        maxDiff = std::max(maxDiff, std::abs(maxW - minW));
    }
}

std::vector<clingo_literal_t> AmosumPropagator::initPropagation() noexcept{
    if(!(ge ? mps() < bound() : mps() > bound())) return {};
    reasons->get(fiore::CONSTANTS::BOTTOM).clear();
    return {fiore::CONSTANTS::BOTTOM};
}

int64_t AmosumPropagator::contribution(const AmosumThreadGroup& g) const noexcept{
    if(g.trueLiteral != SETTINGS::NONE_LITERAL) return g.trueIsMoved ? 0 : weightOf(g.trueLiteral);
    if(!ge && g.movedNotFalse > 0) return 0;
    return weightOf(ge ? g.maxUnd() : g.minUnd());
}

bool AmosumPropagator::lazyCondition() const noexcept{
    if(options.lazyThreshold) return ge ? mps() <= bound() + maxDiff : mps() >= bound() - maxDiff;
    if(ge) return mps() <= 0 || (double)bound() / (double)mps() >= options.lazyPerc;
    return bound() <= 0 || (double)mps() / (double)bound() >= options.lazyPerc;
}

const std::vector<clingo_literal_t>& AmosumPropagator::getReasonForLiteral(const clingo_literal_t& literalId) const noexcept{
    return reasons->at(literalId);
}

std::pair<bool, bool> AmosumPropagator::updatePhase(clingo_literal_t const *literalIds, size_t size, size_t dl) noexcept{
    decisionLevel = dl;
    bool changed = false;
    if(bound() != lastBound){ lastBound = bound(); changed = true; }
    for(size_t i = 0; i < size; ++i){
        const clingo_literal_t c = literalIds[i];
        if(c == fiore::CONSTANTS::TOP){ changed |= dl == 0; continue; }
        if(I->isTrue(c)) continue;
        I->set(c, fiore::TruthValue::T);
        if(isMemberHere(c)) changed |= onMemberTrue(c);
        if(isMemberHere(fiore::not_(c))) changed |= onMemberFalse(fiore::not_(c));
        if(sg.hasMovedLiterals){
            if(auto it = sg.movedInto.find(c); it != sg.movedInto.end()) for(const size_t gi: it->second) changed |= onMovedTrue(gi, c);
            if(auto it = sg.movedInto.find(fiore::not_(c)); it != sg.movedInto.end()) for(const size_t gi: it->second) changed |= onMovedFalse(gi);
        }
        if(dl == 0) simplify(c);
    }

    if(ge ? mps() < bound() : mps() > bound()){
        const clingo_literal_t bottom = fiore::CONSTANTS::BOTTOM;
        reasons->get(bottom).clear();
        if(slack) slack->set(bottom, bound() - mps());
        if(ge) explainMaxOfGroups(bottom, AmosumSolvingGroups::NO_GROUP);
        else if(amo) explainTrueOfGroups(bottom, AmosumSolvingGroups::NO_GROUP);
        else explainMinOfGroups(bottom, AmosumSolvingGroups::NO_GROUP);
        nextPhase = false;
        return {false, true};
    }
    nextPhase = changed && lazyCondition() && (!ge || currentSum < bound());
    return {true, false};
}

bool AmosumPropagator::onMemberTrue(const clingo_literal_t l) noexcept{
    AmosumThreadGroup& g = groups[groupIndex->at(l)];
    const int64_t before = contribution(g);
    assert(g.countUndef > 0);
    g.countUndef--;
    g.trueLiteral = l;
    g.trueIsMoved = false;
    currentSum += weightOf(l);
    if(g.countUndef == 0){
        if(l == g.maxUnd()) g.maxUndI = AmosumThreadGroup::NONE_INDEX;
        if(l == g.minUnd()) g.minUndI = AmosumThreadGroup::NONE_INDEX;
    }
    const int64_t after = contribution(g);
    mpsValue += after - before;
    return amoLe() ? weightOf(l) > 0 : before != after;
}

bool AmosumPropagator::onMemberFalse(const clingo_literal_t x) noexcept{
    AmosumThreadGroup& g = groups[groupIndex->at(x)];
    const int64_t before = contribution(g);
    assert(g.countUndef > 0);
    g.countUndef--;
    const auto [second, m] = g.update(*I, ge, false, false, x);
    bool amoCondition;
    if(x == m){
        g.setMaxMin(second, ge);
        amoCondition = amo && g.trueLiteral == SETTINGS::NONE_LITERAL;
    }else if(x != second || !amo){
        return false;
    }else{
        amoCondition = true;
    }
    const int64_t after = contribution(g);
    mpsValue += after - before;
    return !amoLe() && (amoCondition || before != after);
}

bool AmosumPropagator::onMovedTrue(const size_t gi, const clingo_literal_t l) noexcept{
    AmosumThreadGroup& g = groups[gi];
    if(g.trueLiteral != SETTINGS::NONE_LITERAL) return false;
    const int64_t before = contribution(g);
    g.trueLiteral = l;
    g.trueIsMoved = true;
    const int64_t after = contribution(g);
    mpsValue += after - before;
    return !amoLe() && before != after;
}

bool AmosumPropagator::onMovedFalse(const size_t gi) noexcept{
    AmosumThreadGroup& g = groups[gi];
    const int64_t before = contribution(g);
    assert(g.movedNotFalse > 0);
    g.movedNotFalse--;
    const int64_t after = contribution(g);
    mpsValue += after - before;
    return !amoLe() && before != after;
}

void AmosumPropagator::simplify(const clingo_literal_t c) noexcept{
    if(isMemberHere(c)) decide(groups[groupIndex->at(c)], c);
    if(isMemberHere(fiore::not_(c))){
        groups[groupIndex->at(fiore::not_(c))].remove(fiore::not_(c), *I);
        groupIndex->set(fiore::not_(c), AmosumSolvingGroups::NO_GROUP);
    }
    if(!isMemberHere(c) && !isMemberHere(fiore::not_(c)) && !sg.isMoved(c) && !sg.isMoved(fiore::not_(c))){
        watchesToRemove.push_back(c);
        watchesToRemove.push_back(fiore::not_(c));
    }
}

void AmosumPropagator::decide(AmosumThreadGroup& g, const clingo_literal_t c) noexcept{
    for(const clingo_literal_t l: g.ordL) groupIndex->set(l, AmosumSolvingGroups::NO_GROUP);
    for(const clingo_literal_t l: g.ordL){
        if(l == c) continue;
        if(!isMemberHere(fiore::not_(l)) && !sg.isMoved(l) && !sg.isMoved(fiore::not_(l))){
            watchesToRemove.push_back(l);
            watchesToRemove.push_back(fiore::not_(l));
        }
    }
    g.ordL.clear();
    g.ordI.clear();
    g.maxUndI = AmosumThreadGroup::NONE_INDEX;
    g.minUndI = AmosumThreadGroup::NONE_INDEX;
}

void AmosumPropagator::onLiteralsUndefined(clingo_propagate_control_t const *control, clingo_literal_t const *literalIds, size_t size, size_t dl) noexcept{
    for(size_t i = 0; i < size; ++i){
        const clingo_literal_t c = literalIds[i];
        if(c == fiore::CONSTANTS::TOP || I->isUndef(c)) continue;
        const bool memberTrue = isMemberHere(c);
        const bool memberFalse = isMemberHere(fiore::not_(c));
        I->set(c, fiore::TruthValue::U);
        if(memberTrue) onMemberUndefined(c);
        if(memberFalse) onMemberUndefined(fiore::not_(c));
        if(sg.hasMovedLiterals){
            if(auto it = sg.movedInto.find(c); it != sg.movedInto.end()){
                for(const size_t gi: it->second){
                    AmosumThreadGroup& g = groups[gi];
                    if(g.trueLiteral != c) continue;
                    const int64_t before = contribution(g);
                    g.trueLiteral = SETTINGS::NONE_LITERAL;
                    g.trueIsMoved = false;
                    mpsValue += contribution(g) - before;
                }
            }
            if(auto it = sg.movedInto.find(fiore::not_(c)); it != sg.movedInto.end()){
                for(const size_t gi: it->second){
                    AmosumThreadGroup& g = groups[gi];
                    const int64_t before = contribution(g);
                    g.movedNotFalse++;
                    mpsValue += contribution(g) - before;
                }
            }
        }
    }
}

void AmosumPropagator::onMemberUndefined(const clingo_literal_t l) noexcept{
    AmosumThreadGroup& g = groups[groupIndex->at(l)];
    const int64_t before = contribution(g);
    g.countUndef++;
    if(g.trueLiteral == l){
        g.trueLiteral = SETTINGS::NONE_LITERAL;
        currentSum -= weightOf(l);
    }
    const clingo_literal_t m = ge ? g.maxUnd() : g.minUnd();
    if(m == SETTINGS::NONE_LITERAL || (ge ? g.ordI.at(l) > g.ordI.at(m) : g.ordI.at(l) < g.ordI.at(m))) g.setMaxMin(l, ge);
    mpsValue += contribution(g) - before;
}

void AmosumPropagator::derive(const clingo_literal_t l, const int64_t mpsH) noexcept{
    S.push_back(l);
    reasons->get(l).clear();
    if(slack) slack->set(l, bound() - mpsH);
}


std::vector<clingo_literal_t>& AmosumPropagator::propagatePhase(clingo_propagate_control_t* control) noexcept{
    for(const clingo_literal_t l: watchesToRemove) clingo_propagate_control_remove_watch(control, l);
    watchesToRemove.clear();

    if(!nextPhase) return S;
    if(ge) amo ? propagateGeAmo() : propagateGeEo();
    else amo ? propagateLeAmo(clingo_propagate_control_assignment(control)) : propagateLeEo();
    return S;
}

void AmosumPropagator::propagateGeAmo() noexcept{
    const int64_t lb = bound();
    for(AmosumThreadGroup& g: groups){
        if(g.trueLiteral != SETTINGS::NONE_LITERAL) continue;
        const clingo_literal_t ml = g.maxUnd();
        if(ml == SETTINGS::NONE_LITERAL) continue;
        const int64_t base = mps() - contribution(g);
        const clingo_literal_t second = g.updateMax(*I, false, false).first;
        const int64_t mpsH = base + weightOf(second);
        if(mpsH < lb){
            derive(ml, mpsH);
            explainMaxWithout(ml, second, g);
            continue;
        }
        for(const clingo_literal_t l: g.ordL){
            if(!I->isUndef(l)) continue;
            const int64_t mpsH = base + weightOf(l);
            if(mpsH >= lb) break;
            derive(fiore::not_(l), mpsH);
        }
    }
    for(const clingo_literal_t d: S) explainMaxOfGroups(d, groupOf(d));
}

void AmosumPropagator::propagateGeEo() noexcept{
    const int64_t lb = bound();
    for(AmosumThreadGroup& g: groups){
        if(g.trueLiteral != SETTINGS::NONE_LITERAL || g.maxUnd() == SETTINGS::NONE_LITERAL) continue;
        const int64_t base = mps() - contribution(g);
        for(const clingo_literal_t l: g.ordL){
            if(!I->isUndef(l)) continue;
            const int64_t mpsH = base + weightOf(l);
            if(mpsH >= lb) break;
            derive(fiore::not_(l), mpsH);
        }
    }
    for(const clingo_literal_t d: S) explainMaxOfGroups(d, groupOf(d));
}

void AmosumPropagator::propagateLeAmo(const clingo_assignment_t* assignment) noexcept{
    const int64_t ub = bound();
    for(AmosumThreadGroup& g: groups){
        if(g.trueLiteral != SETTINGS::NONE_LITERAL) continue;
        for(size_t i = g.ordL.size(); i-- > 0;){
            const clingo_literal_t l = g.ordL[i];
            if(!I->isUndef(l) || fiore::clingo::isFalse(assignment, l)) continue;
            if(currentSum + weightOf(l) <= ub) break;
            derive(fiore::not_(l));
        }
    }
    for(const clingo_literal_t d: S) explainTrueOfGroups(d, groupOf(d));
}

void AmosumPropagator::propagateLeEo() noexcept{
    const int64_t ub = bound();
    for(AmosumThreadGroup& g: groups){
        if(g.trueLiteral != SETTINGS::NONE_LITERAL) continue;
        const int64_t base = mps() - contribution(g);
        for(size_t i = g.ordL.size(); i-- > 0;){
            const clingo_literal_t l = g.ordL[i];
            if(!I->isUndef(l)) continue;
            if(base + weightOf(l) <= ub) break;
            derive(fiore::not_(l));
        }
    }
    for(const clingo_literal_t d: S) explainMinOfGroups(d, groupOf(d));
}

void AmosumPropagator::explainMaxOfGroups(const clingo_literal_t derived, const size_t excluded) noexcept{
    if(decisionLevel == 0) return;
    std::vector<clingo_literal_t>& R = reasons->get(derived);
    for(size_t gi = 0; gi < groups.size(); ++gi){
        if(gi == excluded) continue;
        const AmosumThreadGroup& g = groups[gi];
        if(g.trueLiteral != SETTINGS::NONE_LITERAL){
            if(g.ordL.empty()) continue;
            if(slack){
                const int64_t inc = weightOf(g.ordL.back()) - (g.trueIsMoved ? 0 : weightOf(g.trueLiteral));
                if(inc < slack->get(derived)){ slack->get(derived) -= inc; continue; }
            }
            R.push_back(fiore::not_(g.trueLiteral));
            continue;
        }
        const int64_t mw = weightOf(g.maxUnd());
        for(size_t i = g.ordL.size(); i-- > 0;){
            const clingo_literal_t l = g.ordL[i];
            if(weightOf(l) <= mw) break;
            if(!I->isFalse(l)) continue;
            if(slack && weightOf(l) - mw < slack->get(derived)){ slack->get(derived) -= weightOf(l) - mw; break; }
            R.push_back(l);
        }
    }
}

void AmosumPropagator::explainMaxWithout(const clingo_literal_t derived, const clingo_literal_t second, const AmosumThreadGroup& g) noexcept{
    if(decisionLevel == 0) return;
    std::vector<clingo_literal_t>& R = reasons->get(derived);
    const size_t i = second != SETTINGS::NONE_LITERAL && !options.fullTrueReason ? g.ordI.at(second) : 0;
    const int64_t ws = weightOf(second);
    for(size_t k = g.ordL.size(); k-- > i;){
        const clingo_literal_t lit = g.ordL[k];
        if(!options.fullTrueReason && weightOf(lit) <= ws) break;
        if(!I->isFalse(lit) || std::abs(lit) == std::abs(derived)) continue;
        if(slack && weightOf(lit) - ws < slack->get(derived)){ slack->get(derived) -= weightOf(lit) - ws; break; }
        R.push_back(lit);
    }
}

void AmosumPropagator::explainMinOfGroups(const clingo_literal_t derived, const size_t excluded) noexcept{
    if(decisionLevel == 0) return;
    std::vector<clingo_literal_t>& R = reasons->get(derived);
    for(size_t gi = 0; gi < groups.size(); ++gi){
        if(gi == excluded) continue;
        const AmosumThreadGroup& g = groups[gi];
        if(g.trueLiteral != SETTINGS::NONE_LITERAL){
            if(g.trueIsMoved || g.ordL.empty()) continue;
            R.push_back(fiore::not_(g.trueLiteral));
            continue;
        }
        if(g.movedNotFalse > 0) continue;
        const int64_t mw = weightOf(g.minUnd());
        for(const clingo_literal_t l: g.ordL){
            if(weightOf(l) > mw) break;
            if(I->isFalse(l)) R.push_back(l);
        }
        if(mw > 0) for(const clingo_literal_t s: *g.movedLiterals) R.push_back(s);
    }
}

void AmosumPropagator::explainTrueOfGroups(const clingo_literal_t derived, const size_t excluded) noexcept{
    if(decisionLevel == 0) return;
    std::vector<clingo_literal_t>& R = reasons->get(derived);
    for(size_t gi = 0; gi < groups.size(); ++gi){
        if(gi == excluded) continue;
        const AmosumThreadGroup& g = groups[gi];
        if(g.trueLiteral == SETTINGS::NONE_LITERAL) continue;
        if(g.trueIsMoved || g.ordL.empty()) continue;
        R.push_back(fiore::not_(g.trueLiteral));
    }
}