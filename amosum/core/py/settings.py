"""Constants of amosum (mirrors core/cpp/settings.h; pure Python)."""
import re

TRUE_STR = "true"
FALSE_STR = "false"
LAZY_HYBRID = "hybrid"

PREDICATE_GROUP, PREDICATE_LB, PREDICATE_UB, PREDICATE_AUX = "__group__", "__lb__", "__ub__", "__aux__"
PREDICATE_ELEMENT, PREDICATE_TUPLE, PREDICATE_SAME = "__element__", "__tuple__", "__same__"
AMOMAXIMIZE = "amomaximize"

AUX_REGEX = re.compile(r"__(element|group|aux|lb|ub|tuple|same)__(\(.*)?")
