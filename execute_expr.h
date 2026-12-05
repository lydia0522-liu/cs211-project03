#pragma once

#include "programgraph.h"
#include "ram.h"

struct RAM_VALUE* execute_expr(
    struct EXPR* expr,
    struct RAM* memory,
    int line
);

struct RAM_VALUE* execute_unary_expr(
    struct UNARY_EXPR* unary,
    struct RAM* memory,
    int line
);