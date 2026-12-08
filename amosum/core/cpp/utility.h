#pragma once
#include <string>
#include <vector>
#include <clingo.h>
#include "amosum/core/cpp/settings.h"
#include "fiore/utils/utilityCommon.h"

std::vector<std::string> split(const std::string& str, char delimiter);

std::string from_symbol_to_string(clingo_symbol_t symbol);

void handle_error(bool success);

inline int not_(int literal) {
    if(literal == SETTINGS::NONE) return SETTINGS::NONE;
    return -literal;
}
