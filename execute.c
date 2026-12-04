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

//
// Private functions:
//
static bool execute_assignment_stmt(struct STMT* cur, struct RAM* memory)
{
  assert(cur != NULL);
  assert(memory != NULL);
  assert(cur->stmt_type == STMT_ASSIGNMENT);

  // just variables right now, no pointers:
  assert(!cur->types.assignment->isPtrDeref);

  //
  // grab variable name being assigned to:
  //
  char* var_name = cur->types.assignment->var_name;

  //
  // now work through RHS of assignment to 
  // obtain the literal value:
  //
  struct VALUE* rhs = cur->types.assignment->rhs;

  assert(rhs != NULL);
  assert(rhs->value_type == VALUE_EXPR);

  struct EXPR* expr = rhs->types.expr;

  assert(expr != NULL);
  assert(!expr->isBinaryExpr);

  struct UNARY_EXPR* unary = expr->lhs;

  assert(unary != NULL);
  assert(unary->expr_type == UNARY_ELEMENT);

  struct ELEMENT* element = unary->element;

  assert(element != NULL);
  assert(element->element_type == ELEMENT_INT_LITERAL
    || element->element_type == ELEMENT_REAL_LITERAL
    || element->element_type == ELEMENT_STR_LITERAL 
    || element->element_type == ELEMENT_TRUE
    || element->element_type == ELEMENT_FALSE
    || element->element_type == ELEMENT_NONE
    || element->element_type == ELEMENT_IDENTIFIER);
  
  char* element_value = element->element_value;

  //
  // perform the assignment by writing the literal
  // value defined by element_value to memory with
  // the variable name defined by var_name:
  //
  assert(var_name != NULL);
  assert(element_value != NULL);

  //
  // TODO:
  //
  // look at "ram.h" and read about the function
  // ram_write_cell_by_name(). You'll call this
  // function to write the element_value to 
  // var_name. You'll also need to declare a 
  // struct RAM_VALUE locally here to contain the
  // value to write to memory.
  //
  // NOTE that in the program graph, element_value
  // is defined as a string, e.g. "123" or "3.14"
  // or "a string" or "True" and so on. Convert
  // integer literals using atoi() and real literals
  // using atof(). Booleans are stored as integers,
  // 0 for False and 1 for True. 
  //


  struct RAM_VALUE value;

  if (element->element_type == ELEMENT_INT_LITERAL)
  {
    value.value_type = RAM_TYPE_INT;
    value.types.i = atoi(element_value);
  }
  else if (element->element_type == ELEMENT_REAL_LITERAL)
  {
    value.value_type = RAM_TYPE_REAL;
    value.types.d = atof(element_value);
  }
  else if (element->element_type == ELEMENT_STR_LITERAL)
  {
    value.value_type = RAM_TYPE_STR;
    value.types.s = element_value;
  }
  else if (element->element_type == ELEMENT_TRUE)
  {
    value.value_type = RAM_TYPE_BOOLEAN;
    value.types.i = 1;
  }
  else if (element->element_type == ELEMENT_FALSE)
  {
    value.value_type = RAM_TYPE_BOOLEAN;
    value.types.i = 0;
  }
  else if (element->element_type == ELEMENT_NONE)
  {
    value.value_type = RAM_TYPE_NONE;
  }
  else if (element->element_type == ELEMENT_IDENTIFIER)
  {
    // Read the source variable from RAM:
    struct RAM_VALUE* source =
      ram_read_cell_by_name(memory, element_value);

    if (source == NULL)
    {
      printf("**SEMANTIC ERROR: name '%s' is not defined (line %d)\n",
            element_value, cur->line);
      return false;
    }

    // Copy the source value into the destination variable:
    ram_write_cell_by_name(memory, *source, var_name);

    // Free the copied source value:
    ram_free_value(source);

    return true;
  }
  ram_write_cell_by_name(memory, value, var_name);
  return true;
}

//
// Execute a print() function call:
//
static bool execute_print_function(struct STMT* cur, struct RAM* memory)
{
  assert(cur != NULL);
  assert(memory != NULL);
  assert(cur->stmt_type == STMT_FUNCTION_CALL);

  struct STMT_FUNCTION_CALL* call = cur->types.function_call;

  assert(strcmp(call->function_name, "print") == 0);

  // print() with no parameter:
  if (call->parameter == NULL)
  {
    printf("\n");
    return true;
  }

  struct ELEMENT* element = call->parameter;
  char* value = element->element_value;

  if (element->element_type == ELEMENT_INT_LITERAL)
  {
    printf("%d\n", atoi(value));
  }
  else if (element->element_type == ELEMENT_REAL_LITERAL)
  {
    printf("%f\n", atof(value));
  }
  else if (element->element_type == ELEMENT_STR_LITERAL)
  {
    printf("%s\n", value);
  }
  else if (element->element_type == ELEMENT_TRUE)
  {
    printf("True\n");
  }
  else if (element->element_type == ELEMENT_FALSE)
  {
    printf("False\n");
  }
  else if (element->element_type == ELEMENT_NONE)
  {
    printf("None\n");
  }
  else if (element->element_type == ELEMENT_IDENTIFIER)
  {
    // Read the variable value from RAM:
    struct RAM_VALUE* ram_value =
      ram_read_cell_by_name(memory, value);

    // Handle an undefined variable:
    if (ram_value == NULL)
    {
      printf("**SEMANTIC ERROR: name '%s' is not defined (line %d)\n",
            value, cur->line);
      return false;
    }

    // Print the value based on its RAM type:
    if (ram_value->value_type == RAM_TYPE_INT)
    {
      printf("%d\n", ram_value->types.i);
    }
    else if (ram_value->value_type == RAM_TYPE_REAL)
    {
      printf("%f\n", ram_value->types.d);
    }
    else if (ram_value->value_type == RAM_TYPE_STR)
    {
      printf("%s\n", ram_value->types.s);
    }
    else if (ram_value->value_type == RAM_TYPE_PTR)
    {
      printf("%d\n", ram_value->types.i);
    }
    else if (ram_value->value_type == RAM_TYPE_BOOLEAN)
    {
      printf("%s\n", ram_value->types.i ? "True" : "False");
    }
    else if (ram_value->value_type == RAM_TYPE_NONE)
    {
      printf("None\n");
    }

    // Free the copied RAM value:
    ram_free_value(ram_value);
  }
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
    else
    {
      // Unsupported statement type:
      break;
    }
  }

  printf("**done**\n");
  printf("\n");
}