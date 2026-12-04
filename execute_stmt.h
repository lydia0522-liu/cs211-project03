#pragma once

#include <stdbool.h>

#include "programgraph.h"
#include "ram.h"

bool execute_assignment_stmt(struct STMT* cur, struct RAM* memory);

bool execute_print_function(struct STMT* cur, struct RAM* memory);