#pragma once
#include <string>
#include <vector>
#include "fiore/utils/utility.h"
#include "fiore/utils/argparse.h"

namespace AMOSUM_ARGS {

    const std::string reasonKey = "reason";
    const std::string reasonNomin = "nomin";
    const std::string reasonIjcai = "ijcai";
    const std::string reasonMin = "min";
    const std::string reasonMinfly = "minfly";
    const std::string reasonCmin = "cmin";
    const std::string reasonDefault = reasonNomin;

    const std::string lazyKey = "lazy";
    const std::string lazyDefault = "false";


    const std::string algorithmKey = "opt-strategy";
    const std::string algorithmSatUnsat = "sat-unsat";
    const std::string algorithmUnsatSat = "unsat-sat";
    const std::string algorithmBinary = "binary";
    const std::string algorithmUsc = "usc";
    const std::string algorithmDefault = algorithmSatUnsat;

    const std::string progressionKey = "progression";
    const std::string progressionDefault = "1";
}

struct ProgressionValue: public fiore::PrintableRegex{
    ProgressionValue(): fiore::PrintableRegex("[0-9n+\\-*^() ]+"){}
};

struct LazyValue: public fiore::PrintableRegex{
    LazyValue(): fiore::PrintableRegex("(false|true|hybrid|0(\\.\\d+)?|1(\\.0+)?)"){}
};

std::vector<fiore::Argument> amosumArguments() noexcept;


