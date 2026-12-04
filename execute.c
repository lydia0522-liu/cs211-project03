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
    else
    {
      // Unsupported statement type:
      break;
    }
  }

  printf("**done**\n");
  printf("\n");
}