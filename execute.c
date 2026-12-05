/*execute.c*/

/**
  * @brief Executes nuPython program, given as a Program Graph.
  *
  * This version supports assignment statements of the form
  *    variable = literal
  *
  * @author ???
  *
  * @author Starter code: Prof. Joe Hummel
  * @note Northwestern University
  */

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>  // true, false
#include <string.h>
#include <assert.h>

#include "programgraph.h"
#include "ram.h"
#include "execute.h"
#include "execute_stmt.h"
#include "execute_expr.h"


static bool evaluate_condition(
    struct EXPR* condition,
    struct RAM* memory,
    int line,
    bool* result
);


//
// Evaluates a condition for an if statement or while loop.
// Returns false if a semantic error occurs.
//
static bool evaluate_condition(
    struct EXPR* condition,
    struct RAM* memory,
    int line,
    bool* result)
{
    struct RAM_VALUE* value = execute_expr(condition, memory, line);

    // Check whether expression evaluation failed:
    if (value == NULL)
    {
        return false;
    }

    // Only integer and boolean conditions are supported:
    if (value->value_type != RAM_TYPE_INT &&
        value->value_type != RAM_TYPE_BOOLEAN)
    {
        printf("**SEMANTIC ERROR: invalid condition type (line %d)\n", line);

        ram_free_value(value);
        return false;
    }

    // A non-zero value represents true:
    *result = (value->types.i != 0);

    ram_free_value(value);

    return true;
}


//
// Public functions:
//

/**
  * @brief executes a nuPython program
  *
  * Given a nuPython program graph and a memory, 
  * executes the statements in the program graph.
  * If a semantic error occurs (e.g. type error),
  * an error message is output, execution stops,
  * and the function returns.
  *
  * @param program pointer to first stmt in program graph
  * @param memory pointer to memory unit
  * @return void
  */
void execute(struct STMT* program, struct RAM* memory)
{
  printf("\n");
  printf("**executing**\n");

  struct STMT* cur = program;

  while (cur != NULL)
  {
    if (cur->stmt_type == STMT_ASSIGNMENT)
    {
      // Execute assignment statement:
      if (!execute_assignment_stmt(cur, memory))
      {
        return;
      }

      // Move to the next statement:
      cur = cur->types.assignment->next_stmt;
    }
    else if (cur->stmt_type == STMT_PASS)
    {
      // Pass does nothing, just move to the next statement:
      cur = cur->types.pass->next_stmt;
    }
    else if (cur->stmt_type == STMT_FUNCTION_CALL)
    {
      // Execute print() and move to the next statement:
      if (!execute_print_function(cur, memory))
      {
        return;
      }

      cur = cur->types.function_call->next_stmt;
    }
    else if (cur->stmt_type == STMT_IF_THEN_ELSE)
    {
        struct STMT_IF_THEN_ELSE* stmt = cur->types.if_then_else;

        bool result;

        // Evaluate the condition:
        if (!evaluate_condition(stmt->condition, memory, cur->line, &result))
        {
            return;
        }

        // Follow the appropriate path:
        if (result)
        {
            cur = stmt->true_path;
        }
        else
        {
            cur = stmt->false_path;
        }
    }
    else if (cur->stmt_type == STMT_WHILE_LOOP)
    {
        struct STMT_WHILE_LOOP* stmt = cur->types.while_loop;

        bool result;

        // Evaluate the loop condition:
        if (!evaluate_condition(stmt->condition, memory, cur->line, &result))
        {
            return;
        }

        // Enter the loop body or exit the loop:
        if (result)
        {
            cur = stmt->loop_body;
        }
        else
        {
            cur = stmt->next_stmt;
        }
    }
    else
    {
      // Unsupported statement type:
      break;
    }
  }

  printf("**done**\n");
  printf("\n");
}